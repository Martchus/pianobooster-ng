#include "pianoboosterpaintview.h"

#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

#include "conductor.h"
#include "notationscene/qml/MuseScore/NotationScene/notationviewinputcontroller.h"

namespace PianoBooster {

PianoBoosterPaintView::PianoBoosterPaintView(QQuickItem *parent)
    : mu::notation::NotationPaintView(parent)
{
    setReadonly(true);
    installEventFilter(this);
}

Conductor *PianoBoosterPaintView::practiceConductor() const
{
    return m_conductor;
}

void PianoBoosterPaintView::setPracticeConductor(Conductor *conductor)
{
    if (m_conductor == conductor) {
        return;
    }
    if (m_conductor) {
        disconnect(m_conductor, nullptr, this, nullptr);
    }
    m_conductor = conductor;
    if (m_conductor) {
        connect(m_conductor, &Conductor::wrongNotesChanged, this, [this]() { update(); });
    }
    Q_EMIT practiceConductorChanged();
    update();
}

/*!
 * \brief Zooms the view to page width.
 * \details In single line mode, preserves the current score position instead of shifting to the origin.
 */
void PianoBoosterPaintView::zoomToPageWidth()
{
    if (!inputController()) {
        return;
    }

    if (m_conductor && m_conductor->viewMode() == Conductor::LineMode && width() > 0.0 && height() > 0.0) {
        // preserve the current position when fitting width in single line mode
        auto savedCenter = toLogical(muse::PointF(width() / 2.0, height() / 2.0));
        inputController()->zoomToPageWidth();
        if (m_conductor->hasScore() && m_conductor->currentChordLogicalRect().isValid()) {
            centerOnLogicalPoint(m_conductor->currentChordLogicalRect().center());
        } else {
            centerOnLogicalPoint(savedCenter.toQPointF());
        }
    } else {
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
    // QPainter works in logical coordinates here; Qt Quick has already applied the
    // device pixel ratio to the painter when rendering into the item's texture.
    // The clip must therefore use the item size in logical pixels, not physical pixels.
    qp->setClipRect(QRectF(0.0, 0.0, width(), height()));

    mu::notation::NotationPaintView::paint(qp);

    paintWrongNoteIndicators(qp);
}

void PianoBoosterPaintView::paintWrongNoteIndicators(QPainter *qp)
{
    if (!m_conductor || !m_conductor->hasScore()) {
        return;
    }

    const auto &indicators = m_conductor->wrongNoteIndicators();
    if (indicators.empty()) {
        return;
    }

    qp->save();
    qp->setClipping(false);
    qp->setRenderHint(QPainter::Antialiasing, true);

    for (const auto &ind : indicators) {
        auto pen = QPen(QColor(230, 35, 35));
        const auto spatiumApprox = (ind.canvasX2 - ind.canvasX1) / 4.0;
        pen.setWidthF(std::max(2.5, spatiumApprox * 0.25));
        pen.setStyle(ind.isSemitoneAway ? Qt::DotLine : Qt::SolidLine);
        pen.setCapStyle(Qt::RoundCap);
        qp->setPen(pen);

        qp->drawLine(QPointF(ind.canvasX1, ind.canvasY), QPointF(ind.canvasX2, ind.canvasY));
    }

    qp->restore();
}

QSGNode *PianoBoosterPaintView::updatePaintNode(QSGNode *old, UpdatePaintNodeData *data)
{
    // Bypass QuickPaintedView's forced 1x texture size.
    // By delegating directly to QQuickPaintedItem without calling setTextureSize(),
    // Qt 6 automatically allocates a full-resolution texture (itemSize * devicePixelRatio).
    return QQuickPaintedItem::updatePaintNode(old, data);
}

} // namespace PianoBooster
