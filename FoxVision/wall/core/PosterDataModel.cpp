#include "core/PosterDataModel.h"

#include "core/VideoCatalog.h"
#include "core/WallLayoutEngine.h"
#include "media/WallCoverLibrary.h"

#include <QRandomGenerator>
#include <QtMath>

namespace wall {

namespace {

// 与封面文件名「曲名.曲师.png」及介绍信息样本.txt 一一对应的 9 套资源，
// 全部来自 VideoCatalog；768 张卡片按稳定索引复用它们，不再有任何自编标题/作者/介绍。

} // namespace

// 构造空模型；所有数据在 generateDemoLibrary() 中填充。
PosterDataModel::PosterDataModel(QObject *parent)
    : QObject(parent)
{
}

// 清空模型：清理记录、id 索引、原始矩形、包围盒，并复位播放/选中状态。
void PosterDataModel::clear()
{
    m_records.clear();
    m_idToIndex.clear();
    m_originalRects.clear();
    m_worldBounds = QRectF();
    m_playingId   = -1;
    m_selectedId  = -1;
}

// 生成卡片库：
//   1. clear() 先清空旧数据；
//   2. 调用 WallLayoutEngine::buildBravais() 生成至少 12 张卡的世界坐标与形状；
//   3. 逐张用 buildRecord() 填真实资源元信息，建立 id->下标索引；
//   4. 记录原始矩形并求世界包围盒；
//   5. 发 libraryReset() 通知场景重建卡片图形项。
void PosterDataModel::generateDemoLibrary(int targetCount)
{
    clear();

    // Folia Bravais：12x8 块模板，128 格 + 8 缝隙，不再使用随机瀑布流。
    const QVector<WallLayoutEngine::Tile> tiles =
        WallLayoutEngine::buildBravais(qMax(12, targetCount));

    m_records.reserve(tiles.size());
    for (int i = 0; i < tiles.size(); ++i) {
        const WallLayoutEngine::Tile &t = tiles.at(i);
        m_records.push_back(buildRecord(i, QRectF(t.topLeft, t.size), t.shape));
        m_idToIndex.insert(i, i);
    }

    m_originalRects.reserve(m_records.size());
    m_worldBounds = QRectF();
    for (const PosterRecord &r : std::as_const(m_records)) {
        m_originalRects.push_back(r.rect);
        m_worldBounds = m_worldBounds.isNull() ? r.rect : m_worldBounds.united(r.rect);
    }

    emit libraryReset();
}

// 由 index 稳定派生一张完整的 PosterRecord：
// 用 VideoCatalog::indexForCard() 把卡片映射到 0..8 的某一套 Phigros 资源，
// 标题/作者/章节/编号/时长/封面全部取自该套资源，允许多个卡片复用同一套。
// 因为完全由 index 决定而无随机数，所以任意次重建、以及周期回卷产生的同一
// 逻辑 id 副本都得到完全一致的内容，不会跳变。
PosterRecord PosterDataModel::buildRecord(int index, const QRectF &rect, CardShape shape) const
{
    const quint32 seed = static_cast<quint32>(index) * 2654435761u + 0x9E3779B9u;

    PosterRecord r;
    r.id     = index;
    r.shape  = shape;
    r.rect   = rect;
    r.seed   = seed;
    // 不再给卡片分配强调色：Folia 空画框只有中性发丝线。

    const int catalogIndex = VideoCatalog::indexForCard(index);
    const VideoEntry &entry = VideoCatalog::at(catalogIndex);
    r.catalogIndex = catalogIndex;
    r.coverIndex   = catalogIndex;   // 9 张封面与 9 套资源一一对应
    r.title        = entry.title;
    r.artist       = entry.artist;
    r.album        = entry.chapter;  // 章节放在 album 字段供详情读取
    r.category     = QStringLiteral("MAIN STORY");
    r.kind         = QStringLiteral("视频");
    r.durationSec  = entry.durationSec;
    r.year         = 2026;
    r.trackCount   = 1;
    r.favourite    = (seed % 9) == 0;

    const QChar letter = QChar(QLatin1Char('A').unicode() + static_cast<ushort>(catalogIndex));
    r.code = QStringLiteral("%1-%2").arg(letter).arg(index + 1, 3, 10, QLatin1Char('0'));

    return r;
}

// 按逻辑 id 查找记录指针；id 不存在或下标越界时返回 nullptr。
const PosterRecord *PosterDataModel::find(int id) const
{
    const int index = m_idToIndex.value(id, -1);
    if (index < 0 || index >= m_records.size())
        return nullptr;
    return &m_records.at(index);
}

// 按逻辑 id 返回数组下标；不存在返回 -1。
int PosterDataModel::indexOf(int id) const
{
    return m_idToIndex.value(id, -1);
}

// 视口裁剪核心：线性扫描全部记录，返回世界矩形 worldRect 与卡片 rect 相交的 id 列表。
// ~800 条记录的扫描只需几十微秒，且无需额外空间索引，编辑坐标时不会出现索引失效。
QVector<int> PosterDataModel::idsIntersecting(const QRectF &worldRect) const
{
    QVector<int> out;
    out.reserve(48);
    // A linear scan is plenty for ~800 records (tens of microseconds) and keeps
    // the model free of index-invalidation bugs while editing.
    for (const PosterRecord &r : m_records) {
        if (r.rect.intersects(worldRect))
            out.push_back(r.id);
    }
    return out;
}

// 编辑单张卡片位置：把左上角移到 topLeft（尺寸不变），更新世界包围盒并发 geometryChanged。
// id 不存在或位置没变时直接返回，避免无谓的信号与场景刷新。
void PosterDataModel::setWorldPosition(int id, const QPointF &topLeft)
{
    const int index = indexOf(id);
    if (index < 0)
        return;

    PosterRecord &r = m_records[index];
    if (r.rect.topLeft() == topLeft)
        return;

    r.rect.moveTopLeft(topLeft);
    m_worldBounds = m_worldBounds.isNull() ? r.rect : m_worldBounds.united(r.rect);
    emit geometryChanged(id);
}

// 导出全部卡片当前左上角坐标 {id -> topLeft}，供 WallEditStore 序列化保存。
QHash<int, QPointF> PosterDataModel::worldPositions() const
{
    QHash<int, QPointF> out;
    out.reserve(m_records.size());
    for (const PosterRecord &r : m_records)
        out.insert(r.id, r.rect.topLeft());
    return out;
}

// 批量套用已保存的编辑坐标：只覆盖 positions 中出现的 id，重算包围盒后发 libraryReset。
// 启动时由 PosterWallPage 从 WallEditStore::load() 读到后调用。
void PosterDataModel::applyWorldPositions(const QHash<int, QPointF> &positions)
{
    if (positions.isEmpty())
        return;

    m_worldBounds = QRectF();
    for (PosterRecord &r : m_records) {
        const auto it = positions.constFind(r.id);
        if (it != positions.constEnd())
            r.rect.moveTopLeft(it.value());
        m_worldBounds = m_worldBounds.isNull() ? r.rect : m_worldBounds.united(r.rect);
    }
    emit libraryReset();
}

// 布局复位：把所有卡片 rect 还原为 generateDemoLibrary 时的原始矩形，
// 重算包围盒并发 libraryReset()（不自动清 WallEditStore，需外部一并处理）。
void PosterDataModel::resetLayout()
{
    for (int i = 0; i < m_records.size() && i < m_originalRects.size(); ++i) {
        m_records[i].rect = m_originalRects.at(i);
        m_worldBounds = m_worldBounds.isNull() ? m_records[i].rect
                                               : m_worldBounds.united(m_records[i].rect);
    }
    emit libraryReset();
}

// 切换播放态：再次点击当前播放卡片则置 -1 取消，否则切换到该 id。
void PosterDataModel::togglePlaying(int id)
{
    setPlayingId(m_playingId == id ? -1 : id);
}

// 设置播放卡片 id：值未变或 id 非法（>=0 但不存在）时忽略；否则记录旧值、
// 更新 m_playingId 并发 playingChanged(previous, current)。
void PosterDataModel::setPlayingId(int id)
{
    if (id == m_playingId)
        return;
    if (id >= 0 && !find(id))
        return;

    const int previous = m_playingId;
    m_playingId = id;
    emit playingChanged(previous, m_playingId);
}

// 设置选中卡片 id：值未变或 id 非法时忽略；否则记录旧值、
// 更新 m_selectedId 并发 selectionChanged(previous, current)。
void PosterDataModel::setSelectedId(int id)
{
    if (id == m_selectedId)
        return;
    if (id >= 0 && !find(id))
        return;

    const int previous = m_selectedId;
    m_selectedId = id;
    emit selectionChanged(previous, m_selectedId);
}

} // namespace wall
