/*
The tabbar that is the tabbar actually showing at the top of the app.
used in functionBar.

+---------------------+
| file.cell.txt      x \ file.txt   x | another_file.txt   x
+                       +------------------------------------

this tabbar has a twin tab widget `customtabwidget`, all actions from customtabwidget
are synced to this tabbar, and vice versa.
*/

#include "customtabbar.h"
#include <QApplication>
#include <QGraphicsOpacityEffect>
#include <QIcon>
#include <QLinearGradient>
#include <QMouseEvent> // For mouse events
#include <QProxyStyle>
#include <QPainterPathStroker>
#include <QResizeEvent>
#include <QScopedValueRollback>

namespace {
constexpr int minimumTabWidth = 110;
constexpr int tabLabelLeftPadding = 16;
constexpr int tabCloseRightMargin = 16;
constexpr auto tabLabelAlignment = Qt::AlignLeft | Qt::AlignVCenter;
constexpr int leftCornerRadius = 4;
constexpr int leftCornerInset = 2 * leftCornerRadius;
constexpr int selectedTabTop = 8;
constexpr int selectedTabBorderWidth = 2;
constexpr int selectedTabPathTop = selectedTabTop + selectedTabBorderWidth / 2;
constexpr int scrollButtonWidth = 16;
constexpr int rightScrollButtonInset = 8;
constexpr int edgeFadeDuration = 220;
constexpr qreal edgeFadeWidth = 64.0;
const QColor tabStripBackground("#1F2020");
const QColor selectedTabBackground("#2C2C2C");

QPainterPath cornerMask(const QRect &rect, const QPainterPath &tabPath, qreal devicePixelRatio) {
    // Leave room for the centered border and its antialiased fringe.
    QPainterPathStroker border;
    border.setWidth(selectedTabBorderWidth + 1.0 / devicePixelRatio);
    const QPainterPath tabWithBorder = tabPath.united(border.createStroke(tabPath));

    QPainterPath mask;
    mask.addRect(QRectF(rect));
    return mask.subtracted(tabWithBorder);
}
}

// Keep the edge buttons in Qt's native tab-scrolling layout.
class EdgeScrollButtonsStyle : public QProxyStyle {
public:
    bool reserveFullButtonWidth = false;

    int pixelMetric(PixelMetric metric, const QStyleOption *option,
                    const QWidget *widget) const override {
        if (metric == PM_TabBarScrollButtonWidth)
            return scrollButtonWidth;
        return QProxyStyle::pixelMetric(metric, option, widget);
    }

    QRect subElementRect(SubElement element, const QStyleOption *option,
                         const QWidget *widget) const override {
        if (element == SE_TabBarScrollLeftButton || element == SE_TabBarScrollRightButton) {
            const int buttonWidth = pixelMetric(PM_TabBarScrollButtonWidth, option, widget);
            const int x = element == SE_TabBarScrollLeftButton
                ? option->rect.left() : option->rect.right() - buttonWidth + 1;
            constexpr int verticalMargin = 8;
            const QRect buttonRect(x, option->rect.top() + verticalMargin, buttonWidth,
                                   qMax(0, option->rect.height() - 2 * verticalMargin));
            QRect layoutRect = visualRect(option->direction, option->rect, buttonRect);
            const auto rightElement = option->direction == Qt::RightToLeft
                ? SE_TabBarScrollLeftButton : SE_TabBarScrollRightButton;
            if (element == rightElement && !reserveFullButtonWidth) {
                // Qt anchors the actual button by its right edge and uses this
                // narrower rectangle for scrolling. Let it overlap the tab's padding.
                constexpr int closeArrowGap = 4;
                const int overlap = qBound(0, tabCloseRightMargin - closeArrowGap, buttonWidth - 1);
                layoutRect.setLeft(layoutRect.left() + overlap);
            }
            return layoutRect;
        }
        if (reserveFullButtonWidth && (element == SE_TabBarTearIndicatorLeft
                                      || element == SE_TabBarTearIndicatorRight)) {
            return {};
        }
        return QProxyStyle::subElementRect(element, option, widget);
    }
};

namespace {
class TopLeftTabCurveWidget : public QWidget {
public:
    explicit TopLeftTabCurveWidget(QWidget *parent = nullptr)
        : QWidget(parent) {
        setObjectName("TopLeftTabCurveWidget");
        setFixedSize(32, 48);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_TranslucentBackground);
    }

protected:
    void paintEvent(QPaintEvent *event) override {
        Q_UNUSED(event);

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        constexpr int radius = leftCornerRadius;
        const QRect widgetRect = rect();
        const int xLeftTopCorner = widgetRect.left() + leftCornerInset;
        const int xLeftBottomCorner = widgetRect.left();
        const int yTopCorner = widgetRect.top() + selectedTabPathTop;
        const int yBottomCorner = widgetRect.bottom() + 2;

        QPainterPath areaUnderCurve;
        areaUnderCurve.moveTo(xLeftBottomCorner, yBottomCorner);
        areaUnderCurve.quadTo(xLeftTopCorner, yBottomCorner,
                              xLeftTopCorner, yBottomCorner - 2 * radius);
        areaUnderCurve.lineTo(xLeftTopCorner, yTopCorner + radius);
        areaUnderCurve.quadTo(xLeftTopCorner, yTopCorner,
                              xLeftTopCorner + radius, yTopCorner);
        areaUnderCurve.lineTo(widgetRect.right() + 1, yTopCorner);
        areaUnderCurve.lineTo(widgetRect.right() + 1, yBottomCorner);
        areaUnderCurve.closeSubpath();

        painter.setPen(Qt::NoPen);
        painter.setBrush(tabStripBackground);
        painter.drawPath(cornerMask(widgetRect, areaUnderCurve, devicePixelRatioF()));
    }
};

