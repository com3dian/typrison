#include "editortoolbar.h"
#include "functionbar/customtabbar.h"

#include <QAbstractScrollArea>
#include <QApplication>
#include <QEnterEvent>
#include <QGraphicsOpacityEffect>
#include <QLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QStyle>
#include <QTextEdit>
#include <QWindow>

#include <algorithm>
#include <cmath>

#if defined(Q_OS_MACOS)
bool macPrefersReducedMotion();
void macRestoreEditorPointer();
#elif defined(Q_OS_WIN)
#include <qt_windows.h>
#endif

static constexpr int fadeExtent = 32;

class EditorToolbar::EditorEdgeFade final : public QGraphicsEffect {
public:
    explicit EditorEdgeFade(QAbstractScrollArea *area) : editor(area) {}

    void setRegions(bool scrolled, const QRect &group, qreal progress)
    {
        if (top == scrolled && bounds == group && opacity == progress)
            return;
        top = scrolled;
        bounds = group;
        opacity = progress;
        update();
    }

private:
    QAbstractScrollArea *editor;
    bool top = false;
    QRectF bounds;
    qreal opacity = 0;

    static constexpr int plateau = 14;
    static constexpr qreal maxFade = 0.8;
    static constexpr QRgb background = 0xff2c2c2c;

    static qreal falloff(qreal distance)
    {
        return maxFade * qBound(0., (fadeExtent - distance) / (fadeExtent - plateau), 1.);
    }

    void draw(QPainter *painter) override
    {
        // Qt draws the blinking caret by inverting the destination. A transparent
        // sourcePixmap loses that contrast even below the faded strip.
        drawSource(painter);
        if (!top && opacity <= 0)
            return;

        // The optical margin may shift the viewport above the visible editor.
        const int visibleTop = qMax(0, -editor->viewport()->y());
        const QRect area = editor->viewport()->rect().intersected(
            QRect(0, visibleTop, editor->viewport()->width(), qCeil(fadeExtent + bounds.bottom())));
        if (area.isEmpty())
            return;

        // Apply one continuous fade across both text and the native caret.
        painter->save();
        painter->setClipRect(area, Qt::IntersectClip);
        if (opacity <= 0) {
            QLinearGradient fade(0, visibleTop + plateau, 0, visibleTop + fadeExtent);
            QColor color(background);
            color.setAlphaF(maxFade);
            fade.setColorAt(0, color);
            color.setAlpha(0);
            fade.setColorAt(1, color);
            painter->fillRect(area, fade);
            painter->restore();
            return;
        }

        const qreal scale = painter->device()->devicePixelRatioF();
        QImage strip(qCeil(area.width() * scale), qCeil(area.height() * scale),
                     QImage::Format_ARGB32_Premultiplied);
        strip.setDevicePixelRatio(scale);
        strip.fill(Qt::transparent);
        const qreal radius = qMin(12., bounds.height() / 2);
        const QPointF center = bounds.center() - area.topLeft();
        for (int y = 0; y < strip.height(); ++y) {
            const qreal py = (y + .5) / scale;
            const qreal edge = top ? falloff(py) : 0;
            const qreal dy = qMax(0., qAbs(py - center.y()) - bounds.height() / 2 + radius);
            if (!edge && (!opacity || dy >= fadeExtent + radius))
                break;
            auto *out = reinterpret_cast<QRgb *>(strip.scanLine(y));
            for (int x = 0; x < strip.width(); ++x) {
                qreal strength = edge;
                if (opacity > edge) {
                    const qreal dx = qMax(0., qAbs((x + .5) / scale - center.x()) - bounds.width() / 2 + radius);
                    const qreal distance = std::sqrt(dx * dx + dy * dy) - radius;
                    strength = qMax(edge, opacity * falloff(distance));
                }
                if (!strength)
                    continue;
                out[x] = qPremultiply(qRgba(qRed(background), qGreen(background),
                                             qBlue(background), qRound(strength * 255)));
            }
        }
        painter->drawImage(area.topLeft(), strip);
        painter->restore();
    }
};

