#include "pianoboosterpaintview.h"

#include <QQuickWindow>
#include <cmath>

namespace PianoBooster {

PianoBoosterPaintView::PianoBoosterPaintView(QQuickItem *parent)
    : mu::notation::NotationPaintView(parent)
{
}

QSGNode *PianoBoosterPaintView::updatePaintNode(QSGNode *old, UpdatePaintNodeData *data)
{
    auto dpr = window() ? window()->devicePixelRatio() : 1.0;
    auto texW = static_cast<int>(std::round(width() * dpr));
    auto texH = static_cast<int>(std::round(height() * dpr));

    if (texW > 0 && texH > 0) {
        setTextureSize(QSize(texW, texH));
    }

    return QQuickPaintedItem::updatePaintNode(old, data);
}

} // namespace PianoBooster
