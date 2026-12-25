#include "core/WallLayoutEngine.h"

#include <QtMath>

#include <array>
#include <cmath>
#include <limits>
#include <random>

namespace wall {

// 按形状返回卡片尺寸（瀑布流用）：正方形/竖版/长竖版占一列宽，横幅占两列宽加一个 gutter。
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

// 早期瀑布流布局（主链路已改用 buildBravais，此函数保留供参考/单测）：
// 每列维护各自的垂直游标，按概率抽形状并挑当前最矮的列放置，形成错落边缘；
// 横幅卡会同时占据相邻两列。最后整体平移使包围盒中心对齐原点 (0,0)。
// maxGuard 防止极端配置下死循环。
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

// 大单元 = 2 面墙 + 1 条普通间隙 + 1 条工具栏通道 = 3562；4 个单元 = 周期宽。
// 通道间距恰为周期宽的 1/4，因此相机回卷前后工具栏落在同一条通道上。
constexpr qreal kUnitSpan       = 2 * kWallWidth + kWallGap + kChannelSpan;
constexpr int   kUnitsPerPeriod = 4;
constexpr qreal kRowStride      = kWallHeight + kWallGap;   // 1146

// 通道完全闭合时收缩成普通墙间隙：240 -> 58，差值 182 即每个单元要收回的宽度。
constexpr qreal kChannelDelta   = kChannelSpan - kWallGap;   // 182

// 唯一真源：0=展开（240 通道 + 两侧 40 空隙），1=完全闭合（58 普通墙间隙）。
// 由 PosterWallPage 的合拢动画逐帧写入；相机 / 场景 / 工具栏 / 元信息同帧读取。
qreal s_channelClosure = 0.0;

// 当前闭合进度下的大单元宽：展开时 3562，完全闭合时减去 182 变 3380。
qreal unitSpan()
{
    return kUnitSpan - kChannelDelta * s_channelClosure;
}

// 块内一个槽位：在 12x8 块坐标系中的左上角 (x,y) 与所占格数 (cols,rows)。
struct BlockSlot
{
    int x = 0;
    int y = 0;
    int cols = 2;
    int rows = 2;
};

// 一个块模板 = 恰好 12 个槽位，铺满 12x8 块且无空洞无重叠。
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

// 水平镜像：把槽位的 x 翻到块的另一侧（保持宽度不变）。
BlockSlot flipX(BlockSlot slot)
{
    slot.x = kBlockCols - slot.x - slot.cols;
    return slot;
}

// 垂直镜像：把槽位的 y 翻到块的另一侧（保持高度不变）。
BlockSlot flipY(BlockSlot slot)
{
    slot.y = kBlockRows - slot.y - slot.rows;
    return slot;
}

// 块坐标哈希：把 (column,row) 混合成伪随机 32 位数，用于决定镜像组合，
// 使相邻/跨周期的块模板不呈现机械重复。
quint32 mixBlockCoords(int column, int row)
{
    quint32 value = quint32(column) * 0x9e3779b1u ^ quint32(row) * 0x85ebca6bu;
    value ^= value >> 15;
    value *= 0x2c1b3c6du;
    value ^= value >> 12;
    return value;
}

// 按 (column + row*2) 线性轮换选 4 个模板之一（保证相邻块不重样），
// 再按块坐标哈希取低 2 位决定是否水平/垂直镜像，打散整体周期感。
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

// 按槽位长宽比 cols/rows 归类为 CardShape 枚举（供卡片记录与详情界面读取）。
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

// 返回一个平铺周期的总尺寸：宽 = 4 个大单元宽，高 = 8 行行距。
// 相机 setPeriod 与场景 setTiling 共用此值；通道间距恰为周期宽 1/4。
QSizeF WallLayoutEngine::bravaisFieldSize()
{
    return QSizeF(kUnitsPerPeriod * unitSpan(),
                  kFieldRows * kRowStride);
}

// 单面巨大海报墙的世界尺寸（1632 x 1088）。
QSizeF WallLayoutEngine::wallSize()
{
    return QSizeF(kWallWidth, kWallHeight);
}

// 墙与墙之间的固定间隙（58）。
qreal WallLayoutEngine::wallGap()
{
    return kWallGap;
}

// 相邻两条工具栏通道的间距 = 当前大单元宽。
qreal WallLayoutEngine::channelSpacing()
{
    return unitSpan();
}

// 通道总宽：展开 240，完全闭合收缩为普通墙间隙 58。
qreal WallLayoutEngine::channelWidth()
{
    return kChannelSpan - kChannelDelta * s_channelClosure;
}

// 工具栏实际宽度：展开 160，随闭合进度线性缩到 0。
qreal WallLayoutEngine::toolbarWidth()
{
    return kToolbarSpan * (1.0 - s_channelClosure);
}

// 工具栏左边缘相对通道起点的内缩量，使工具栏在通道中居中、两侧留相等空隙。
qreal WallLayoutEngine::channelInset()
{
    return (channelWidth() - toolbarWidth()) / 2.0;
}

// 第一条通道的基准 x（closure=0 基准）：前两面墙 + 一条墙间隙之后。
qreal WallLayoutEngine::firstChannelX()
{
    return 2 * kWallWidth + kWallGap;
}

// 返回离 worldX 最近的一条通道的 x 坐标（按通道间距取整）。
// 工具栏定位与初始相机中心都用它对齐到真实预留通道。
qreal WallLayoutEngine::channelNear(qreal worldX)
{
    const qreal spacing = channelSpacing();
    return firstChannelX() + qRound((worldX - firstChannelX()) / spacing) * spacing;
}

// ---------------------------------------------------------------------------
// 通道闭合：只改变渲染期的横向偏移与周期宽度，绝不重建模型坐标。
// ---------------------------------------------------------------------------

// 设置通道闭合进度（0=展开 / 1=完全闭合），钳制到 [0,1]。
// 由 PosterWallPage::applyClosure() 每帧写入，是全布局的唯一真源。
void WallLayoutEngine::setChannelClosure(qreal closure)
{
    s_channelClosure = qBound(0.0, closure, 1.0);
}

// 返回当前通道闭合进度。
qreal WallLayoutEngine::channelClosure()
{
    return s_channelClosure;
}

// 返回通道收窄量 Δ = 240 - 58 = 182（每闭合一个通道要收回的世界宽度）。
qreal WallLayoutEngine::channelDelta()
{
    return kChannelDelta;
}

// 返回展开状态（closure=0）下的大单元宽 3562，用于按基准 x 定位单元序号。
qreal WallLayoutEngine::baseUnitSpan()
{
    return kUnitSpan;
}

// 返回基准坐标 baseX 在渲染期的横向偏移：一条通道收缩只影响它右侧的所有单元，
// 第 u 个单元整体左移 u*Δ*c。通道位于单元末尾，故单元内部卡片相对位置不变。
// 这是对 buildBravais() 生成的 closure=0 基准坐标施加的纯渲染期修正。
qreal WallLayoutEngine::closureShift(qreal baseX)
{
    if (s_channelClosure <= 0.0)
        return 0.0;
    // 一条通道的收缩只影响它右侧的所有单元：第 u 个单元整体左移 u*Δ*c。
    // 通道位于每个单元末尾，因此单元内部卡片的相对位置完全不变。
    const qreal u = std::floor(baseX / kUnitSpan);
    return -u * kChannelDelta * s_channelClosure;
}

// 返回当前闭合量下单元可能产生的最大左移量，供场景放宽可见查询矩形，
// 避免闭合动画中右边缘卡片被提前裁剪掉。
qreal WallLayoutEngine::closureMaxShift()
{
    return kUnitsPerPeriod * kChannelDelta * s_channelClosure;
}

// 生成「巨大海报墙」布局（主链路）：
//   - 一面墙 = 12 张卡片（一个 12x8 块模板），8x8 面墙 = 768 张恰好铺满一个周期；
//   - 每面墙按 (column,row) 取 orientedTemplate 决定 12 个槽位的 cols/rows；
//   - 卡片尺寸 = cols*pitch-gap × rows*pitch-gap（矩形、长宽比温和）；
//   - 墙与墙之间留 kWallGap，每 2 面墙后多留一条 kChannelSpan 工具栏通道；
//   - 始终按 closure=0 基准生成，闭合偏移由渲染期 closureShift() 施加。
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

// 编辑模式网格吸附：把标量 value 吸附到 grid 的最近整数倍（grid<=0 原样返回）。
qreal WallLayoutEngine::snapValue(qreal value, qreal grid)
{
    if (grid <= 0.0)
        return value;
    return qRound(value / grid) * grid;
}

// 把点吸附到网格，只吸附左上角坐标（尺寸不变）。
QPointF WallLayoutEngine::snapPoint(const QPointF &point, qreal grid)
{
    if (grid <= 0.0)
        return point;
    return QPointF(snapValue(point.x(), grid), snapValue(point.y(), grid));
}

// 把矩形的左上角吸附到网格，保持 size 不变。
QRectF WallLayoutEngine::snapRect(const QRectF &rect, qreal grid)
{
    if (grid <= 0.0)
        return rect;
    return QRectF(snapPoint(rect.topLeft(), grid), rect.size());
}

} // namespace wall