class TopRightTabCurveWidget : public QWidget {
public:
    explicit TopRightTabCurveWidget(QWidget *parent = nullptr)
        : QWidget(parent) {
        setObjectName("TopRightTabCurveWidget");
        setFixedSize(24, 48);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_TranslucentBackground);
    }

protected:
    void paintEvent(QPaintEvent *event) override {
        Q_UNUSED(event);

        QPainter painter(this);

        painter.setRenderHint(QPainter::Antialiasing);
        const int slant = 2;
        const int radius = 4;
        const int moveLeft = 2;
        const QRect widgetRect = rect();
        const int xRightTopCorner = widgetRect.right() - slant - moveLeft;
        const int xRightBottomCorner = widgetRect.right() + slant - moveLeft;
        const int yTopCorner = widgetRect.top() + selectedTabPathTop;
        const int yBottomCorner = widgetRect.bottom() + 2;

        QPainterPath areaUnderCurve;
        areaUnderCurve.moveTo(widgetRect.left(), yBottomCorner);
        areaUnderCurve.lineTo(widgetRect.left(), yTopCorner);
        areaUnderCurve.lineTo(xRightTopCorner - 2.5 * radius, yTopCorner);
        areaUnderCurve.quadTo(xRightTopCorner - 1.75 * radius, yTopCorner,
                              xRightTopCorner - 1.25 * radius, yTopCorner + radius);
        areaUnderCurve.lineTo(xRightBottomCorner + 1.25 * radius,
                              yBottomCorner - radius);
        areaUnderCurve.quadTo(xRightBottomCorner + 2 * radius, yBottomCorner,
                              xRightBottomCorner + 3 * radius, yBottomCorner);
        areaUnderCurve.closeSubpath();

        painter.setPen(Qt::NoPen);
        painter.setBrush(tabStripBackground);
        painter.drawPath(cornerMask(widgetRect, areaUnderCurve, devicePixelRatioF()));
    }
};
}

CustomTabBar::CustomTabBar(QWidget *parent) 
    : QTabBar(parent),
      insertingTabIndex(-1),                      
      insertAnimationProgressValue(1.0),
      tabInsertAnimation(nullptr),                
      hoveredCloseButtonIndex(-1),
      scrollStyle(new EdgeScrollButtonsStyle),
      leftScrollButton(findChild<QToolButton *>("ScrollLeftButton")),
      rightScrollButton(findChild<QToolButton *>("ScrollRightButton")),
      topLeftCurveWidget(new TopLeftTabCurveWidget(this)),
      topRightCurveWidget(new TopRightTabCurveWidget(this))
{
    scrollStyle->setParent(this);
    setStyle(scrollStyle);
    this->setContentsMargins(0, 0, 0, 0);
    this->setStyleSheet("QTabBar::tab { margin: 0px; padding: 0px; }"); // Base style

    QTimer::singleShot(0, this, SLOT(customizeScrollButtons()));

    // Load close icons
    closeIcon.load(":/icons/tab_close.png");         
    closeIconHover.load(":/icons/tab_hover.png");  

    tabScrollAnimation.setDuration(180);
    tabScrollAnimation.setEasingCurve(QEasingCurve::OutCubic);
    tabScrollAnimation.setEndValue(0);
    connect(&tabScrollAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        displayedScrollOffset = value.toInt();
        hoveredCloseButtonIndex = -1;
        update();
    });
    connect(this, &QTabBar::currentChanged, this, [this] {
        animateTabScroll(0);
        updateNavigationButtons();
    });

    for (auto *fade : {&leftFadeAnimation, &rightFadeAnimation}) {
        fade->setEasingCurve(QEasingCurve::InOutCubic);
        fade->setStartValue(0.0);
        fade->setEndValue(0.0);
        connect(fade, &QVariantAnimation::valueChanged, this, [this] { update(); });
    }
    
    setMouseTracking(true); // Enable mouse move events without button press

    positionEdgeWidgets();
    topLeftCurveWidget->show();
    topRightCurveWidget->show();
}