namespace {
constexpr struct {
    int glowCoreHeight = 16;
    int revealVerticalPadding = 8;
    int horizontalPadding = 20;
    int corridorSidePadding = 16;
    int corridorTopPadding = 16;
    int corridorBottomPadding = 8;
    int activationDelay = 80;
    int dismissalDelay = 400;
    qreal upperProximity = 16;
    qreal lowerProximity = 120;
    qreal horizontalProximity = 40;
    qreal falloffExponent = 1.5;
    int glowWidth = 200;
    int edgeFadeWidth = 48;
    int coreHeight = 1;
    int haloHeight = 30;
    qreal glowStrength = 0.5;
    qreal coreOpacity = 0.95;
    qreal haloOpacity = 0.15;
    int glowFrameMs = 16;
    qreal followMs = 45;
    int brightenDuration = 120;
    int dimDuration = 250;
    int travel = 45;
    int revealDuration = 420;
    int revealStagger = 60;
    int hideDuration = 200;
    int hideStagger = 25;
    int reducedDuration = 100;
} motion;

const QColor silver("#E5E5E5");
const QColor lightThemeSeam("#626262");

class ToolbarOpacityEffect final : public QGraphicsOpacityEffect {
protected:
    void draw(QPainter *painter) override
    {
        if (opacity() < 1.0) {
            QGraphicsOpacityEffect::draw(painter);
            return;
        }

        // Qt normally draws the widget directly at full opacity, which shifts its label.
        // Match the composited rendering used for the rest of the animation.
        QPoint offset;
        const QPixmap pixmap = sourcePixmap(Qt::DeviceCoordinates, &offset, NoPad);
        painter->save();
        painter->setOpacity(1.0);
        painter->setWorldTransform(QTransform());
        painter->drawPixmap(offset, pixmap);
        painter->restore();
    }
};

QEasingCurve bezier(const QPointF &control1, const QPointF &control2)
{
    QEasingCurve curve(QEasingCurve::BezierSpline);
    curve.addCubicBezierSegment(control1, control2, QPointF(1, 1));
    return curve;
}

const auto revealEasing = bezier({0.16, 1}, {0.3, 1});
const auto hideEasing = bezier({0.4, 0}, {0.6, 1});

bool prefersReducedMotion(QWidget *widget)
{
#if defined(Q_OS_MACOS)
    if (macPrefersReducedMotion()) {
        return true;
    }
#elif defined(Q_OS_WIN)
    BOOL animationsEnabled = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animationsEnabled, 0) && !animationsEnabled) {
        return true;
    }
#endif
    return widget->style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, widget) == 0;
}

qreal proximity(const QRectF &zone, const QPointF &point)
{
    const qreal horizontal = std::max({zone.left() - point.x(), point.x() - zone.right(), 0.0});
    const qreal vertical = std::max({zone.top() - point.y(), point.y() - zone.bottom(), 0.0});
    const qreal verticalRadius = point.y() < zone.top() ? motion.upperProximity : motion.lowerProximity;
    const qreal distance = std::hypot(horizontal / motion.horizontalProximity, vertical / verticalRadius);
    return std::pow(qMax(0.0, 1 - distance), motion.falloffExponent);
}

template <typename Editor>
QRect searchResultRect(const Editor *editor)
{
    QTextCursor start = editor->textCursor();
    const int end = start.selectionEnd();
    start.setPosition(start.selectionStart());
    const QRect first = editor->cursorRect(start);
    start.setPosition(end);
    const QRect last = editor->cursorRect(start);
    if (first.top() == last.top()) {
        return first.united(last);
    }
    return QRect(0, first.top(), editor->viewport()->width(), last.bottom() - first.top() + 1);
}
}

