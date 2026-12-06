#include "editortoolbar.h"

#include <QCoreApplication>
#include <QKeyEvent>
#include <QLayout>
#include <QPainter>
#include <QPlainTextEdit>
#include <QScopedValueRollback>
#include <QScrollBar>
#include <QTextEdit>
#include <QTimer>
#include <QtMath>

#include <array>

namespace {
// A nine-tap Gaussian approximation sampled in logical pixels.
constexpr std::array gaussianWeights{1, 8, 28, 56, 70, 56, 28, 8, 1};
constexpr int blurRadius = gaussianWeights.size() / 2;
constexpr int weightScale = 256;
constexpr int blurOffset = 24;
constexpr int upperFeatherHeight = 14;

void blurLine(const QRgb *source, int sourceStride, QRgb *target, int targetStride, int length)
{
    for (int i = 0; i < length; ++i) {
        int red = 0;
        int green = 0;
        int blue = 0;
        int alpha = 0;
        for (int offset = -blurRadius; offset <= blurRadius; ++offset) {
            const QRgb pixel = source[qBound(0, i + offset, length - 1) * sourceStride];
            const int weight = gaussianWeights[offset + blurRadius];
            red += qRed(pixel) * weight;
            green += qGreen(pixel) * weight;
            blue += qBlue(pixel) * weight;
            alpha += qAlpha(pixel) * weight;
        }
        target[i * targetStride] = qRgba((red + weightScale / 2) / weightScale,
                                       (green + weightScale / 2) / weightScale,
                                       (blue + weightScale / 2) / weightScale,
                                       (alpha + weightScale / 2) / weightScale);
    }
}

QImage blur(const QImage &sample)
{
    QImage horizontal(sample.size(), QImage::Format_ARGB32_Premultiplied);
    QImage result(sample.size(), QImage::Format_ARGB32_Premultiplied);

    for (int y = 0; y < sample.height(); ++y) {
        blurLine(reinterpret_cast<const QRgb *>(sample.constScanLine(y)), 1,
                 reinterpret_cast<QRgb *>(horizontal.scanLine(y)), 1, sample.width());
    }

    const auto *source = reinterpret_cast<const QRgb *>(horizontal.constBits());
    auto *target = reinterpret_cast<QRgb *>(result.bits());
    for (int x = 0; x < sample.width(); ++x) {
        blurLine(source + x, horizontal.bytesPerLine() / sizeof(QRgb),
                 target + x, result.bytesPerLine() / sizeof(QRgb), sample.height());
    }

    return result;
}

qreal smoothstep(qreal position)
{
    return position * position * (3 - 2 * position);
}

QImage progressiveBlur(const QImage &sharp, const QSize &logicalSize, int firstRow, int visibleHeight)
{
    const QImage reduced = sharp.scaled(logicalSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    const QImage soft = blur(reduced).scaled(sharp.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    QImage result(sharp.width(), visibleHeight, QImage::Format_ARGB32_Premultiplied);
    result.setDevicePixelRatio(sharp.devicePixelRatio());
    const int lastRow = visibleHeight - 1;
    const qreal featherEnd = qMin(qreal(1), upperFeatherHeight * sharp.devicePixelRatio() / qMax(1, lastRow));

    for (int y = 0; y < visibleHeight; ++y) {
        const auto *sharpRow = reinterpret_cast<const QRgb *>(sharp.constScanLine(firstRow + y));
        const auto *softRow = reinterpret_cast<const QRgb *>(soft.constScanLine(firstRow + y));
        auto *output = reinterpret_cast<QRgb *>(result.scanLine(y));

        // Ease the opacity and sharpness independently. At the lower edge the
        // result is exactly the original text, so there's no visible seam.
        const qreal position = lastRow == 0 ? 1 : qreal(y) / lastRow;
        const qreal feather = smoothstep(qMin(qreal(1), position / featherEnd));
        const int opacity = qRound(weightScale * smoothstep(position) * feather);
        const qreal sharpness = smoothstep(qMax(qreal(0), (position - 0.25) / 0.75));
        const int sharpWeight = qRound(opacity * sharpness);
        const int softWeight = opacity - sharpWeight;
        const auto blend = [sharpWeight, softWeight](int clear, int blurred) {
            return (clear * sharpWeight + blurred * softWeight + weightScale / 2) / weightScale;
        };
        for (int x = 0; x < result.width(); ++x) {
            const QRgb clear = sharpRow[x];
            const QRgb blurred = softRow[x];
            output[x] = qRgba(blend(qRed(clear), qRed(blurred)), blend(qGreen(clear), qGreen(blurred)),
                              blend(qBlue(clear), qBlue(blurred)), blend(qAlpha(clear), qAlpha(blurred)));
        }
    }

    return result;
}

template <typename Editor>
int cursorTop(Editor *editor, int visibleTop, bool includeSelection)
{
    const QRect caret = editor->cursorRect();
    const QTextCursor selection = editor->textCursor();
    if (!includeSelection || !selection.hasSelection()) {
        return caret.top();
    }

    QTextCursor start = selection;
    start.setPosition(selection.selectionStart());
    const int selectionTop = editor->cursorRect(start).top();
    const int visibleHeight = editor->viewport()->height() - qMax(0, visibleTop);
    return caret.bottom() - selectionTop < visibleHeight ? selectionTop : caret.top();
}
}

EditorToolbar::EditorToolbar(QAbstractScrollArea *editor, QScrollBar *scrollBar,
                             QWidget *controls, QWidget *editorArea)
    : QWidget(editorArea), editor(editor), viewport(editor->viewport()), scrollBar(scrollBar), controls(controls)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setStyleSheet("background-color: transparent;");
    controls->setParent(editorArea);
    controls->setStyleSheet(".QWidget, SearchWidget, QPushButton { background-color: transparent; }");
    controls->ensurePolished();
    controls->setFixedHeight(controls->sizeHint().height());
    setFixedHeight(controls->height() + blurOffset);
    editorArea->installEventFilter(this);
    controls->installEventFilter(this);
    editor->installEventFilter(this);
    viewport->installEventFilter(this);

    if (auto *richEditor = qobject_cast<QTextEdit *>(editor)) {
        connect(richEditor, &QTextEdit::cursorPositionChanged, this, &EditorToolbar::scheduleCursorReveal);
    } else if (auto *plainEditor = qobject_cast<QPlainTextEdit *>(editor)) {
        connect(plainEditor, &QPlainTextEdit::cursorPositionChanged, this, &EditorToolbar::scheduleCursorReveal);
    }
    connect(scrollBar, &QScrollBar::valueChanged, this, &EditorToolbar::scheduleBackdrop);
    connect(editor->horizontalScrollBar(), &QScrollBar::valueChanged, this, &EditorToolbar::scheduleBackdrop);

    show();
    controls->show();
    positionControls();
}

int EditorToolbar::openingInset(int textPadding) const
{
    return controls->height() + qMax(textPadding, blurOffset);
}

void EditorToolbar::positionControls()
{
    resize(parentWidget()->width(), height());
    controls->setGeometry(0, 0, width(), controls->height());
    controls->layout()->activate();

    // Let clicks and wheel events in the glass padding reach the editor underneath.
    QRegion hitRegion;
    for (int i = 0; i < controls->layout()->count(); ++i) {
        QWidget *control = controls->layout()->itemAt(i)->widget();
        if (control && !control->isHidden()) {
            hitRegion += control->geometry();
        }
    }
    if (controls->mask() != hitRegion) {
        controls->setMask(hitRegion);
    }
    scheduleBackdrop();
}

void EditorToolbar::scheduleCursorReveal()
{
    if (revealPending) {
        return;
    }
    revealPending = true;
    QTimer::singleShot(0, this, [this]() {
        revealPending = false;
        revealCursor();
    });
}

void EditorToolbar::revealSearchResult(const QString &query)
{
    if (!viewport) {
        return;
    }
    const auto *richEditor = qobject_cast<QTextEdit *>(editor);
    const auto *plainEditor = qobject_cast<QPlainTextEdit *>(editor);
    const QTextCursor cursor = richEditor ? richEditor->textCursor() : plainEditor->textCursor();
    QString match = cursor.selectedText();
    match.replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
    if (cursor.hasSelection() && match.compare(query, Qt::CaseInsensitive) == 0) {
        revealCursor(true);
    }
}

void EditorToolbar::revealCursor(bool includeSelection)
{
    if (!isVisible() || !viewport) {
        return;
    }

    const auto *richEditor = qobject_cast<QTextEdit *>(editor);
    const auto *plainEditor = qobject_cast<QPlainTextEdit *>(editor);
    const int bottom = height() + (includeSelection ? 4 : 0);

    while (scrollBar->value() > scrollBar->minimum()) {
        const int visibleTop = viewport->mapFrom(parentWidget(), QPoint(0, bottom)).y();
        const int cursorY = richEditor ? cursorTop(richEditor, visibleTop, includeSelection)
                                       : cursorTop(plainEditor, visibleTop, includeSelection);
        const int covered = visibleTop - cursorY;
        if (covered <= 0) {
            return;
        }
        const int oldValue = scrollBar->value();
        scrollBar->setValue(oldValue - covered);
        if (scrollBar->value() >= oldValue) {
            return;
        }
    }
}

bool EditorToolbar::eventFilter(QObject *watched, QEvent *event)
{
    const auto type = event->type();
    if ((watched == parentWidget() && (type == QEvent::Resize || type == QEvent::Show)) ||
        (watched == controls && type == QEvent::LayoutRequest)) {
        positionControls();
    } else if (watched == viewport) {
        if (type == QEvent::Paint && !paintingViewport) {
            const QPoint origin = viewport->mapTo(parentWidget(), QPoint());
            const QRegion dirty = static_cast<QPaintEvent *>(event)->region();
            const QRect underToolbar = rect().translated(-origin);
            if (dirty.intersects(blurSampleRect().translated(-origin))) {
                scheduleBackdrop();
            }

            if (dirty.intersects(underToolbar)) {
                // Leave the area above the blur band as bare editor background.
                // The rest of the viewport gets its regular text painting.
                const QRegion belowToolbar = dirty.subtracted(underToolbar);
                if (!belowToolbar.isEmpty()) {
                    const QScopedValueRollback<bool> guard(paintingViewport, true);
                    QPaintEvent sharpPaint(belowToolbar);
                    QCoreApplication::sendEvent(viewport, &sharpPaint);
                }
                return true;
            }
        } else if (type == QEvent::Resize || type == QEvent::Move || type == QEvent::Show) {
            scheduleBackdrop();
        }
    } else if (watched == editor && type == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent *>(event)->key();
        if (key >= Qt::Key_Home && key <= Qt::Key_PageDown) {
            scheduleCursorReveal();
        }
    }
    return QWidget::eventFilter(watched, event);
}

QRect EditorToolbar::blurSampleRect() const
{
    // Sample past both edges so the blur can follow text as it enters and exits.
    return rect().adjusted(0, blurOffset - blurRadius, 0, blurRadius);
}

void EditorToolbar::scheduleBackdrop()
{
    if (capturePending) {
        return;
    }
    capturePending = true;
    QTimer::singleShot(0, this, [this]() {
        capturePending = false;
        if (isVisible() && viewport && !size().isEmpty()) {
            captureBackdrop();
        }
    });
}

void EditorToolbar::captureBackdrop()
{
    const QPoint origin = viewport->mapTo(parentWidget(), QPoint());
    const QRect sampleRect = blurSampleRect();
    const QRect source = sampleRect.intersected(viewport->rect().translated(origin));
    const qreal dpr = devicePixelRatioF();
    const QSize pixelSize(qCeil(sampleRect.width() * dpr), qCeil(sampleRect.height() * dpr));
    QImage sample(pixelSize, QImage::Format_ARGB32_Premultiplied);
    sample.setDevicePixelRatio(dpr);
    sample.fill(Qt::transparent);
    if (!source.isEmpty()) {
        const QScopedValueRollback<bool> guard(paintingViewport, true);
        QPainter painter(&sample);
        viewport->render(&painter, source.topLeft() - sampleRect.topLeft(), source.translated(-origin), {});
    }

    // Repainting a translucent child can also repaint the viewport underneath it.
    if (sample == lastSample && lastSample.devicePixelRatio() == dpr) {
        return;
    }
    lastSample = sample;

    const int firstRow = qRound((blurOffset - sampleRect.top()) * dpr);
    backdrop = progressiveBlur(sample, sampleRect.size(), firstRow, qCeil(controls->height() * dpr));
    update();
}

void EditorToolbar::paintEvent(QPaintEvent *)
{
    if (!backdrop.isNull()) {
        QPainter painter(this);
        painter.drawImage(QPoint(0, blurOffset), backdrop);
    }
}
