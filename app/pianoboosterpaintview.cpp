#include "pianoboosterpaintview.h"

#include <QPainter>
#include <QQuickWindow>

#include "notationscene/qml/MuseScore/NotationScene/notationviewinputcontroller.h"

namespace PianoBooster {

PianoBoosterPaintView::PianoBoosterPaintView(QQuickItem *parent)
    : mu::notation::NotationPaintView(parent)
{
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
