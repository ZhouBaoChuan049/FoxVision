#pragma once

#include "core/PosterRecord.h"

#include <QHash>
#include <QObject>
#include <QVector>

namespace wall {

// ============================================================================
// PosterDataModel —— 海报墙的数据总仓（唯一持有全部卡片记录）
//
// 设计要点：
//   - 卡片图形项（PosterCardItem）不拥有自己的数据，一律按 id 从本模型读取，
//     这样"选中/播放/编辑"等状态集中在模型里，不会出现多份副本状态不一致；
//   - 世界坐标由 WallLayoutEngine::buildBravais() 一次性生成，生成后冻结，
//     相机平移不会重算任何坐标；
//   - 作为 QObject 发出 libraryReset / geometryChanged / playingChanged /
//     selectionChanged 四个信号，供 PosterWallScene 同步图形项。
// ============================================================================
class PosterDataModel : public QObject
{
    Q_OBJECT

public:
    // 构造空模型（不自动生成数据，需显式调用 generateDemoLibrary）。
    explicit PosterDataModel(QObject *parent = nullptr);

    // 生成演示卡片库：先用 WallLayoutEngine::buildBravais() 算出全部世界坐标，
    // 再为每张卡填标题/作者/类型标签/封面索引等稳定元信息；完成后发 libraryReset。
    // targetCount 至少提到 12（保证铺满一面墙的最小块数）。
    void generateDemoLibrary(int targetCount);
    // 清空全部记录、索引、原始矩形与世界包围盒，并把播放/选中 id 复位为 -1。
    void clear();

    // 返回卡片总数。
    int  count() const { return m_records.size(); }
    // 按数组下标取记录（调用方需保证 index 合法）。
    const PosterRecord &at(int index) const { return m_records.at(index); }
    // 返回全部记录的只读引用（供批量遍历，如计算包围盒）。
    const QVector<PosterRecord> &records() const { return m_records; }

    // 按逻辑 id 查找记录；找不到返回 nullptr。
    const PosterRecord *find(int id) const;
    // 按逻辑 id 返回其在 m_records 中的下标；找不到返回 -1。
    int  indexOf(int id) const;

    // --- 视口裁剪查询 ---------------------------------------------------
    // 返回世界矩形 worldRect 与自身 rect 相交的所有卡片 id。
    // 供 PosterWallScene 决定当前该实例化哪些可见卡片；线性扫描约 800 条足够快，
    // 且避免维护额外空间索引带来的编辑期失效问题。
    QVector<int> idsIntersecting(const QRectF &worldRect) const;

    // 返回所有卡片 rect 的并集（世界包围盒）。
    QRectF worldBounds() const { return m_worldBounds; }

    // --- 几何编辑 -------------------------------------------------------
    // 把 id 对应卡片的左上角移到 topLeft（尺寸不变），更新包围盒并发 geometryChanged。
    // 位置未变时直接返回，避免无谓信号。
    void setWorldPosition(int id, const QPointF &topLeft);
    // 导出全部卡片的 {id -> 左上角} 映射，供 WallEditStore 保存。
    QHash<int, QPointF> worldPositions() const;
    // 用 positions 批量覆盖各卡片左上角（只覆盖表中存在的 id），重算包围盒并发 libraryReset。
    void applyWorldPositions(const QHash<int, QPointF> &positions);
    // 把所有卡片恢复到 generateDemoLibrary 时的原始 rect，并发 libraryReset。
    void resetLayout();

    // --- 播放状态 -------------------------------------------------------
    // 读取当前正在播放的卡片 id（-1 表示无）。
    int  playingId() const { return m_playingId; }
    // 切换播放：若 id 已是当前播放项则置 -1（取消），否则设为 id。
    void togglePlaying(int id);
    // 直接设置播放卡片 id；id 非法（>=0 但不存在）时忽略；变化时发 playingChanged。
    void setPlayingId(int id);

    // --- 选中状态 -------------------------------------------------------
    // 读取当前选中的卡片 id（-1 表示无）。
    int  selectedId() const { return m_selectedId; }
    // 设置选中卡片 id；id 非法时忽略；变化时发 selectionChanged。
    void setSelectedId(int id);

signals:
    void libraryReset();                          // 卡片库整体重建或坐标批量覆盖
    void geometryChanged(int id);                 // 单张卡片几何变化
    void playingChanged(int previousId, int currentId);   // 播放卡片切换
    void selectionChanged(int previousId, int currentId); // 选中卡片切换

private:
    // 由 index / 世界 rect / 形状构造一张记录，所有元信息由 seed 稳定派生，
    // 保证同一个 id 每次生成的标题、作者、封面索引完全一致。
    PosterRecord buildRecord(int index, const QRectF &rect, CardShape shape) const;

    QVector<PosterRecord> m_records;        // 全部卡片记录（按 id 顺序存放）
    QHash<int, int>       m_idToIndex;      // 逻辑 id -> 数组下标，O(1) 查找
    QVector<QRectF>       m_originalRects;  // 生成时的原始 rect，供 resetLayout 还原
    QRectF                m_worldBounds;    // 所有 rect 的并集
    int                   m_playingId  = -1;
    int                   m_selectedId = -1;
};

} // namespace wall
