#ifndef EDITORTOOLBAR_H
#define EDITORTOOLBAR_H

#include <QImage>
#include <QPointer>
#include <QWidget>

class QAbstractScrollArea;
class QScrollBar;

class EditorToolbar : public QWidget {
public:
    EditorToolbar(QAbstractScrollArea *editor, QScrollBar *scrollBar,
                  QWidget *controls, QWidget *editorArea);

    int openingInset(int textPadding) const;
    void revealSearchResult(const QString &query);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    void positionControls();
    void scheduleCursorReveal();
    void revealCursor(bool includeSelection = false);
    QRect blurSampleRect() const;
    void scheduleBackdrop();
    void captureBackdrop();

    QAbstractScrollArea *editor;
    QPointer<QWidget> viewport;
    QScrollBar *scrollBar;
    QWidget *controls;
    QImage lastSample;
    QImage backdrop;
    bool capturePending = false;
    bool paintingViewport = false;
    bool revealPending = false;
};

#endif
