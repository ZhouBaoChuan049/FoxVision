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

// ---------------------------------------------------------------------------
// 巨大海报墙（giant wall）布局，几何参数与块模板照搬参考项目
// folia-major/src/components/wall/{layout.ts,blockTemplates.ts}：
//   CELL_SIZE=128, GAP=8, pitch=136, BLOCK_COLS=12, BLOCK_ROWS=8,
//   SLOTS_PER_BLOCK=12, 4 个模板 x 4 种镜像，块坐标哈希选模板。
//
// 一个「巨大海报墙」= 一个 12x8 块，内部 12 张卡片；画布由无数面这样的墙
// 平铺组成，墙与墙之间留固定间隙。卡片用 slot 的 cols/rows 决定宽高，
// 因此不必是正方形：最小 2x2、常见 3x2/4x3/6x4，长宽比温和（横幅块仅少数），
// 不会出现又细又长或过小的卡片。
// ---------------------------------------------------------------------------
constexpr qreal kCellSize = 128.0;
constexpr qreal kGap      = 8.0;
constexpr qreal kPitch    = kCellSize + kGap;   // 136

constexpr int kBlockCols      = 12;
constexpr int kBlockRows      = 8;
constexpr int kSlotsPerBlock  = 12;
constexpr int kFieldColumns   = 8;   // 一个周期内的墙列数
constexpr int kFieldRows      = 8;   // 一个周期内的墙行数

// 巨大海报墙固定尺寸：不随窗口变大而变大，也不随窗口变小而变小。
constexpr qreal kWallWidth  = kBlockCols * kPitch;   // 1632
constexpr qreal kWallHeight = kBlockRows * kPitch;   // 1088
constexpr qreal kWallGap    = 58.0;                  // 墙间隙（设计图标注）

// 工具栏是画布里的一列：每 2 面墙之后那条间隙扩成通道，通道比工具栏宽，
// 工具栏居中，左右各留一段空隙（参考标注「工具栏左右到卡片有一定的空隙」）。
constexpr qreal kToolbarSpan  = 160.0;
constexpr qreal kChannelSpan  = 240.0;
constexpr qreal kChannelInset = (kChannelSpan - kToolbarSpan) / 2.0;   // 40

// 大单元 = 2 面墙 + 1 条普通间隙 + 1 条工具栏通道 = 3562；4 个单元 = 周期宽。
// 通道间距恰为周期宽的 1/4，因此相机回卷前后工具栏落在同一条通道上。
constexpr qreal kUnitSpan       = 2 * kWallWidth + kWallGap + kChannelSpan;
constexpr int   kUnitsPerPeriod = 4;
constexpr qreal kRowStride      = kWallHeight + kWallGap;   // 1146

struct BlockSlot
{
    int x = 0;
    int y = 0;
    int cols = 2;
    int rows = 2;
};

using BlockTemplate = std::array<BlockSlot, kSlotsPerBlock>;

