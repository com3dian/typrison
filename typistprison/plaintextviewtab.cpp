/*
PlaintextViewTab


*/

#include "plaintextviewtab.h"
#include "editortoolbar.h"
#include "utils/opticalmargineditor.h"


PlaintextViewTab::PlaintextViewTab(const QString &content, const QString &filePath, QWidget *parent)
    : BaseTextEditTab(content, filePath, parent), 
      vScrollBar(new QScrollBar(Qt::Vertical, this))
{
    auto *editorArea = new QWidget(this);
    textEdit = new OpticalMarginEditor<PlaintextEdit>(editorArea);
    auto *topLeftWidget = new QWidget(editorArea);
    globalLayout = new QHBoxLayout(this);
    topLeftLayout = new QHBoxLayout(topLeftWidget);
    bottomLeftLayout = new QHBoxLayout(editorArea);

    globalLayout->setContentsMargins(0, 0, 0, 0);
    globalLayout->setSpacing(0);
    topLeftLayout->setContentsMargins(0, 0, 0, 0);
    topLeftLayout->setSpacing(16);
    bottomLeftLayout->setContentsMargins(0, 0, 0, 0);
    bottomLeftLayout->setSpacing(0);

    QSpacerItem *topLeftSpacerLeft1 = new QSpacerItem(64, 20, QSizePolicy::Expanding, QSizePolicy::Maximum);
    QSpacerItem *topLeftSpacerLeft2 = new QSpacerItem(64, 20, QSizePolicy::Expanding, QSizePolicy::Minimum);
    QSpacerItem *topLeftSpacerRight = new QSpacerItem(20, 20, QSizePolicy::Fixed, QSizePolicy::Minimum);

    auto *searchWidget = new SearchWidget(topLeftWidget);
    
    topLeftLayout->addItem(topLeftSpacerLeft1);
    topLeftLayout->addItem(topLeftSpacerLeft2);
    topLeftLayout->addWidget(searchWidget);
    topLeftLayout->addItem(topLeftSpacerRight);

    QMargins margins = topLeftWidget->contentsMargins();
    margins.setTop(8); // Set the desired top margin
    topLeftWidget->setContentsMargins(margins);

    bottomLeftLayout->addWidget(textEdit);
    globalLayout->addWidget(editorArea, 1);
    globalLayout->addWidget(vScrollBar);
    auto *toolbar = new EditorToolbar(textEdit, topLeftWidget, editorArea);

    setupTextEdit(content);
    setupScrollBar();
    syncScrollBar();

    connect(textEdit, &PlaintextEdit::onPlaintextSearch, searchWidget, &SearchWidget::handleSearch);
    connect(textEdit, &PlaintextEdit::focusGained, searchWidget, &SearchWidget::loseAttention);
    connect(textEdit, &PlaintextEdit::textChanged, this, &PlaintextViewTab::editContent);
    connect(searchWidget, &SearchWidget::onSearch, textEdit, &PlaintextEdit::search);
    connect(searchWidget, &SearchWidget::onClear, textEdit, &PlaintextEdit::clearSearch);
    connect(searchWidget, &SearchWidget::onSearchPrev, textEdit, &PlaintextEdit::searchPrev);
    connect(searchWidget, &SearchWidget::onSearch, toolbar, &EditorToolbar::revealSearchResult);
    connect(searchWidget, &SearchWidget::onSearchPrev, toolbar, &EditorToolbar::revealSearchResult);
}

void PlaintextViewTab::setupTextEdit(const QString &content) {
    textEdit->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    textEdit->setStyleSheet(
        "QTextEdit {"
        "   background-color: transparent;"
        "   border: none;"
        "   color: #FFFFFF;"
        "}"
        );
    textEdit->setMinimumWidth(480); // Adjust the minimum width as needed
    textEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    QTextDocument *doc = textEdit->document();
    doc->setDocumentMargin(defaultDocumentMargin);
    textEdit->load(content);
    doc->clearUndoRedoStacks();
}

void PlaintextViewTab::setupScrollBar() {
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

    connect(vScrollBar, &QScrollBar::valueChanged, textEdit->verticalScrollBar(), &QScrollBar::setValue);
    connect(textEdit->verticalScrollBar(), &QScrollBar::valueChanged, vScrollBar, &QScrollBar::setValue);
    connect(textEdit->verticalScrollBar(), &QScrollBar::rangeChanged, this, &PlaintextViewTab::syncScrollBar);
}

void PlaintextViewTab::syncScrollBar() {
    QScrollBar* internalScrollBar = textEdit->verticalScrollBar();
    vScrollBar->setRange(internalScrollBar->minimum(), internalScrollBar->maximum());
    vScrollBar->setPageStep(internalScrollBar->pageStep());
    vScrollBar->setValue(internalScrollBar->value());
    vScrollBar->setVisible(internalScrollBar->minimum() != internalScrollBar->maximum());
}

void PlaintextViewTab::editContent() {
    emit onChangeTabName(QFileInfo(currentFilePath).fileName() + "*");
}

QString PlaintextViewTab::getTextContent() const {
    return textEdit->toPlainText();
}
