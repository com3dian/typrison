#include "markdownviewtab.h"
#include "editortoolbar.h"

#include <QApplication>
#include <QScopedValueRollback>
#include <QTextBlock>
#include <QWheelEvent>


MarkdownViewTab::MarkdownViewTab(const QString &content, const QString &filePath, QWidget *parent)
    : BaseTextEditTab(content, filePath, parent),
      textEdit(new QMarkdownTextEdit(this)), 
      vScrollBar(new QScrollBar(Qt::Vertical, this))
{
    // Remove currentFilePath initialization as it's handled by BaseTextEditTab
    globalLayout = new QHBoxLayout(this);
    topLeftLayout = new QHBoxLayout();
    bottomLeftLayout = new QHBoxLayout();

    globalLayout->setContentsMargins(0, 0, 0, 0);
    globalLayout->setSpacing(0);
    topLeftLayout->setContentsMargins(0, 0, 0, 0);
    topLeftLayout->setSpacing(16);
    bottomLeftLayout->setContentsMargins(16, 0, 16, 16);
    bottomLeftLayout->setSpacing(0);

    QSpacerItem *topLeftSpacerLeft1 = new QSpacerItem(64, 20, QSizePolicy::Expanding, QSizePolicy::Maximum);
    QSpacerItem *topLeftSpacerLeft2 = new QSpacerItem(64, 20, QSizePolicy::Expanding, QSizePolicy::Minimum);
    QSpacerItem *topLeftSpacerRight = new QSpacerItem(20, 20, QSizePolicy::Fixed, QSizePolicy::Minimum);

    SearchWidget *searchWidget = new SearchWidget();

    topLeftLayout->addItem(topLeftSpacerLeft1);
    topLeftLayout->addItem(topLeftSpacerLeft2);
    topLeftLayout->addWidget(searchWidget);
    topLeftLayout->addItem(topLeftSpacerRight);

    QWidget *topLeftWidget = new QWidget(this);
    topLeftWidget->setLayout(topLeftLayout);

    QMargins margins = topLeftWidget->contentsMargins();
    margins.setTop(8); // Set the desired top margin
    topLeftWidget->setContentsMargins(margins);

    bottomLeftLayout->addWidget(textEdit);
    auto *editorArea = new QWidget(this);
    editorArea->setLayout(bottomLeftLayout);
    globalLayout->addWidget(editorArea, 1);
    globalLayout->addWidget(vScrollBar);
    auto *toolbar = new EditorToolbar(textEdit, vScrollBar, topLeftWidget, editorArea);

    toolbarInset = toolbar->openingInset(16);
    setupTextEdit(content);
    textEdit->setToolbarTopInset(toolbarInset);
    textEdit->viewport()->installEventFilter(this);
    setupScrollBar();
    syncScrollBar();

    setLayout(globalLayout);
    connect(textEdit, &QMarkdownTextEdit::onMarkdownSearch, searchWidget, &SearchWidget::handleSearch);
    connect(textEdit, &QMarkdownTextEdit::focusGained, searchWidget, &SearchWidget::loseAttention);
    connect(textEdit, &QMarkdownTextEdit::onSave, this, &MarkdownViewTab::saveContent);
    connect(textEdit, &QMarkdownTextEdit::textChanged, this, &MarkdownViewTab::editContent);
    connect(textEdit, &QMarkdownTextEdit::showImageAt, this, &MarkdownViewTab::showImageFunc);
    connect(textEdit, &QMarkdownTextEdit::hideImage, this, &MarkdownViewTab::hideImageFunc);
    connect(searchWidget, &SearchWidget::onSearch, textEdit, &QMarkdownTextEdit::search);
    connect(searchWidget, &SearchWidget::onClear, textEdit, &QMarkdownTextEdit::clearSearch);
    connect(searchWidget, &SearchWidget::onSearchPrev, textEdit, &QMarkdownTextEdit::searchPrev);
    connect(searchWidget, &SearchWidget::onSearch, toolbar, &EditorToolbar::revealSearchResult);
    connect(searchWidget, &SearchWidget::onSearchPrev, toolbar, &EditorToolbar::revealSearchResult);
}

void MarkdownViewTab::setupTextEdit(const QString &content) {
    textEdit->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    textEdit->load(content);
    textEdit->setStyleSheet(
        "QMarkdownTextEdit {"
        "   background-color: transparent;"
        "   border: none;"
        "   color: #FFFFFF;"
        "}"
    );
    textEdit->setMinimumWidth(400); // Adjust the minimum width as needed
    textEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    QTextDocument *doc = textEdit->document();
    QTextFrame *rootFrame = doc->rootFrame();
    QTextFrameFormat format = rootFrame->frameFormat();
    format.setTopMargin(16);
    format.setBottomMargin(16);
    format.setLeftMargin(16);
    format.setRightMargin(16);
    rootFrame->setFrameFormat(format);
    doc->clearUndoRedoStacks();
}