// Add destructor to manage tabInsertAnimation if necessary
CustomTabBar::~CustomTabBar() {
    if (tabInsertAnimation) {  
        tabInsertAnimation->stop();  
        // tabInsertAnimation will be deleted by QAbstractAnimation::DeleteWhenStopped policy
        // or QObject parenting if not using DeleteWhenStopped and it's parented.
        // Explicit deletion is not needed if DeleteWhenStopped is used.
    }
}

// Add setter for the Q_PROPERTY
void CustomTabBar::setInsertAnimationProgress(qreal progress) {
    if (insertAnimationProgressValue != progress) {
        insertAnimationProgressValue = progress;
        update(); // Trigger a repaint to show the animation frame
    }
}

// Add getter for the Q_PROPERTY
qreal CustomTabBar::insertAnimationProgress() const {
    return insertAnimationProgressValue;
}

bool CustomTabBar::isTabInsertionAnimating() const {
    return insertingTabIndex >= 0;
}

// Add public slot to start the animation
void CustomTabBar::animateTabInsertion(int index, int durationMs) {
    if (tabInsertAnimation) {
        tabInsertAnimation->stop();  
        tabInsertAnimation = nullptr;  
    }

    insertingTabIndex = index;  
    // insertAnimationProgressValue will be driven by the animation from 0.0 to 1.0

    // Corrected: The property name here MUST match the Q_PROPERTY name in customtabbar.h
    tabInsertAnimation = new QPropertyAnimation(this, "insertAnimationProgress");
    tabInsertAnimation->setDuration(durationMs);
    tabInsertAnimation->setStartValue(0.0);
    tabInsertAnimation->setEndValue(1.0);
    tabInsertAnimation->setEasingCurve(QEasingCurve::Linear);

    connect(tabInsertAnimation, &QPropertyAnimation::finished, this, &CustomTabBar::onAnimationFinished); // Corrected

    tabInsertAnimation->start(QAbstractAnimation::DeleteWhenStopped);
}

// Add slot to handle animation finished
void CustomTabBar::onAnimationFinished() {
    insertingTabIndex = -1;
    // insertAnimationProgressValue is now 1.0
    tabInsertAnimation = nullptr;
    update(); // Ensure a final repaint with the tab fully visible and no animation logic active
    emit animateTabInsertionFinished();
}

/*
Style the overflow controls without hiding them.
*/
void CustomTabBar::customizeScrollButtons() {
    const QString buttonStyle = QString("QToolButton { border: none; padding: 0px; "
                                        "background-color: %1; border-radius: 4px; }")
                                    .arg(selectedTabBackground.name());
    for (auto *button : {leftScrollButton, rightScrollButton}) {
        if (button) {
            button->setStyleSheet(buttonStyle);
            button->setIconSize(QSize(16, 16));
            auto *hiddenEffect = new QGraphicsOpacityEffect(button);
            hiddenEffect->setOpacity(0.0);
            button->setGraphicsEffect(hiddenEffect);
            button->installEventFilter(this);
            // Replace Qt's default action on these buttons while keeping its overflow layout.
            disconnect(button, &QToolButton::clicked, this, nullptr);
            const int step = button == leftScrollButton ? -1 : 1;
            button->setAccessibleName(step < 0 ? tr("Previous tab") : tr("Next tab"));
            connect(button, &QToolButton::clicked, this, [this, step] { activateAdjacentTab(step); });
        }
    }

    positionEdgeWidgets();
    updateEdgeFades();
    updateNavigationButtons();
}

int CustomTabBar::adjacentTabIndex(int step) const {
    for (int index = currentIndex() + step; index >= 0 && index < count(); index += step) {
        if (isTabVisible(index) && isTabEnabled(index)) {
            return index;
        }
    }
    return -1;
}

void CustomTabBar::updateNavigationButtons() {
    for (auto *button : {leftScrollButton, rightScrollButton}) {
        if (button) {
            const int step = button == leftScrollButton ? -1 : 1;
            button->setEnabled(!button->testAttribute(Qt::WA_TransparentForMouseEvents)
                               && adjacentTabIndex(step) >= 0);
        }
    }
}

void CustomTabBar::activateAdjacentTab(int step) {
    const int index = adjacentTabIndex(step);
    if (index < 0) {
        return;
    }

    selectAndRevealTab(index, tabRect(index).x() + displayedScrollOffset);
    // Use the same editor-selection path as clicking the tab itself.
    emit tabBarClicked(index);
}

QToolButton *CustomTabBar::leftEdgeButton() const {
    return isRightToLeft() ? rightScrollButton : leftScrollButton;
}

QToolButton *CustomTabBar::rightEdgeButton() const {
    return isRightToLeft() ? leftScrollButton : rightScrollButton;
}

QRect CustomTabBar::tabsViewportRect() const {
    QRect viewport = rect();
    const auto *left = leftEdgeButton();
    const auto *right = rightEdgeButton();
    // Use the original layout insets even when the right button sits over a tab.
    if (left && left->isVisible()) {
        viewport.adjust(left->width(), 0, 0, 0);
    }
    if (right && right->isVisible()) {
        viewport.adjust(0, 0, -right->width(), 0);
    }
    return viewport;
}

