#include "customtreestyle.h"
#include <QPainter>
#include <QStyleOption>

CustomTreeStyle::CustomTreeStyle(const QString &closedIconPath, const QString &openIconPath, int disclosureHitPadding)
    : QProxyStyle(), closedIconPath(closedIconPath), openIconPath(openIconPath), disclosureHitPadding(disclosureHitPadding) {}

int CustomTreeStyle::pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const
{
    if (metric == PM_FocusFrameHMargin && qstyleoption_cast<const QStyleOptionViewItem *>(option)) {
        // Qt adds this margin on both sides of the gap between the icon and the text.
        return 0;
    }
    return QProxyStyle::pixelMetric(metric, option, widget);
}

QRect CustomTreeStyle::subElementRect(SubElement element, const QStyleOption *option, const QWidget *widget) const
{
    const QRect rect = QProxyStyle::subElementRect(element, option, widget);
    if (element == SE_TreeViewDisclosureItem && rect.isValid()) {
        return rect.adjusted(-disclosureHitPadding, 0, disclosureHitPadding, 0);
    }
    return rect;
}

// Overriding the drawPrimitive function to replace the branch indicator
void CustomTreeStyle::drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter, const QWidget *widget) const
{
    if (element != PE_IndicatorBranch || !qstyleoption_cast<const QStyleOptionViewItem *>(option)) {
        QProxyStyle::drawPrimitive(element, option, painter, widget);
        return;
    }
    if (!(option->state & State_Children)) {
        return;
    }

    const QPixmap pixmap(option->state & State_Open ? openIconPath : closedIconPath);
    const QSize iconSize = pixmap.size().scaled(option->rect.size().boundedTo(QSize(10, 10)), Qt::KeepAspectRatio);
    const QRect iconRect = alignedRect(option->direction, Qt::AlignCenter, iconSize, option->rect);
    painter->drawPixmap(iconRect, pixmap);
}