EditorToolbar::EditorToolbar(QAbstractScrollArea *editor, QWidget *controls, QWidget *editorArea)
    : QWidget(editorArea), editor(editor), controls(controls)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    controls->setObjectName(QStringLiteral("editorToolbarControls"));
    controls->setStyleSheet(QStringLiteral("#editorToolbarControls { background: transparent; border: none; }"));
    controls->ensurePolished();
    controls->setFixedHeight(controls->sizeHint().height());

    for (int i = 0; i < controls->layout()->count(); ++i) {
        if (auto *widget = controls->layout()->itemAt(i)->widget()) {
            auto *effect = new ToolbarOpacityEffect;
            effect->setOpacity(0);
            widget->setGraphicsEffect(effect);
            items.append(Control{widget, effect, {}});
        }
    }

    edgeFade = new EditorEdgeFade(editor);
    editor->viewport()->setGraphicsEffect(edgeFade);
    connect(editor->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] {
        updateFade();
    });

    activationTimer.setSingleShot(true);
    activationTimer.setInterval(motion.activationDelay);
    connect(&activationTimer, &QTimer::timeout, this, [this] { animateControls(true); });
    dismissalTimer.setSingleShot(true);
    dismissalTimer.setInterval(motion.dismissalDelay);
    connect(&dismissalTimer, &QTimer::timeout, this, [this] { animateControls(false); });
    windowChangeTimer.setSingleShot(true);
    connect(&windowChangeTimer, &QTimer::timeout, this, [this] {
        if (!window()->isActiveWindow() && !hasOpenPopup()) {
            resetInteraction();
        } else {
            updateInteraction();
        }
    });

    connect(&controlAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        if (controlAnimation.state() != QAbstractAnimation::Running) {
            return;
        }
        const bool showing = state == State::Revealing;
        for (auto &item : items) {
            const qreal elapsed = value.toReal() - item.delay;
            const qreal completion = qBound(0.0, elapsed / qMax(1, item.duration), 1.0);
            const qreal eased = reducedMotion ? completion
                                             : (showing ? revealEasing : hideEasing).valueForProgress(completion);
            item.progress = item.start + ((showing ? 1.0 : 0.0) - item.start) * eased;
        }
        presentControls();
    });
    connect(&controlAnimation, &QVariantAnimation::finished, this, [this] {
        const bool showing = state == State::Revealing;
        for (auto &item : items) {
            item.progress = showing ? 1 : 0;
        }
        presentControls();
        state = showing ? State::Revealed : State::Idle;
        updateInteraction();
    });
    // Keep a single animation clock running while the cursor changes targets.
    glowTimer.setInterval(motion.glowFrameMs);
    glowTimer.setTimerType(Qt::PreciseTimer);
    connect(&glowTimer, &QTimer::timeout, this, [this] {
        const qreal follow = 1 - std::exp(-motion.glowFrameMs / motion.followMs);
        glowX += (glowTargetX - glowX) * follow;
        if (qAbs(glowTargetX - glowX) < 0.5 || reducedMotion)
            glowX = glowTargetX;
        const int duration = glowTarget > glow ? motion.brightenDuration : motion.dimDuration;
        const qreal step = qreal(motion.glowFrameMs) / duration;
        glow += qBound(-step, glowTarget - glow, step);
        move(qRound(glowX - width() / 2.0), 0);
        update();
        if (glow == glowTarget && (glow == 0 || glowX == glowTargetX))
            glowTimer.stop();
    });

    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *before, QWidget *after) {
        if (isVisible() && (ownsControl(before) || ownsControl(after))) {
            updateInteraction();
        }
    });
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState applicationState) {
        if (isVisible() && applicationState != Qt::ApplicationActive) {
            resetInteraction();
        }
    });

    positionControls();
    show();
    controls->show();
    controls->raise();
}