QRect CustomTabBar::visibleTabsRect() const {
    QRect viewport = tabsViewportRect();
    if (const auto *left = leftEdgeButton(); left && left->testAttribute(Qt::WA_TransparentForMouseEvents)) {
        viewport.setLeft(rect().left());
    }
    if (const auto *right = rightEdgeButton(); right && right->testAttribute(Qt::WA_TransparentForMouseEvents)) {
        viewport.setRight(rect().right());
    }
    return viewport;
}

QRect CustomTabBar::scrolledTabBounds() const {
    int first = 0;
    int last = count() - 1;
    while (first <= last && !isTabVisible(first)) {
        ++first;
    }
    while (last >= first && !isTabVisible(last)) {
        --last;
    }
    if (first > last) {
        return {};
    }
    return tabRect(first).united(tabRect(last)).translated(displayedScrollOffset, 0);
}

int CustomTabBar::tabPaintOffset() const {
    const QRect bounds = scrolledTabBounds();
    if (bounds.width() > width() && tabsViewportRect() != rect()) {
        // Reclaim the hidden arrow's gutter as the strip reaches the edge.
        if (bounds.left() >= rect().left()) {
            return displayedScrollOffset + rect().left() - bounds.left();
        }
        if (bounds.right() <= rect().right()) {
            return displayedScrollOffset + rect().right() - bounds.right();
        }
    }
    return displayedScrollOffset;
}

void CustomTabBar::positionEdgeWidgets() {
    topLeftCurveWidget->move(-leftCornerInset, 0);
    topRightCurveWidget->move(qMax(0, width() - topRightCurveWidget->width()), 0);
    topLeftCurveWidget->raise();
    topRightCurveWidget->raise();

    auto *right = rightEdgeButton();
    if (right && right->isVisible()) {
        const int x = qMax(0, width() - right->width() - rightScrollButtonInset);
        right->move(x, right->y());
    }
    for (auto *button : {leftScrollButton, rightScrollButton}) {
        if (button) {
            button->raise();
        }
    }
}

bool CustomTabBar::shouldPaintRightCorner() const {
    const QRect viewport = visibleTabsRect();
    const QRect selectedTab = displayedTabRect(draggedTabIndex >= 0 ? draggedTabIndex : currentIndex());
    return selectedTab.right() >= viewport.right() && selectedTab.intersects(viewport);
}

QRect CustomTabBar::displayedTabRect(int index) const {
    if (index >= 0 && index == draggedTabIndex) {
        QRect draggedTab = tabRect(index);
        draggedTab.moveLeft(draggedTabLeft);
        return draggedTab;
    }
    return tabRect(index).translated(tabPaintOffset(), 0);
}

void CustomTabBar::animateTabScroll(int offset) {
    if (offset == displayedScrollOffset && (offset == 0 || tabScrollAnimation.state() == QAbstractAnimation::Running)) {
        return;
    }

    tabScrollAnimation.stop();
    displayedScrollOffset = offset;
    if (offset != 0) {
        tabScrollAnimation.setStartValue(offset);
        tabScrollAnimation.start();
    }
    update();
}

QColor CustomTabBar::outerCornerColor(Qt::Edge edge) const {
    const auto &fade = edge == Qt::LeftEdge ? leftFadeAnimation : rightFadeAnimation;
    const qreal progress = fade.currentValue().toReal();
    const auto blend = [progress](int from, int to) {
        return qRound(from + (to - from) * progress);
    };
    return QColor(blend(selectedTabBackground.red(), tabStripBackground.red()),
                  blend(selectedTabBackground.green(), tabStripBackground.green()),
                  blend(selectedTabBackground.blue(), tabStripBackground.blue()));
}

void CustomTabBar::updateEdgeFades() {
    const QRect tabBounds = tabsViewportRect() != rect() ? scrolledTabBounds() : QRect();

    const auto updateEdge = [](QToolButton *button, QVariantAnimation &fade, bool clipped) {
        if (button && button->graphicsEffect()) {
            // Preserve Qt's overflow layout while hiding the button and its hit area.
            button->graphicsEffect()->setEnabled(!clipped);
            button->setAttribute(Qt::WA_TransparentForMouseEvents, !clipped);
        }
        const qreal target = clipped ? 1.0 : 0.0;
        if (fade.endValue().toReal() == target) {
            return;
        }
        const qreal start = fade.currentValue().toReal();
        fade.stop();
        fade.setStartValue(start);
        fade.setEndValue(target);
        fade.setDuration(qMax(1, qRound(edgeFadeDuration * qAbs(target - start))));
        fade.start();
    };
    updateEdge(leftEdgeButton(), leftFadeAnimation, !tabBounds.isEmpty() && tabBounds.left() < rect().left());
    updateEdge(rightEdgeButton(), rightFadeAnimation, !tabBounds.isEmpty() && tabBounds.right() > rect().right());
}

