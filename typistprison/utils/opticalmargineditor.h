#pragma once

#include <QEvent>
#include <QFontMetricsF>
#include <QTextDocument>

// Only the plain text and Markdown tabs use optical alignment. Keep the
// document margin intact so zooming never creates an undoable format change.
template <typename Editor>
class OpticalMarginEditor final : public Editor
{
public:
    explicit OpticalMarginEditor(QWidget *parent) : Editor(parent) {}

protected:
    void changeEvent(QEvent *event) override
    {
        Editor::changeEvent(event);
        if (event->type() == QEvent::FontChange)
            updateTopMargin();
    }

    void showEvent(QShowEvent *event) override
    {
        updateTopMargin();
        Editor::showEvent(event);
    }

private:
    void updateTopMargin()
    {
        const QFontMetricsF metrics(this->font(), this);
        const qreal hanHeight = -metrics.tightBoundingRect(QStringLiteral("中")).top();
        const qreal referenceHeight = (metrics.capHeight() + hanHeight) / 2;
        const int offset = qBound(0, qRound(metrics.ascent() - referenceHeight),
                                  qFloor(this->document()->documentMargin()));
        if (this->viewportMargins().top() != -offset)
            this->setViewportMargins(0, -offset, 0, 0);
    }
};
