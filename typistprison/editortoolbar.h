#ifndef EDITORTOOLBAR_H
#define EDITORTOOLBAR_H

#include <QList>
#include <QPointer>
#include <QTimer>
#include <QVariantAnimation>
#include <QWidget>

#include <optional>

class CustomTabBar;
class QAbstractScrollArea;
class QGraphicsOpacityEffect;

class EditorToolbar : public QWidget {
public:
    EditorToolbar(QAbstractScrollArea *editor, QWidget *controls, QWidget *editorArea);

    void revealSearchResult(const QString &query);
    void trackPopup(QWidget *popup);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    enum class State { Idle, Approaching, Revealing, Revealed, Hiding };

    struct Control {
        QWidget *widget;
        QGraphicsOpacityEffect *opacity;
        QRect restingGeometry;
        qreal progress = 0;
        qreal start = 0;
        int delay = 0;
        int duration = 0;
    };

    void positionControls();
    void presentControls();
    void updateFade();
    void updateInteraction();
    void resetInteraction();
    void animateControls(bool reveal);
    void animateGlow(qreal target, qreal cursorX);
    bool ownsControl(const QWidget *widget) const;
    bool hasOpenPopup() const;

    QAbstractScrollArea *editor;
    QWidget *controls;
    class EditorEdgeFade;
    EditorEdgeFade *edgeFade;
    QPointer<CustomTabBar> tabBar;
    QList<Control> items;
    QList<QPointer<QWidget>> popups;
    QRect glowCore;
    QRect interactionRegion;
    std::optional<QPointF> pointerPosition;
    State state = State::Idle;
    QTimer activationTimer;
    QTimer dismissalTimer;
    QTimer windowChangeTimer;
    QVariantAnimation controlAnimation;
    QTimer glowTimer;
    qreal glowX = 0;
    qreal glowTargetX = 0;
    qreal glow = 0;
    qreal glowTarget = 0;
    bool restoringTabFocus = false;
    bool controlPressed = false;
    bool reducedMotion = false;
};

#endif