void CustomTabBar::paintEdgeFades(QPainter &painter) const {
    const qreal fadeLength = qMin(edgeFadeWidth, (width() - 2 * scrollButtonWidth) / 3.0);
    if (fadeLength <= 0.0) {
        return;
    }

    const auto paintEdge = [&](qreal progress, bool fromLeft) {
        if (progress <= 0.0) {
            return;
        }
        const qreal inset = scrollButtonWidth * progress;
        const qreal length = fadeLength * progress;
        const qreal start = fromLeft ? inset : width() - inset;
        const qreal end = fromLeft ? start + length : start - length;
        QColor edge = tabStripBackground;
        edge.setAlphaF(progress);
        QColor clear = tabStripBackground;
        clear.setAlpha(0);
        QLinearGradient fade(start, 0, end, 0);
        fade.setColorAt(0.0, edge);
        fade.setColorAt(1.0, clear);
        const QRectF area(fromLeft ? 0 : end, 0, inset + length, height());
        painter.fillRect(area, fade);
    };
    paintEdge(leftFadeAnimation.currentValue().toReal(), true);
    paintEdge(rightFadeAnimation.currentValue().toReal(), false);
}

QRect CustomTabBar::closeButtonRect(const QRect &tab, const QRect &viewport) {
    if (tab.isEmpty()) {
        return {};
    }

    const int closeTop = tab.top() + (tab.height() - CLOSE_ICON_SIZE) / 2 + 2;
    const int closeLeft = tab.right() - tabCloseRightMargin - CLOSE_ICON_SIZE;
    const QRect closeButton(closeLeft, closeTop, CLOSE_ICON_SIZE, CLOSE_ICON_SIZE);
    return viewport.contains(closeButton) ? closeButton : QRect();
}

// Override tabSizeHint to make enough space for text and the close icon
QSize CustomTabBar::tabSizeHint(int index) const {
    // Get the text for the tab
    QString currentTabText = tabText(index);
    QFontMetrics fm = fontMetrics();

    // Calculate the width needed for the text
    int textWidth = fm.horizontalAdvance(currentTabText);

    // Calculate total width required for the tab content
    int totalWidth = tabLabelLeftPadding +     // Padding on the left of the text
                     textWidth +                // Actual width of the text
                     CLOSE_ICON_TEXT_PADDING +  // Padding between text and close icon
                     CLOSE_ICON_SIZE +          // Width of the close icon
                     tabCloseRightMargin;       // Margin on the right of the close icon

    // Get the base size hint from QTabBar (primarily for height and any style-driven minimums)
    QSize hintedSize = QTabBar::tabSizeHint(index);
    
    hintedSize.setWidth(qBound(minimumTabWidth, totalWidth, 220));
    
    return hintedSize;
}

QSize CustomTabBar::minimumTabSizeHint(int index) const {
    QSize hintedSize = QTabBar::minimumTabSizeHint(index);
    hintedSize.setWidth(minimumTabWidth);
    if ((width() + 1) % minimumTabWidth == 0) {
        int last = count() - 1;
        while (last >= 0 && !isTabVisible(last)) {
            --last;
        }
        if (index == last) {
            int visibleCount = 0;
            for (int i = 0; i <= last; ++i) {
                visibleCount += isTabVisible(i);
            }
            if (width() + 1 == visibleCount * minimumTabWidth) {
                // Qt compares the last tab's inclusive right edge with the
                // bar width. Keep one pixel of overflow past that boundary.
                hintedSize.rwidth() += 1;
            }
        }
    }
    return hintedSize;
}

