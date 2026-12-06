#ifndef MARKDOWNVIEWTAB_H
#define MARKDOWNVIEWTAB_H

#include <QWidget>
#include <QGridLayout>
#include <QScrollBar>
#include <QPushButton>
#include <QLineEdit>
#include <QMargins>
#include <QIcon>
#include <QPixmap>
#include <QLabel>
#include <QDebug>
#include <QFileDialog>
#include <QMessageBox>
#include <QFile>

#include "qmarkdowntextedit.h"
#include "searchWidget.h"
#include "basetextedittab.h"

class MarkdownViewTab : public BaseTextEditTab {
    Q_OBJECT

public:
    explicit MarkdownViewTab(const QString &content, const QString &filePath, QWidget *parent = nullptr);
    QString getTextContent() const override;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    QMarkdownTextEdit *textEdit;
    QString currentFilePath;
    QScrollBar *vScrollBar;
    QHBoxLayout *globalLayout;
    QHBoxLayout *topLeftLayout;
    QHBoxLayout *bottomLeftLayout;
    int toolbarInset = 0;
    bool syncingScrollBar = false;

    void setupTextEdit(const QString &content);
    void setupScrollBar();
    void syncScrollBar();
    void setScrollPosition(int position);
    void updateScrollBar(int position);
    bool scrollWithWheel(QWheelEvent *event);
    int lineScrollStep() const;
    void activateHighlightMode();
    void deactivateHighlightMode();
    void editContent();
    void showImageFunc(const QString &imagePath, QPoint lastMousePos);
    void hideImageFunc();

signals:
    void showImageAt(const QString &imagePath, QPoint lastMousePos);
    void hideImage();

};

#endif // MARKDOWNVIEWTAB_H
