#include "searchWidget.h"

#include <QApplication>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QPalette>
#include <QPainter>
#include <QScopedValueRollback>

SearchWidget::SearchWidget(QWidget *parent)
    : QWidget(parent)
{
    setStyleSheet(QStringLiteral("SearchWidget { background: transparent; border: none; }"));

    lineEdit = new QLineEdit(this);
    lineEdit->setMinimumWidth(128);
    lineEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    lineEdit->setAccessibleName(tr("Search"));
    lineEdit->setStyleSheet(QStringLiteral("background: transparent; border: none; color: #FFFFFF;"));
    QPalette palette = lineEdit->palette();
    palette.setColor(QPalette::Highlight, QColor("#84e0a5"));
    palette.setColor(QPalette::HighlightedText, QColor("#2C2C2C"));
    lineEdit->setPalette(palette);

    searchButton = new QPushButton(this);
    searchButton->setFixedSize(16, 16);
    searchButton->setIconSize(searchButton->size());
    QPixmap restingIcon(":/icons/search_silent.png");
    {
        QPainter painter(&restingIcon);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(restingIcon.rect(), QColor("#5A5A5A"));
    }
    restingSearchIcon = QIcon(restingIcon);
    bottomLine = new QWidget(this);
    bottomLine->setObjectName(QStringLiteral("editorSearchFrame"));

    auto *inputLayout = new QHBoxLayout(bottomLine);
    inputLayout->setContentsMargins(4, 0, 4, 0);
    inputLayout->setSpacing(0);
    inputLayout->addWidget(lineEdit);
    inputLayout->addWidget(searchButton);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(bottomLine);

    lineEdit->installEventFilter(this);
    searchButton->installEventFilter(this);
    connect(lineEdit, &QLineEdit::returnPressed, this, [this] { handleSearch(lineEdit->text()); });
    connect(lineEdit, &QLineEdit::textChanged, this, [this] {
        if (isOnSearch) {
            isOnSearch = false;
            emit onClear();
        }
        updateAppearance();
    });
    connect(searchButton, &QPushButton::clicked, this, [this] {
        if (isOnSearch) {
            handleClear();
        } else {
            handleSearch(lineEdit->text());
        }
    });
    updateAppearance();
}

void SearchWidget::handleSearch(const QString &text)
{
    lineEdit->setFocus();
    if (!text.isEmpty()) {
        emit onSearch(text);
        if (lineEdit->text() != text) {
            const QScopedValueRollback<bool> guard(isOnSearch, false);
            lineEdit->setText(text);
        }
        lineEdit->selectAll();
        isOnSearch = true;
    }
    updateAppearance();
}

void SearchWidget::handleClear()
{
    isOnSearch = false;
    lineEdit->clear();
    lineEdit->clearFocus();
    emit onClear();
    updateAppearance();
}

bool SearchWidget::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == searchButton && (event->type() == QEvent::Enter || event->type() == QEvent::Leave)) {
        isIconHovered = event->type() == QEvent::Enter;
        updateAppearance();
    }
    if (obj == lineEdit) {
        if (event->type() == QEvent::FocusOut) {
            const auto reason = static_cast<QFocusEvent *>(event)->reason();
            if (reason != Qt::PopupFocusReason && reason != Qt::ActiveWindowFocusReason &&
                QApplication::focusWidget() != searchButton) {
                lineEdit->clear();
            }
            updateAppearance();
        } else if (event->type() == QEvent::FocusIn) {
            updateAppearance();
        } else if (isOnSearch && event->type() == QEvent::KeyPress) {
            const auto *key = static_cast<QKeyEvent *>(event);
            if (key->key() == Qt::Key_Up) {
                emit onSearchPrev(lineEdit->text());
                return true;
            }
            if (key->key() == Qt::Key_Down) {
                emit onSearch(lineEdit->text());
                return true;
            }
        }
    }
    return QWidget::eventFilter(obj, event);
}

void SearchWidget::enterEvent(QEnterEvent *event)
{
    QWidget::enterEvent(event);
    isHovered = true;
    updateAppearance();
}

void SearchWidget::leaveEvent(QEvent *event)
{
    QWidget::leaveEvent(event);
    isHovered = false;
    updateAppearance();
}

void SearchWidget::updateAppearance()
{
    const bool highlighted = isOnSearch || isHovered || lineEdit->hasFocus();
    const QString frameStyle = QStringLiteral(
        "#editorSearchFrame { background: #262626; border: 1px solid %1; border-radius: 6px; }")
        .arg(highlighted ? QStringLiteral("#BDBDBD") : QStringLiteral("#393B3B"));
    if (bottomLine->styleSheet() != frameStyle) {
        bottomLine->setStyleSheet(frameStyle);
    }

    const QString iconStyle = isOnSearch
        ? QStringLiteral(
            "QPushButton { border: none; background: transparent; border-image: url(:/icons/tab_close.png); }"
            "QPushButton:hover, QPushButton:focus, QPushButton:pressed { border-image: url(:/icons/tab_hover.png); }")
        : QStringLiteral("QPushButton { border: none; background: transparent; }");
    if (searchButton->styleSheet() != iconStyle) {
        searchButton->setStyleSheet(iconStyle);
        searchButton->setAccessibleName(isOnSearch ? tr("Clear search") : tr("Search"));
    }

    if (isOnSearch) {
        searchButton->setIcon(QIcon());
    } else if (isHovered && isIconHovered) {
        searchButton->setIcon(QIcon(":/icons/search_hover.png"));
    } else if (highlighted) {
        searchButton->setIcon(QIcon(":/icons/search_silent.png"));
    } else {
        searchButton->setIcon(restingSearchIcon);
    }
}

void SearchWidget::loseAttention()
{
    if (!isOnSearch) {
        lineEdit->clear();
        lineEdit->clearFocus();
    }
}