void EditorToolbar::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    // Qt can restore focus to the first toolbar button after the page is shown.
    restoringTabFocus = true;
    QTimer::singleShot(0, this, [this] {
        restoringTabFocus = false;
        if (!isVisible()) {
            return;
        }
        if (ownsControl(QApplication::focusWidget()) && !controlPressed && !hasOpenPopup()) {
            editor->setFocus(Qt::OtherFocusReason);
        }
        updateInteraction();
    });
    tabBar = window()->findChild<CustomTabBar *>();
    if (tabBar)
        connect(tabBar, &CustomTabBar::activeTabFootprintChanged, this, qOverload<>(&QWidget::update), Qt::UniqueConnection);
    qApp->installEventFilter(this);
    positionControls();
    windowChangeTimer.start();
}

void EditorToolbar::hideEvent(QHideEvent *event)
{
    if (tabBar)
        disconnect(tabBar, &CustomTabBar::activeTabFootprintChanged, this, qOverload<>(&QWidget::update));
    qApp->removeEventFilter(this);
    windowChangeTimer.stop();
    resetInteraction();
    QWidget::hideEvent(event);
}

void EditorToolbar::positionControls()
{
    QLayout *layout = controls->layout();
    // Restore the targets before calculating a new layout, even when Qt can reuse its geometry.
    for (const auto &item : items) {
        if (!item.restingGeometry.isEmpty()) {
            item.widget->move(item.restingGeometry.topLeft());
        }
    }
    controls->setGeometry(0, 0, parentWidget()->width(), controls->height());
    layout->activate();
    layout->setGeometry(controls->contentsRect());

    QRect span;
    for (auto &item : items) {
        item.restingGeometry = item.widget->isHidden() ? QRect() : item.widget->geometry();
        span = span.united(item.restingGeometry);
    }
    span = span.intersected(controls->rect());
    if (!span.isEmpty()) {
        const QRect padded = span.adjusted(-motion.horizontalPadding, 0, motion.horizontalPadding, 0);
        glowCore = QRect(padded.left(), 0, padded.width(), motion.glowCoreHeight);
        interactionRegion = glowCore.united(padded).adjusted(
            -motion.corridorSidePadding, -motion.corridorTopPadding,
            motion.corridorSidePadding, motion.corridorBottomPadding);
        const int width = qMin(motion.glowWidth, parentWidget()->width());
        resize(width, motion.haloHeight);
    } else {
        glowCore = interactionRegion = QRect();
    }
    presentControls();
    updateInteraction();
}

void EditorToolbar::presentControls()
{
    QRegion visibleControls;
    for (const auto &item : items) {
        if (item.restingGeometry.isEmpty()) {
            continue;
        }
        const int travel = qMax(motion.travel, item.restingGeometry.bottom() + 1);
        const int offset = reducedMotion ? 0 : qRound((item.progress - 1) * travel);
        const QRect geometry = item.restingGeometry.translated(0, offset);
        item.widget->move(geometry.topLeft());
        item.opacity->setOpacity(item.progress);
        if (item.progress > 0) {
            visibleControls += geometry.intersected(controls->rect());
        }
    }
    updateFade();
    // A nonempty mask outside the widget clips everything while preserving tab focus.
    if (visibleControls.isEmpty()) {
        visibleControls = QRegion(-1, -1, 1, 1);
    }
    if (controls->mask() != visibleControls) {
        controls->setMask(visibleControls);
    }
}

void EditorToolbar::updateFade()
{
    // Keep a single footprint as the buttons drop in at staggered times.
    QRect group;
    qreal progress = 0;
    int offset = 0;
    for (const auto &item : items) {
        if (item.restingGeometry.isEmpty())
            continue;
        group |= item.restingGeometry;
        if (item.progress > progress) {
            progress = item.progress;
            offset = item.widget->y() - item.restingGeometry.y();
        }
    }
    if (progress > 0)
        group.translate(QPoint(0, offset) - editor->viewport()->mapTo(parentWidget(), QPoint()));
    else
        group = {};
    const auto *bar = editor->verticalScrollBar();
    edgeFade->setRegions(bar->value() > bar->minimum(), group, progress);
}

