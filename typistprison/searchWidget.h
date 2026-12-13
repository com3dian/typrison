#ifndef SEARCHWIDGET_H
#define SEARCHWIDGET_H

#include <QWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>

class SearchWidget : public QWidget
{
    Q_OBJECT
public:
    explicit SearchWidget(QWidget *parent = nullptr);

signals:
    void onSearch(const QString &text);
    void onSearchPrev(const QString &text);
    void onClear();

public slots:
    void handleSearch(const QString &text);
    void loseAttention();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    void handleClear();
    void updateAppearance();

    QLineEdit *lineEdit;
    QPushButton *searchButton;
    QWidget *bottomLine;
    QIcon restingSearchIcon;
    bool isIconHovered = false;
    bool isHovered = false;
    bool isOnSearch = false;
};

#endif // SEARCHWIDGET_H
