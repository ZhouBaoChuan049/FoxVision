#pragma once

#include "core/PosterRecord.h"

#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QVector>

namespace wall {

// ---------------------------------------------------------------------------
// WallLayoutEngine
// Pure geometry module: no QWidget, no painting, no scene knowledge. Given a
// card count and a configuration it produces world-space rectangles laid out
// as a staggered masonry field with occasional panoramic cards.
//
// The field is generated once and then frozen: panning the camera never
// recomputes it, which keeps card coordinates stable while the user browses.
// ---------------------------------------------------------------------------
class WallLayoutEngine
{
public:
    struct LayoutConfig
    {
        qreal   columnWidth = 226.0;
        qreal   gutter      = 20.0;
        int     columns     = 30;
        qreal   stagger     = 16.0;   // random vertical offset of each column top
        quint32 seed        = 20261130u;
    };

    struct Tile
    {
        QPointF   topLeft;
        QSizeF    size;
        CardShape shape = CardShape::Square;
    };

    // Deterministic: identical config => identical layout.
    static QVector<Tile> buildMasonry(int count, const LayoutConfig &config);

    // Folia Bravais 块布局：12x8 格、128 格宽、8 缝隙、每块 12 个模板 slot。
    static QVector<Tile> buildBravais(int count);

    // Size of a card of the given shape that lives in one masonry column.
    static QSizeF sizeForShape(CardShape shape, qreal columnWidth, qreal gutter);

    // Grid helpers used by the edit mode snapping.
    static qreal  snapValue(qreal value, qreal grid);
    static QPointF snapPoint(const QPointF &point, qreal grid);
    static QRectF  snapRect(const QRectF &rect, qreal grid);
};

} // namespace wall