void EditorToolbar::animateControls(bool reveal)
{
    const bool interrupted = controlAnimation.state() == QAbstractAnimation::Running;
    controlAnimation.stop();
    reducedMotion = prefersReducedMotion(this);
    state = reveal ? State::Revealing : State::Hiding;
    const int fullDuration = reducedMotion ? motion.reducedDuration : (reveal ? motion.revealDuration : motion.hideDuration);
    const int stagger = reducedMotion || interrupted ? 0 : (reveal ? motion.revealStagger : motion.hideStagger);
    const qreal target = reveal ? 1 : 0;
    int end = 0;
    for (int i = 0; i < items.size(); ++i) {
        auto &item = items[i];
        item.start = item.progress;
        item.delay = (reveal ? i : items.size() - i - 1) * stagger;
        item.duration = int(std::ceil(fullDuration * qAbs(target - item.start)));
        if (item.duration > 0) {
            end = qMax(end, item.delay + item.duration);
        }
    }
    controlAnimation.setDuration(qMax(1, end));
    controlAnimation.setStartValue(0.0);
    controlAnimation.setEndValue(qreal(qMax(1, end)));
    controlAnimation.start();
    updateInteraction();
}

void EditorToolbar::animateGlow(qreal target, qreal cursorX)
{
    if (target > 0) {
        if (glow == 0 && !glowTimer.isActive())
            reducedMotion = prefersReducedMotion(this);
        glowTargetX = reducedMotion ? QRectF(glowCore).center().x() : cursorX;
        if (glow == 0)
            glowX = glowTargetX;
    }
    glowTarget = target;
    if (!glowTimer.isActive() && (glow != target || (target > 0 && glowX != glowTargetX)))
        glowTimer.start();
}

bool EditorToolbar::ownsControl(const QWidget *widget) const
{
    for (auto *parent = widget; parent; parent = parent->parentWidget()) {
        if (parent == controls) {
            return true;
        }
    }
    return false;
}

bool EditorToolbar::hasOpenPopup() const
{
    return ownsControl(QApplication::activePopupWidget()) ||
           std::any_of(popups.cbegin(), popups.cend(), [](const auto &popup) { return popup && popup->isVisible(); });
}

void EditorToolbar::trackPopup(QWidget *popup)
{
    popups.removeAll(nullptr);
    popups.append(popup);
}

void EditorToolbar::updateInteraction()
{
    if (!isVisible()) {
        return;
    }
    const bool popupOpen = hasOpenPopup();
    if (QGuiApplication::applicationState() != Qt::ApplicationActive ||
        (!window()->isActiveWindow() && !popupOpen)) {
        return;
    }

    const auto point = pointerPosition ? parentWidget()->mapFromGlobal(*pointerPosition) : QPointF();
    const bool eligible = pointerPosition && !glowCore.isEmpty() &&
                          QRectF(window()->rect()).contains(window()->mapFromGlobal(*pointerPosition));
    const QRectF revealZone = QRectF(glowCore).adjusted(
        0, -motion.revealVerticalPadding, 0, motion.revealVerticalPadding);
    const bool inActivation = eligible && revealZone.contains(point) &&
                              (controlPressed || QApplication::mouseButtons() == Qt::NoButton);
    const bool inCorridor = eligible && QRectF(interactionRegion).contains(point);
    const bool held = (!restoringTabFocus && ownsControl(QApplication::focusWidget())) ||
                      popupOpen || controlPressed;
    const qreal nearby = eligible ? proximity(glowCore, point) : 0;

    switch (state) {
    case State::Idle:
    case State::Approaching:
        state = nearby > 0 ? State::Approaching : State::Idle;
        if (held) {
            activationTimer.stop();
            animateControls(true);
        } else if (inActivation) {
            if (!activationTimer.isActive()) {
                activationTimer.start();
            }
        } else {
            activationTimer.stop();
        }
        break;
    case State::Revealing:
    case State::Revealed:
        if (held || inCorridor) {
            dismissalTimer.stop();
        } else if (!dismissalTimer.isActive()) {
            dismissalTimer.start();
        }
        break;
    case State::Hiding:
        if (held || inCorridor) {
            animateControls(true);
        }
        break;
    }

    animateGlow(nearby, point.x());
}

