#include "pianoboosterpaintview.h"

#include <QMouseEvent>
#include <QPainter>
#include <QQuickWindow>
#include <QWheelEvent>

#include "notationscene/qml/MuseScore/NotationScene/notationviewinputcontroller.h"

namespace PianoBooster {

PianoBoosterPaintView::PianoBoosterPaintView(QQuickItem *parent)
    : mu::notation::NotationPaintView(parent)
{
    installEventFilter(this);
}

void PianoBoosterPaintView::zoomToPageWidth()
{
    if (inputController()) {
        inputController()->zoomToPageWidth();
    }
}

void PianoBoosterPaintView::zoomToWholePage()
{
    if (inputController()) {
        inputController()->zoomToWholePage();
    }
}

void PianoBoosterPaintView::setZoom(int percent)
{
    if (inputController()) {
        inputController()->setZoom(percent);
    }
}

void PianoBoosterPaintView::centerOnLogicalPoint(const QPointF &logicPoint)
{
    auto viewRect = viewport();
    auto targetPos = muse::PointF(logicPoint.x() - (viewRect.width() / 2.0), logicPoint.y() - (viewRect.height() / 2.0));
    moveCanvasToPosition(targetPos);
}

void PianoBoosterPaintView::centerOnLogicalRect(const QRectF &logicRect)
{
    if (logicRect.isNull() || !logicRect.isValid()) {
        return;
    }
    auto viewRect = viewport();
    // Center horizontally on the note
    auto targetPos = muse::PointF(logicRect.center().x() - (viewRect.width() / 2.0), viewRect.y());
    if (!viewRect.intersects(muse::RectF::fromQRectF(logicRect))) {
        targetPos.setY(logicRect.center().y() - (viewRect.height() / 2.0));
    }
    moveCanvasToPosition(targetPos);
}

void PianoBoosterPaintView::centerOnLogicalX(qreal logicX)
{
    auto viewRect = viewport();
    auto targetPos = muse::PointF(logicX - (viewRect.width() / 2.0), viewRect.y());
    moveCanvasToPosition(targetPos);
}

void PianoBoosterPaintView::ensureLogicalRectVisible(const QRectF &logicRect)
{
    if (logicRect.isNull() || !logicRect.isValid()) {
        return;
    }
    auto viewRect = viewport();
    auto targetPos = muse::PointF(viewRect.x(), viewRect.y());
    if (logicRect.top() < viewRect.y() || logicRect.bottom() > (viewRect.y() + viewRect.height())) {
        targetPos.setY(logicRect.center().y() - (viewRect.height() / 2.0));
        moveCanvasToPosition(targetPos);
    }
}

QRectF PianoBoosterPaintView::mapFromLogical(const QRectF &logicRect) const
{
    if (logicRect.isNull() || !logicRect.isValid()) {
        return QRectF();
    }
    return fromLogical(muse::RectF::fromQRectF(logicRect)).toQRectF();
}

QPointF PianoBoosterPaintView::mapToLogical(const QPointF &viewPoint) const
{
    return toLogical(muse::PointF::fromQPointF(viewPoint)).toQPointF();
}

qreal PianoBoosterPaintView::centerLogicalX() const
{
    return toLogical(muse::PointF(width() / 2.0, height() / 2.0)).x();
}

bool PianoBoosterPaintView::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == this) {
        if (event->type() == QEvent::Wheel) {
            Q_EMIT userScrolled();
        } else if (event->type() == QEvent::MouseMove) {
            auto *me = static_cast<QMouseEvent *>(event);
            if (me->buttons() != Qt::NoButton) {
                Q_EMIT userScrolled();
            }
        }
    }
    return mu::notation::NotationPaintView::eventFilter(watched, event);
}

void PianoBoosterPaintView::paint(QPainter *qp)
{
    auto dpr = window() ? window()->devicePixelRatio() : 1.0;
    if (dpr > 1.0) {
        // In Qt 6 QQuickPaintedItem with high-DPI scaling, QPainter starts with an uncompensated
        // logical clip rect [0, width(), 0, height()]. When AbstractNotationPaintView scales the
        // world transform by guiScaling (which equals DPR), items drawn beyond logical width/height
        // are clipped unless the clip rectangle is adjusted to cover the full backing texture size.
        qp->setClipRect(QRectF(0.0, 0.0, width() * dpr, height() * dpr));
    }

    mu::notation::NotationPaintView::paint(qp);
}

QSGNode *PianoBoosterPaintView::updatePaintNode(QSGNode *old, UpdatePaintNodeData *data)
{
    // Bypass QuickPaintedView's forced 1x texture size.
    // By delegating directly to QQuickPaintedItem without calling setTextureSize(),
    // Qt 6 automatically allocates a full-resolution texture (itemSize * devicePixelRatio).
    return QQuickPaintedItem::updatePaintNode(old, data);
}

} // namespace PianoBooster