void MarkdownViewTab::setupScrollBar() {
    vScrollBar->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Expanding);
    vScrollBar->setStyleSheet(
        "QScrollBar:vertical {"
        "    border: none;"
        "    background: transparent;"
        "    width: 8px;"
        "    margin: 0px 0px 0px 0px;"
        "}"
        "QScrollBar::handle:vertical {"
        "    background: #262626;"
        "    min-height: 32px;"
        "    border-radius: 4px;"
        "}"
        "QScrollBar::handle:vertical:hover {"
        "    background: #1f2020;"
        "}"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {"
        "    height: 0px;"
        "}"
        "QScrollBar::up-arrow:vertical, QScrollBar::down-arrow:vertical {"
        "    height: 0px;"
        "    width: 0px;"
        "}"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {"
        "    background: none;"
        "}"
        );

    connect(vScrollBar, &QScrollBar::valueChanged, this, &MarkdownViewTab::setScrollPosition);
    connect(textEdit->verticalScrollBar(), &QScrollBar::valueChanged, this, &MarkdownViewTab::syncScrollBar);
    // Let Qt settle the range and value after a viewport resize.
    connect(textEdit->verticalScrollBar(), &QScrollBar::rangeChanged,
            this, &MarkdownViewTab::syncScrollBar, Qt::QueuedConnection);
}

int MarkdownViewTab::lineScrollStep() const
{
    return qMax(1, textEdit->fontMetrics().lineSpacing());
}

void MarkdownViewTab::syncScrollBar()
{
    if (syncingScrollBar) {
        return;
    }
    const QScopedValueRollback<bool> guard(syncingScrollBar, true);
    const QScrollBar *native = textEdit->verticalScrollBar();
    const int nativeOffset = native->value() - native->minimum();
    int position = vScrollBar->value();
    const int step = lineScrollStep();
    if (nativeOffset != qMax(0, position - toolbarInset) / step) {
        position = toolbarInset + nativeOffset * step;
    }
    textEdit->setToolbarTopInset(qMax(0, toolbarInset - position));
    updateScrollBar(position);
}

void MarkdownViewTab::setScrollPosition(int position)
{
    if (syncingScrollBar) {
        return;
    }
    const QScopedValueRollback<bool> guard(syncingScrollBar, true);
    QScrollBar *native = textEdit->verticalScrollBar();

    // The leading region scrolls in pixels. Qt still owns the wrapped-line
    // scroll positions once the inset is gone.
    textEdit->setToolbarTopInset(qMax(0, toolbarInset - position));
    native->setValue(native->minimum() + qMax(0, position - toolbarInset) / lineScrollStep());
    updateScrollBar(position);
}

void MarkdownViewTab::updateScrollBar(int position)
{
    const QScrollBar *native = textEdit->verticalScrollBar();
    const int step = lineScrollStep();
    const int nativeRange = native->maximum() - native->minimum();
    const int maximum = nativeRange > 0 || position > 0 ? toolbarInset + nativeRange * step : 0;
    vScrollBar->setRange(0, maximum);
    vScrollBar->setSingleStep(step);
    vScrollBar->setPageStep(qMax(1, native->pageStep()) * step);
    vScrollBar->setValue(position);
    vScrollBar->setVisible(maximum > 0);
}

bool MarkdownViewTab::scrollWithWheel(QWheelEvent *event)
{
    const QPoint pixels = event->pixelDelta();
    const QPoint angle = event->angleDelta();
    const QPoint delta = pixels.isNull() ? angle : pixels;
    if (event->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier) ||
        qAbs(delta.x()) > qAbs(delta.y()) || !delta.y() || vScrollBar->maximum() == 0) {
        return false;
    }

    const int amount = pixels.isNull()
        ? qRound(angle.y() / 120.0 * QApplication::wheelScrollLines() * lineScrollStep())
        : pixels.y();
    vScrollBar->setValue(vScrollBar->value() - amount);
    event->accept();
    return true;
}

bool MarkdownViewTab::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Wheel && watched == textEdit->viewport() &&
        scrollWithWheel(static_cast<QWheelEvent *>(event))) {
        return true;
    }
    return BaseTextEditTab::eventFilter(watched, event);
}

void MarkdownViewTab::wheelEvent(QWheelEvent *event)
{
    if (!scrollWithWheel(event)) {
        BaseTextEditTab::wheelEvent(event);
    }
}

void MarkdownViewTab::editContent() {
    emit onChangeTabName(QFileInfo(currentFilePath).fileName() + "*");
}

QString MarkdownViewTab::getTextContent() const {
    return textEdit->toPlainText();
}

void MarkdownViewTab::showImageFunc(const QString &imagePath, QPoint lastMousePos) {
    emit showImageAt(imagePath, lastMousePos);
}

void MarkdownViewTab::hideImageFunc() {
    emit hideImage();
}
