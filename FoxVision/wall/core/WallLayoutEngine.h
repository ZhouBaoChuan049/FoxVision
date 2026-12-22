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

    // 巨大海报墙布局：画布由无数面固定尺寸的「巨大海报墙」平铺组成，
    // 每面墙是一个 12x8 块、内含 12 张卡片；卡片用 folia-major 的
    // 4 个 blockTemplates × 4 种镜像（块坐标哈希选模板）决定 cols/rows，
    // 因此是尺寸与长宽比都适中的矩形，不必是正方形。
    // 墙与墙之间留固定间隙，每 2 面墙后的间隙扩成工具栏通道。
    static QVector<Tile> buildBravais(int count);

    // 布局元信息：周期尺寸、巨大海报墙尺寸/间隙、工具栏通道间距/宽度/相位。
    // 通道间距是周期宽的整数分之一，保证相机回卷前后工具栏落在同一条通道上。
    static QSizeF bravaisFieldSize();
    static QSizeF wallSize();         // 单面巨大海报墙的世界尺寸
    static qreal wallGap();           // 墙与墙之间的固定间隙
    static qreal channelSpacing();
    static qreal channelWidth();   // 布局预留的整条竖直通道宽
    static qreal toolbarWidth();   // 工具栏实际宽度（< channelWidth()）
    static qreal channelInset();   // 工具栏左边缘相对通道起点的内缩量
    static qreal firstChannelX();
    static qreal channelNear(qreal worldX);

    // Size of a card of the given shape that lives in one masonry column.
    static QSizeF sizeForShape(CardShape shape, qreal columnWidth, qreal gutter);

    // Grid helpers used by the edit mode snapping.
    static qreal  snapValue(qreal value, qreal grid);
    static QPointF snapPoint(const QPointF &point, qreal grid);
    static QRectF  snapRect(const QRectF &rect, qreal grid);
};

} // namespace wall
