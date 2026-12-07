#include "core/WallLayoutEngine.h"

#include <QtMath>

#include <array>
#include <limits>
#include <random>

namespace wall {

QSizeF WallLayoutEngine::sizeForShape(CardShape shape, qreal columnWidth, qreal gutter)
{
    switch (shape) {
    case CardShape::Square:   return QSizeF(columnWidth, columnWidth);
    case CardShape::Portrait: return QSizeF(columnWidth, columnWidth * 1.42);
    case CardShape::Tall:     return QSizeF(columnWidth, columnWidth * 1.85);
    case CardShape::Wide:     return QSizeF(columnWidth * 2.0 + gutter, columnWidth * 0.72);
    }
    return QSizeF(columnWidth, columnWidth);
}

QVector<WallLayoutEngine::Tile> WallLayoutEngine::buildMasonry(int count, const LayoutConfig &config)
{
    QVector<Tile> tiles;
    if (count <= 0)
        return tiles;

    const int       columns = qMax(2, config.columns);
    const qreal     colW    = qMax(60.0, config.columnWidth);
    const qreal     gap     = qMax(0.0, config.gutter);
    const qreal     stride  = colW + gap;

    std::mt19937 rng(config.seed);
    std::uniform_real_distribution<double> uni(0.0, 1.0);

    // Each column keeps its own vertical cursor -> staggered, masonry-like edge.
    QVector<qreal> heights(columns, 0.0);
    for (int c = 0; c < columns; ++c)
        heights[c] = uni(rng) * config.stagger;

    tiles.reserve(count);

    int guard = 0;
    const int maxGuard = count * 40 + 64;

    while (tiles.size() < count && guard++ < maxGuard) {
        const double roll = uni(rng);

        CardShape shape;
        if (roll < 0.10)
            shape = CardShape::Wide;
        else if (roll < 0.24)
            shape = CardShape::Tall;
        else if (roll < 0.52)
            shape = CardShape::Portrait;
        else
            shape = CardShape::Square;

        int   column = 0;
        qreal baseline = 0.0;

        if (shape == CardShape::Wide) {
            qreal best = std::numeric_limits<qreal>::max();
            for (int c = 0; c + 1 < columns; ++c) {
                const qreal h = qMax(heights.at(c), heights.at(c + 1));
                if (h < best) {
                    best   = h;
                    column = c;
                }
            }
            baseline = best;
        } else {
            qreal best = std::numeric_limits<qreal>::max();
            for (int c = 0; c < columns; ++c) {
                if (heights.at(c) < best) {
                    best   = heights.at(c);
                    column = c;
                }
            }
            baseline = best;
        }

        const QSizeF size = sizeForShape(shape, colW, gap);
        Tile tile;
        tile.shape   = shape;
        tile.size    = size;
        tile.topLeft = QPointF(column * stride, baseline);
        tiles.push_back(tile);

        const qreal nextY = baseline + size.height() + gap;
        heights[column] = nextY;
        if (shape == CardShape::Wide)
            heights[column + 1] = nextY;
    }

    // Centre the generated field on the origin so that the initial camera
    // position (0, 0) shows the middle of the library.
    if (!tiles.isEmpty()) {
        QRectF bounds;
        for (const Tile &t : std::as_const(tiles))
            bounds = bounds.isNull() ? QRectF(t.topLeft, t.size)
                                     : bounds.united(QRectF(t.topLeft, t.size));

        const QPointF shift = -bounds.center();
        for (Tile &t : tiles)
            t.topLeft += shift;
    }

    return tiles;
}

namespace {

// src/components/wall/blockTemplates.ts + bravaisConstants.ts：
// 12x8 块、128 格、8 缝隙、每块 12 个模板 slot。
constexpr qreal kCellSize = 128.0;
constexpr qreal kGap = 8.0;
constexpr qreal kPitch = kCellSize + kGap;
constexpr int kBlockCols = 12;
constexpr int kBlockRows = 8;
constexpr int kSlotsPerBlock = 12;
constexpr int kFieldColumns = 10;

struct BlockSlot
{
    int x = 0;
    int y = 0;
    int cols = 1;
    int rows = 1;
};

using BlockTemplate = std::array<BlockSlot, kSlotsPerBlock>;

const BlockTemplate kTemplates[4] = {
    BlockTemplate{{ {0,0,3,2}, {3,0,6,4}, {9,0,3,2}, {0,2,3,2},
                    {9,2,3,4}, {0,4,4,4}, {4,4,2,2}, {6,4,3,2},
                    {4,6,2,2}, {6,6,2,2}, {8,6,2,2}, {10,6,2,2} }},
    BlockTemplate{{ {0,0,2,3}, {2,0,2,3}, {4,0,2,3}, {6,0,6,4},
                    {0,3,6,2}, {6,4,2,4}, {8,4,2,4}, {10,4,2,2},
                    {0,5,2,3}, {2,5,2,3}, {4,5,2,3}, {10,6,2,2} }},
    BlockTemplate{{ {0,0,6,4}, {6,0,6,3}, {6,3,4,3}, {10,3,2,2},
                    {0,4,4,2}, {4,4,2,2}, {10,5,2,3}, {0,6,2,2},
                    {2,6,2,2}, {4,6,2,2}, {6,6,2,2}, {8,6,2,2} }},
    BlockTemplate{{ {0,0,2,2}, {2,0,2,2}, {4,0,4,3}, {8,0,2,4},
                    {10,0,2,4}, {0,2,2,3}, {2,2,2,2}, {4,3,4,3},
                    {2,4,2,2}, {8,4,4,4}, {0,5,2,3}, {2,6,6,2} }}
};

BlockSlot flipX(BlockSlot slot)
{
    slot.x = kBlockCols - slot.x - slot.cols;
    return slot;
}

BlockSlot flipY(BlockSlot slot)
{
    slot.y = kBlockRows - slot.y - slot.rows;
    return slot;
}

quint32 mixBlockCoords(int column, int row)
{
    quint32 value = quint32(column) * 0x9e3779b1u ^ quint32(row) * 0x85ebca6bu;
    value ^= value >> 15;
    value *= 0x2c1b3c6du;
    value ^= value >> 12;
    return value;
}

} // namespace

QVector<WallLayoutEngine::Tile> WallLayoutEngine::buildBravais(int count)
{
    QVector<Tile> tiles;
    if (count <= 0)
        return tiles;

    const int blockCount = (count + kSlotsPerBlock - 1) / kSlotsPerBlock;
    const int rowCount = qMax(1, (blockCount + kFieldColumns - 1) / kFieldColumns);
    Q_UNUSED(rowCount)

    tiles.reserve(count);
    for (int block = 0; block < blockCount; ++block) {
        const int column = block % kFieldColumns;
        const int row = block / kFieldColumns;
        const int templateIndex = ((column + row * 2) % 4 + 4) % 4;
        const int reflection = int(mixBlockCoords(column, row) % 4);
        const BlockTemplate &shape = kTemplates[templateIndex];

        for (int slot = 0; slot < kSlotsPerBlock && tiles.size() < count; ++slot) {
            BlockSlot cell = shape.at(slot);
            if (reflection & 1)
                cell = flipX(cell);
            if (reflection & 2)
                cell = flipY(cell);

            Tile tile;
            tile.topLeft = QPointF(column * kBlockCols * kPitch + cell.x * kPitch,
                                   row * kBlockRows * kPitch + cell.y * kPitch);
            tile.size = QSizeF(cell.cols * kPitch - kGap,
                               cell.rows * kPitch - kGap);
            if (cell.cols > cell.rows)
                tile.shape = CardShape::Wide;
            else if (cell.rows > cell.cols)
                tile.shape = CardShape::Portrait;
            else
                tile.shape = CardShape::Square;
            tiles.push_back(tile);
        }
    }

    // 把整面墙居中到世界原点，初始相机 (0,0) 就能看到中间块。
    QRectF bounds;
    for (const Tile &tile : std::as_const(tiles))
        bounds = bounds.isNull() ? QRectF(tile.topLeft, tile.size)
                                 : bounds.united(QRectF(tile.topLeft, tile.size));
    if (!bounds.isNull()) {
        const QPointF shift = -bounds.center();
        for (Tile &tile : tiles)
            tile.topLeft += shift;
    }

    return tiles;
}

qreal WallLayoutEngine::snapValue(qreal value, qreal grid)
{
    if (grid <= 0.0)
        return value;
    return qRound(value / grid) * grid;
}

QPointF WallLayoutEngine::snapPoint(const QPointF &point, qreal grid)
{
    if (grid <= 0.0)
        return point;
    return QPointF(snapValue(point.x(), grid), snapValue(point.y(), grid));
}

QRectF WallLayoutEngine::snapRect(const QRectF &rect, qreal grid)
{
    if (grid <= 0.0)
        return rect;
    return QRectF(snapPoint(rect.topLeft(), grid), rect.size());
}

} // namespace wall