void CustomTabBar::paintEvent(QPaintEvent *event) {
    updateEdgeFades();
    updateNavigationButtons();
    QStylePainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);  // Smoother edges
    painter.setRenderHint(QPainter::SmoothPixmapTransform); // Higher quality pixmap scaling
    const QRect viewport = visibleTabsRect();
    const int selectedIndex = draggedTabIndex >= 0 ? draggedTabIndex : currentIndex();
    const QRect selectedTab = displayedTabRect(selectedIndex);
    const bool selectedAtLeftEdge = selectedTab.left() <= viewport.left()
        && selectedTab.intersects(viewport);
    if (selectedIndex == 0 && selectedAtLeftEdge) {
        emit firstTabFocus();
    } else {
        emit firstTabNoFocus();
    }
    const bool selectedAtRightEdge = shouldPaintRightCorner();
    if (selectedAtRightEdge) {
        emit lastTabFocus();
    } else {
        emit lastTabNoFocus();
    }
    if (viewport.isEmpty()) {
        if (!tabFootprint.isEmpty()) {
            tabFootprint = {};
            emit activeTabFootprintChanged();
        }
        return;
    }

    QRect footprint;
    const bool tabsOverflow = viewport != rect();
    // Join the outer curves by painting the selected tab under the arrows.
    const int selectedBackgroundLeft = tabsOverflow && selectedAtLeftEdge
        ? qMin(selectedTab.left(), rect().left()) : selectedTab.left();
    const int selectedBackgroundRight = tabsOverflow && selectedAtRightEdge
        ? qMax(selectedTab.right(), rect().right()) : selectedTab.right();
    const QColor textColor("#BDBDBD");

    const auto paintTab = [&](int i) {
        const QRect currentTabRect = displayedTabRect(i);
        
        painter.save(); // Save painter state

        // Animation clipping logic (if any)
        if (i == insertingTabIndex && insertingTabIndex != -1 && insertAnimationProgressValue < 1.0) {
            QRect animatedClipRect = currentTabRect;
            animatedClipRect.setWidth(qRound(currentTabRect.width() * insertAnimationProgressValue));
            if (animatedClipRect.width() < 1) animatedClipRect.setWidth(1);
            if (i == selectedIndex) {
                animatedClipRect.setLeft(selectedBackgroundLeft);
            }
            painter.setClipRect(animatedClipRect, Qt::IntersectClip);
        }

        // Draw tab background and border (your existing logic)
        if (i == selectedIndex) {

            int slant = 2;  // Adjust this to control the slant amount
            int radius = 4;  // Corner radius
            int moveLeft = 2;

            const int xLeftTopCorner = selectedBackgroundLeft;
            const int xLeftBottomCorner = xLeftTopCorner - leftCornerInset;
            int yLeftBottomCorner = currentTabRect.bottom() + 2;

            int yLeftTopCorner = currentTabRect.top() + selectedTabPathTop;

            const int xRightTopCorner = selectedBackgroundRight - slant - moveLeft;
            const int xRightBottomCorner = selectedBackgroundRight + slant - moveLeft;

            QPainterPath path; // Path for the selected tab
            path.moveTo(xLeftBottomCorner, yLeftBottomCorner);  // Start with rounded bottom-left corner
            path.quadTo(xLeftTopCorner, yLeftBottomCorner, xLeftTopCorner, yLeftBottomCorner - 2*radius);  // Rounded corner

            path.lineTo(xLeftTopCorner, yLeftTopCorner + radius);
            path.quadTo(xLeftTopCorner, yLeftTopCorner, xLeftTopCorner + radius, yLeftTopCorner);  // Rounded corner

            path.lineTo(xRightTopCorner - 2.5 * radius, yLeftTopCorner);
            path.quadTo(xRightTopCorner - 1.75 * radius, yLeftTopCorner, xRightTopCorner - 1.25 * radius, yLeftTopCorner + radius);  // Rounded top-right corner

            path.lineTo(xRightBottomCorner + 1.25 * radius, yLeftBottomCorner - radius);
            path.quadTo(xRightBottomCorner + 2 * radius, yLeftBottomCorner, xRightBottomCorner + 3 * radius, yLeftBottomCorner);  // Rounded bottom-right corner

            path.closeSubpath();

            footprint = path.boundingRect().toAlignedRect();
            if (painter.hasClipping())
                footprint = footprint.intersected(painter.clipBoundingRect().toAlignedRect());
            if (!footprint.intersects(rect()))
                footprint = {};

            painter.setPen(Qt::NoPen);
            painter.setBrush(selectedTabBackground);
            painter.drawPath(path);

            // Draw border by setting a pen
            QPen borderPen(selectedTabBackground, selectedTabBorderWidth);
            painter.setPen(borderPen);
            painter.setBrush(Qt::NoBrush);
            painter.drawPath(path);
        } else if (i != count() - 1 && i != selectedIndex - 1) {
            const QRect divider(currentTabRect.right() - 2, currentTabRect.top() + 16,
                                2, currentTabRect.height() - 27);
            // The corner overlay can clip a divider even when the whole divider fits in the viewport.
            if (viewport.contains(divider) && !divider.intersects(topRightCurveWidget->geometry())) {
                painter.fillRect(divider, QColor("#3A3B3B"));
            }
        }

        // The tab background can pass under the buttons while its contents stay clear of them.
        painter.setClipRect(viewport, Qt::IntersectClip);
        constexpr int labelRightPadding = tabCloseRightMargin + CLOSE_ICON_SIZE + CLOSE_ICON_TEXT_PADDING;
        // Position the label in the full tab and let the viewport clip any scrolled-off text.
        const QRect labelRect = currentTabRect.adjusted(tabLabelLeftPadding, 2, -labelRightPadding, 0);
        if (viewport.intersects(labelRect)) {
            painter.setPen(textColor);
            const QString label = fontMetrics().elidedText(tabText(i), Qt::ElideRight, labelRect.width());
            painter.drawText(labelRect, tabLabelAlignment, label);
        }

        const QRect closeRect = closeButtonRect(currentTabRect, viewport);
        if (!closeRect.isEmpty()) {
            const QPixmap& iconToDraw = (i == hoveredCloseButtonIndex && !closeIconHover.isNull())
                                        ? closeIconHover 
                                        : closeIcon;
            if (!iconToDraw.isNull()) {
                painter.drawPixmap(closeRect, iconToDraw);
            }
        }
        
        painter.restore();
    };
    for (int i = 0; i < count(); ++i) {
        if (i != draggedTabIndex) {
            paintTab(i);
        }
    }
    // Keep the dragged tab above its neighbors and below the shared edge fade.
    if (draggedTabIndex >= 0) {
        paintTab(draggedTabIndex);
    }

    paintEdgeFades(painter);
    if (footprint != tabFootprint) {
        tabFootprint = footprint;
        emit activeTabFootprintChanged();
    }
}