// folia-major blockTemplates.ts 的 4 个模板，每个恰好铺满 12x8 块、无空洞无重叠。
const BlockTemplate kTemplates[4] = {
    // 变体 0
    BlockTemplate{{
        { 0, 0, 3, 2 }, { 3, 0, 6, 4 }, { 9, 0, 3, 2 },
        { 0, 2, 3, 2 }, { 9, 2, 3, 4 }, { 0, 4, 4, 4 },
        { 4, 4, 2, 2 }, { 6, 4, 3, 2 }, { 4, 6, 2, 2 },
        { 6, 6, 2, 2 }, { 8, 6, 2, 2 }, { 10, 6, 2, 2 },
    }},
    // 变体 1（按「长宽比不能太大」把 6x2 横幅拆成 4x2 + 2x2，
    //        并合并右下两颗 2x2 为 2x4，仍恰好 12 张且铺满 12x8）
    BlockTemplate{{
        { 0, 0, 2, 3 }, { 2, 0, 2, 3 }, { 4, 0, 2, 3 },
        { 6, 0, 6, 4 }, { 0, 3, 4, 2 }, { 4, 3, 2, 2 },
        { 6, 4, 2, 4 }, { 8, 4, 2, 4 }, { 10, 4, 2, 4 },
        { 0, 5, 2, 3 }, { 2, 5, 2, 3 }, { 4, 5, 2, 3 },
    }},
    // 变体 2
    BlockTemplate{{
        { 0, 0, 6, 4 }, { 6, 0, 6, 3 }, { 6, 3, 4, 3 },
        { 10, 3, 2, 2 }, { 0, 4, 4, 2 }, { 4, 4, 2, 2 },
        { 10, 5, 2, 3 }, { 0, 6, 2, 2 }, { 2, 6, 2, 2 },
        { 4, 6, 2, 2 }, { 6, 6, 2, 2 }, { 8, 6, 2, 2 },
    }},
    // 变体 3（同样把 6x2 横幅拆开，并合并左上两颗 2x2 为 4x2）
    BlockTemplate{{
        { 0, 0, 4, 2 }, { 4, 0, 4, 3 }, { 8, 0, 2, 4 },
        { 10, 0, 2, 4 }, { 0, 2, 2, 3 }, { 2, 2, 2, 2 },
        { 4, 3, 4, 3 }, { 2, 4, 2, 2 }, { 8, 4, 4, 4 },
        { 0, 5, 2, 3 }, { 2, 6, 4, 2 }, { 6, 6, 2, 2 },
    }},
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

// 模板按 (column + row*2) 线性轮换保证相邻块不重样，镜像由哈希决定打散周期感。
BlockTemplate orientedTemplate(int column, int row)
{
    BlockTemplate out = kTemplates[((column + row * 2) % 4 + 4) % 4];
    const int reflection = int(mixBlockCoords(column, row) % 4);
    if (reflection & 1)
        for (BlockSlot &s : out)
            s = flipX(s);
    if (reflection & 2)
        for (BlockSlot &s : out)
            s = flipY(s);
    return out;
}

CardShape shapeForSlot(const BlockSlot &s)
{
    const qreal aspect = qreal(s.cols) / qMax(1, s.rows);
    if (aspect > 1.15)
        return CardShape::Wide;
    if (aspect < 0.72)
        return CardShape::Tall;
    if (qAbs(aspect - 1.0) < 0.18)
        return CardShape::Square;
    return CardShape::Portrait;
}

} // namespace

QSizeF WallLayoutEngine::bravaisFieldSize()
{
    return QSizeF(kUnitsPerPeriod * kUnitSpan,
                  kFieldRows * kRowStride);
}

QSizeF WallLayoutEngine::wallSize()
{
    return QSizeF(kWallWidth, kWallHeight);
}

qreal WallLayoutEngine::wallGap()
{
    return kWallGap;
}

qreal WallLayoutEngine::channelSpacing()
{
    return kUnitSpan;
}

qreal WallLayoutEngine::channelWidth()
{
    return kChannelSpan;
}

qreal WallLayoutEngine::toolbarWidth()
{
    return kToolbarSpan;
}

qreal WallLayoutEngine::channelInset()
{
    return kChannelInset;
}

qreal WallLayoutEngine::firstChannelX()
{
    return 2 * kWallWidth + kWallGap;
}

qreal WallLayoutEngine::channelNear(qreal worldX)
{
    const qreal spacing = channelSpacing();
    return firstChannelX() + qRound((worldX - firstChannelX()) / spacing) * spacing;
}

QVector<WallLayoutEngine::Tile> WallLayoutEngine::buildBravais(int count)
{
    QVector<Tile> tiles;
    if (count <= 0)
        return tiles;

    // 一面巨大海报墙 = 12 张卡片；8x8 面墙 = 64*12 = 768，正好铺满一个周期，
    // 包围盒是完整矩形，平铺副本不会出现周期性空白带。
    const int wallCount = (count + kSlotsPerBlock - 1) / kSlotsPerBlock;
    tiles.reserve(count);

    for (int wall = 0; wall < wallCount; ++wall) {
        const int column = wall % kFieldColumns;
        const int row    = wall / kFieldColumns;

        const int unit   = column / 2;
        const int inUnit = column % 2;
        const qreal ox = unit * kUnitSpan + inUnit * (kWallWidth + kWallGap);
        const qreal oy = row * kRowStride;

        const BlockTemplate shape = orientedTemplate(column, row);
        for (int slot = 0; slot < kSlotsPerBlock && tiles.size() < count; ++slot) {
            const BlockSlot &cell = shape.at(slot);
            Tile tile;
            tile.topLeft = QPointF(ox + cell.x * kPitch, oy + cell.y * kPitch);
            // cols/rows 决定宽高：矩形而非强制正方形，长宽比温和、尺寸适中。
            tile.size  = QSizeF(cell.cols * kPitch - kGap,
                                cell.rows * kPitch - kGap);
            tile.shape = shapeForSlot(cell);
            tiles.push_back(tile);
        }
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