void EditorToolbar::resetInteraction()
{
    activationTimer.stop();
    dismissalTimer.stop();
    controlAnimation.stop();
    glowTimer.stop();
    pointerPosition.reset();
    controlPressed = false;
    state = State::Idle;
    for (auto &item : items) {
        item.progress = 0;
    }
    for (const auto &popup : popups) {
        if (popup && !popup->isWindow()) {
            popup->hide();
        }
    }
    presentControls();
    glow = glowTarget = 0;
    update();
}

bool EditorToolbar::eventFilter(QObject *watched, QEvent *event)
{
    const auto type = event->type();
#if defined(Q_OS_MACOS)
    // Re-entering through the animated toolbar can leave the native cursor hidden.
    if (type == QEvent::Enter && watched == editor->viewport() &&
        !QApplication::overrideCursor() && !QApplication::mouseButtons()) {
        auto *viewport = editor->viewport();
        const auto shape = viewport->cursor().shape();
        if (shape == Qt::IBeamCursor || shape == Qt::BlankCursor) {
            macRestoreEditorPointer();
            viewport->setCursor(Qt::IBeamCursor);
        }
    }
#endif
    if ((watched == parentWidget() && type == QEvent::Resize) ||
        (watched == controls && type == QEvent::LayoutRequest)) {
        positionControls();
        return watched == controls;
    }
    if ((type == QEvent::WindowActivate || type == QEvent::WindowDeactivate) &&
        (watched == window() || watched == window()->windowHandle())) {
        windowChangeTimer.start();
    }
    if (type == QEvent::Show || type == QEvent::Hide) {
        auto *widget = qobject_cast<QWidget *>(watched);
        if (widget && ((widget->isWindow() && ownsControl(widget)) || popups.contains(widget))) {
            windowChangeTimer.start();
        }
    }
    if (type == QEvent::MouseMove || type == QEvent::MouseButtonPress || type == QEvent::MouseButtonRelease) {
        const auto *widget = qobject_cast<QWidget *>(watched);
        if (watched == window()->windowHandle() || (widget && widget->window() == window())) {
            const auto position = static_cast<QMouseEvent *>(event)->globalPosition();
            if (type == QEvent::MouseMove && pointerPosition == position) {
                return false;
            }
            pointerPosition = position;
            if (type == QEvent::MouseButtonPress && ownsControl(widget)) {
                controlPressed = true;
            } else if (type == QEvent::MouseButtonRelease) {
                controlPressed = false;
            }
            updateInteraction();
        }
    } else if (type == QEvent::Enter && watched == window()) {
        pointerPosition = static_cast<QEnterEvent *>(event)->globalPosition();
        updateInteraction();
    } else if (type == QEvent::Leave && (watched == window() || watched == window()->windowHandle())) {
        pointerPosition.reset();
        updateInteraction();
    } else if (type == QEvent::UngrabMouse && controlPressed) {
        controlPressed = false;
        updateInteraction();
    } else if (type == QEvent::Move && (watched == window() || watched == parentWidget())) {
        updateInteraction();
    }
    return QWidget::eventFilter(watched, event);
}