void CustomTabBar::mouseMoveEvent(QMouseEvent *event) {
    if (!(event->buttons() & Qt::LeftButton)) {
        clearTabGesture();
    } else if (isMovable() && (pressedTabIndex >= 0 || draggedTabIndex >= 0)) {
        if (draggedTabIndex >= 0) {
            dragTabTo(event->pos().x());
        } else if (isTabEnabled(pressedTabIndex) && count() > 1
                   && qAbs(event->pos().x() - tabPressPosition.x()) >= QApplication::startDragDistance()) {
            draggedTabIndex = pressedTabIndex;
            pressedTabIndex = -1;
            hoveredCloseButtonIndex = -1;
            draggedTabLeft = event->pos().x() - tabGrabOffset;
            animateTabScroll(0);
            setCurrentIndex(draggedTabIndex);
            dragTabTo(event->pos().x());
        }
        // The custom painter handles the moving tab. Qt still owns the tab order.
        event->accept();
        return;
    }

    int oldHoverIndex = hoveredCloseButtonIndex;
    hoveredCloseButtonIndex = -1; // Reset

    const QRect viewport = visibleTabsRect();
    for (int i = 0; i < count(); ++i) {
        if (closeButtonRect(displayedTabRect(i), viewport).contains(event->pos())) {
            hoveredCloseButtonIndex = i;
            break;
        }
    }

    if (oldHoverIndex != hoveredCloseButtonIndex) {
        update(); // Trigger repaint if hover state changed
    }
    QTabBar::mouseMoveEvent(event); // Call base implementation
}

void CustomTabBar::dragTabTo(int pointerX) {
    const QRect viewport = visibleTabsRect();
    if (viewport.isEmpty() || draggedTabIndex < 0) {
        return;
    }

    draggedTabLeft = qBound(viewport.left(), pointerX, viewport.right()) - tabGrabOffset;
    const QRect draggedTab = displayedTabRect(draggedTabIndex);
    const bool movingLeft = draggedTab.left() < tabRect(draggedTabIndex).left() + tabPaintOffset();
    const int direction = movingLeft ? -1 : 1;
    const int step = isRightToLeft() ? -direction : direction;
    while (draggedTabIndex >= 0) {
        const int neighbor = draggedTabIndex + step;
        if (neighbor < 0 || neighbor >= count()) {
            break;
        }
        const QRect neighborTab = displayedTabRect(neighbor);
        if (!viewport.intersects(neighborTab)
            || (movingLeft ? draggedTab.left() >= neighborTab.center().x()
                           : draggedTab.right() <= neighborTab.center().x())) {
            break;
        }

        // Move each neighbor across the dragged tab as its midpoint is crossed.
        const int previousIndex = draggedTabIndex;
        draggedTabIndex = neighbor;
        moveTab(neighbor, previousIndex);
    }
    update();
}

void CustomTabBar::clearTabGesture() {
    pressedTabIndex = -1;
    if (draggedTabIndex >= 0) {
        draggedTabIndex = -1;
        update();
    }
}

void CustomTabBar::mousePressEvent(QMouseEvent *event) {
    const bool leftClick = event->button() == Qt::LeftButton;
    if (leftClick) {
        clearTabGesture();
        forwardedTabPress = false;
    }
    const QRect viewport = visibleTabsRect();
    const auto *right = rightEdgeButton();
    const bool overRightButton = right && right->isVisible()
        && !right->testAttribute(Qt::WA_TransparentForMouseEvents) && right->geometry().contains(event->pos());
    if (!viewport.contains(event->pos()) || overRightButton) {
        event->accept();
        return;
    }
    if (leftClick) {
        for (int i = 0; i < count(); ++i) {
            if (closeButtonRect(displayedTabRect(i), viewport).contains(event->pos())) {
                emit tabCloseRequested(i); // Emit standard QTabBar signal
                event->accept();
                return; // Event handled
            }
        }
        pressedTabIndex = tabAt(event->pos() - QPoint(tabPaintOffset(), 0));
        tabPressPosition = event->pos();

        const int clickedIndex = pressedTabIndex;
        const int previousX = tabRect(clickedIndex).x() + displayedScrollOffset;
        tabGrabOffset = event->pos().x() - displayedTabRect(clickedIndex).x();
        const auto overHiddenButton = [event](const QToolButton *button) {
            return button && button->isVisible() && button->testAttribute(Qt::WA_TransparentForMouseEvents)
                && button->geometry().contains(event->pos());
        };
        if (clickedIndex != tabAt(event->pos()) || overHiddenButton(leftEdgeButton()) || overHiddenButton(right)) {
            // Use the visible tab position, including where an arrow used to sit.
            emit tabBarClicked(clickedIndex);
            if (clickedIndex >= 0 && isTabEnabled(clickedIndex)) {
                setCurrentIndex(clickedIndex);
            }
            event->accept();
        } else {
            forwardedTabPress = true;
            QTabBar::mousePressEvent(event);
        }
        if (clickedIndex >= 0 && clickedIndex == currentIndex() && tabsViewportRect() != rect()) {
            animateTabScroll(previousX - tabRect(clickedIndex).x());
        }
        return;
    }
    QTabBar::mousePressEvent(event); // Call base implementation for other tab interactions
}

