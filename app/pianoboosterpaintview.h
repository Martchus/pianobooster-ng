#ifndef PIANOBOOSTER_PAINTVIEW_H
#define PIANOBOOSTER_PAINTVIEW_H

#include "notationscene/qml/MuseScore/NotationScene/notationpaintview.h"

#include <qqmlintegration.h>

namespace PianoBooster {

/*!
 * \brief The PianoBoosterPaintView class provides full-resolution HiDPI texture sizing for score notation.
 */
class PianoBoosterPaintView : public mu::notation::NotationPaintView {
    Q_OBJECT
    QML_ELEMENT

public:
    explicit PianoBoosterPaintView(QQuickItem *parent = nullptr);

    Q_INVOKABLE void zoomToPageWidth();
    Q_INVOKABLE void zoomToWholePage();
    Q_INVOKABLE void setZoom(int percent);
    Q_INVOKABLE void centerOnLogicalPoint(const QPointF &logicPoint);
    Q_INVOKABLE void centerOnLogicalRect(const QRectF &logicRect);
    Q_INVOKABLE void centerOnLogicalX(qreal logicX);
    Q_INVOKABLE void ensureLogicalRectVisible(const QRectF &logicRect);
    Q_INVOKABLE QRectF mapFromLogical(const QRectF &logicRect) const;
    Q_INVOKABLE QPointF mapToLogical(const QPointF &viewPoint) const;
    Q_INVOKABLE qreal centerLogicalX() const;

    void paint(QPainter *qp) override;

Q_SIGNALS:
    void userScrolled();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *data) override;
};

} // namespace PianoBooster

#endif // PIANOBOOSTER_PAINTVIEW_H