void EditorToolbar::paintEvent(QPaintEvent *)
{
    if (glow <= 0 || glowCore.isEmpty()) {
        return;
    }

    // Mask only the glow, leaving the editor underneath untouched.
    const int edge = parentWidget()->width() - x();
    const int margin = motion.edgeFadeWidth;
    QRect tab;
    if (tabBar && tabBar->isVisible()) {
        tab = tabBar->activeTabFootprint();
        tab.translate(mapFromGlobal(tabBar->mapToGlobal(QPoint())).x(), 0);
    }
    const bool nearTab = !tab.isEmpty() && tab.left() < width() + margin && tab.right() >= -margin;
    QImage layer;
    if (nearTab || edge < width() + margin) {
        const qreal scale = devicePixelRatioF();
        layer = QImage(size() * scale, QImage::Format_ARGB32_Premultiplied);
        layer.setDevicePixelRatio(scale);
        layer.fill(Qt::transparent);
    }
    QPainter painter(layer.isNull() ? static_cast<QPaintDevice *>(this) : &layer);
    const QColor background = parentWidget()->palette().color(QPalette::Window);
    const QColor seam = background.lightnessF() > 0.65 ? lightThemeSeam : silver;
    const auto shade = [&](qreal opacity) {
        QColor color = seam;
        color.setAlphaF(motion.glowStrength * glow * opacity);
        return color;
    };

    painter.save();
    painter.scale(width() / 2.0, motion.haloHeight);
    QRadialGradient halo(QPointF(1, 0), 1);
    halo.setColorAt(0, shade(motion.haloOpacity));
    halo.setColorAt(0.4, shade(motion.haloOpacity * 0.45));
    halo.setColorAt(0.78, shade(motion.haloOpacity * 0.07));
    halo.setColorAt(1, shade(0));
    painter.fillRect(QRectF(0, 0, 2, 1), halo);
    painter.restore();

    QLinearGradient core(0, 0, width(), 0);
    core.setColorAt(0, shade(0));
    core.setColorAt(0.22, shade(motion.coreOpacity * 0.35));
    core.setColorAt(0.5, shade(motion.coreOpacity));
    core.setColorAt(0.78, shade(motion.coreOpacity * 0.35));
    core.setColorAt(1, shade(0));
    painter.fillRect(QRect(0, 0, width(), motion.coreHeight), core);

    if (!layer.isNull()) {
        painter.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        const auto fadeTo = [&](int start, int end, const QRect &area) {
            QLinearGradient fade(start, 0, end, 0);
            fade.setColorAt(0, Qt::black);
            fade.setColorAt(0.25, QColor(0, 0, 0, 215));
            fade.setColorAt(0.75, QColor(0, 0, 0, 40));
            fade.setColorAt(1, Qt::transparent);
            painter.fillRect(area.intersected(rect()), fade);
        };
        if (edge < width() + margin)
            fadeTo(edge - margin, edge, rect());
        if (nearTab) {
            const int left = tab.left();
            const int right = left + tab.width();
            painter.fillRect(QRect(left, 0, tab.width(), height()), Qt::transparent);
            fadeTo(left - margin, left, QRect(left - margin, 0, margin, height()));
            fadeTo(right + margin, right, QRect(right, 0, margin, height()));
        }
        painter.end();
        QPainter(this).drawImage(QPoint(0, 0), layer);
    }
}

void EditorToolbar::revealSearchResult(const QString &query)
{
    const auto *rich = qobject_cast<QTextEdit *>(editor);
    const auto *plain = qobject_cast<QPlainTextEdit *>(editor);
    const auto selection = rich ? rich->textCursor() : plain->textCursor();
    QString match = selection.selectedText();
    match.replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
    if (!selection.hasSelection() || match.compare(query, Qt::CaseInsensitive) != 0) {
        return;
    }

    // Only explicit search navigation adjusts scrolling for the overlay.
    const QPoint origin = editor->viewport()->mapTo(parentWidget(), QPoint());
    QScrollBar *bar = editor->verticalScrollBar();
    while (bar->value() > bar->minimum()) {
        const QRect result = (rich ? searchResultRect(rich) : searchResultRect(plain)).translated(origin);
        int overlap = 0;
        for (const auto &item : items) {
            if (item.restingGeometry.adjusted(0, 0, 0, fadeExtent).intersects(result)) {
                overlap = qMax(overlap, item.restingGeometry.bottom() + 1 + fadeExtent - result.top());
            }
        }
        if (overlap == 0 || result.height() + controls->height() + fadeExtent >= editor->viewport()->height()) {
            return;
        }
        const int before = bar->value();
        bar->setValue(before - (rich ? overlap : 1));
        if (bar->value() >= before) {
            return;
        }
    }
}