void CustomTabBar::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton) {
        QTabBar::mouseReleaseEvent(event);
        return;
    }

    const int clickedIndex = pressedTabIndex;
    const int previousX = tabRect(clickedIndex).x() + displayedScrollOffset;
    if (draggedTabIndex >= 0) {
        dragTabTo(event->pos().x());
    }
    clearTabGesture();
    const bool isClick = clickedIndex >= 0 && (event->pos() - tabPressPosition).manhattanLength()
        < QApplication::startDragDistance();
    if (forwardedTabPress) {
        forwardedTabPress = false;
        QTabBar::mouseReleaseEvent(event);
    } else {
        event->accept();
    }
    if (isClick && currentIndex() == clickedIndex && isTabEnabled(clickedIndex)) {
        selectAndRevealTab(clickedIndex, previousX);
    }
}

void CustomTabBar::selectAndRevealTab(int index, int previousX) {
    const QRect viewport = tabsViewportRect();
    {
        // Use the full space occupied by the arrows when Qt reveals the tab.
        QScopedValueRollback<bool> fullWidth(scrollStyle->reserveFullButtonWidth, viewport != rect());
        if (index != currentIndex()) {
            setCurrentIndex(index);
        } else {
            const QRect tab = tabRect(index);
            if (viewport != rect() && !viewport.contains(tab) && viewport.intersects(tab)
                && tab.width() <= viewport.width()) {
                // Qt only reveals a tab on selection changes or layout. Refresh
                // its reveal position when the clipped tab is already selected.
                QResizeEvent layoutPass(size(), size());
                QTabBar::resizeEvent(&layoutPass);
            }
        }
    }

    if (viewport != rect()) {
        animateTabScroll(previousX - tabRect(index).x());
    }
}

void CustomTabBar::leaveEvent(QEvent *event) {
    if (hoveredCloseButtonIndex != -1) {
        hoveredCloseButtonIndex = -1;
        update(); // Trigger repaint to remove hover state
    }
    QTabBar::leaveEvent(event); // Call base implementation
}

void CustomTabBar::resizeEvent(QResizeEvent *event) {
    QTabBar::resizeEvent(event);
    positionEdgeWidgets();
}

void CustomTabBar::tabInserted(int index) {
    clearTabGesture();
    QTabBar::tabInserted(index);
}

void CustomTabBar::tabRemoved(int index) {
    clearTabGesture();
    QTabBar::tabRemoved(index);
}

void CustomTabBar::tabLayoutChange() {
    animateTabScroll(0);
    QTabBar::tabLayoutChange();
    updateNavigationButtons();

    // Qt can restore its default arrows whenever the tabs are laid out.
    static const QIcon leftIcon(":/icons/angle_left.png");
    static const QIcon rightIcon(":/icons/angle_right.png");
    for (auto *button : {leftScrollButton, rightScrollButton}) {
        if (button) {
            const bool pointsLeft = (button == leftScrollButton) != isRightToLeft();
            const QIcon &icon = pointsLeft ? leftIcon : rightIcon;
            button->setArrowType(Qt::NoArrow);
            if (button->icon().cacheKey() != icon.cacheKey()) {
                button->setIcon(icon);
            }
        }
    }
    positionEdgeWidgets();
}

bool CustomTabBar::event(QEvent *event) {
    if (event->type() == QEvent::UngrabMouse || event->type() == QEvent::Hide) {
        clearTabGesture();
    }
    return QTabBar::event(event);
}

bool CustomTabBar::eventFilter(QObject *obj, QEvent *event) {
    if (obj == leftScrollButton || obj == rightScrollButton) {
        const auto type = event->type();
        if (type == QEvent::Show) {
            emit scrollbuttonActivate();
        } else if (type == QEvent::Hide) {
            emit scrollbuttonInactivate();
        } else if (type == QEvent::EnabledChange) {
            // Qt also sets these states when recalculating the scroll offset.
            QTimer::singleShot(0, this, &CustomTabBar::updateNavigationButtons);
        }
        if (type == QEvent::Show || type == QEvent::Hide || type == QEvent::Move || type == QEvent::Resize) {
            QTimer::singleShot(0, this, [this]() {
                positionEdgeWidgets();
                updateEdgeFades();
                updateNavigationButtons();
                update();
            });
        }
    }
    // Ensure the base class processes the event too
    return QTabBar::eventFilter(obj, event);
}
