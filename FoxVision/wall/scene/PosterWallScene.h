#pragma once

#include <QGraphicsScene>
#include <QHash>
#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QSizeF>

class QTimer;

namespace wall {

class PosterCardItem;
class PosterDataModel;
class PosterRecord;
class WallCameraController;

// 世界层：持有模型、视口裁剪产生的磁贴实例，以及编辑模式的参考网格。
// 背景是屏幕固定的柔焦底图，不画渐变、光斑或装饰点阵。
//
// 在 wall 分层中的位置：PosterDataModel（数据）→ WallLayoutEngine（几何）
// → WallCameraController（相机）→ 本类（把「当前该看见什么」变成真实图元）
// → PosterWallView（视口/输入）。本类只依据相机给出的可见场景矩形做裁剪，
// 从不修改相机变换，也不修改模型坐标。
class PosterWallScene : public QGraphicsScene
{
    Q_OBJECT

public:
    // 视图筛选镜头：All 全部显示；Favourites 只高亮收藏；Playing 只高亮正在播放。
    // 注意镜头不删除卡片，只是把不匹配的卡片调暗（setDimmed）。
    enum class Lens { All = 0, Favourites = 1, Playing = 2 };

    // 构造：model 是唯一数据源（允许为空，此时场景为空）。
    // 内部关闭 BSP 索引、载入毛玻璃底图、建立 0ms 单次同步定时器，
    // 并把模型的 libraryReset / geometryChanged / selectionChanged /
    // playingChanged 四个信号接到对应槽上。
    explicit PosterWallScene(PosterDataModel *model, QObject *parent = nullptr);

    // 绑定相机（组合根在 buildUi() 中调用一次）。先断开旧相机的全部连接，
    // 再接 viewChanged 与 wrapped；最后按 worldBounds() 设初始 sceneRect
    // 并立即全量同步一次可见项。
    void setCamera(WallCameraController *camera);

    // 与相机共用同一个平铺周期：按 (id, kx, ky) 无限复制卡片，
    // 使相机回卷前后画面完全一致。
    // period 为一个世界周期的尺寸（14248×9168 量级），origin 为周期原点；
    // 调用后更新 sceneRect 并 rebuild() 全部副本。
    void setTiling(const QSizeF &period, const QPointF &origin);

    // 工具栏通道闭合进度（0=展开 / 1=完全闭合）。只改副本的周期偏移与
    // 平铺周期宽度，不重建模型坐标，因此已解码封面与静态贴片全部保留。
    // 逐帧由 PosterWallPage::animateChannelClosure() 调用，与相机 setPeriod()
    // 使用同一个插值周期，保证回卷逐像素一致。
    void setChannelClosure(qreal closure);

    // 读取当前通道闭合进度，0~1。
    qreal channelClosure() const { return m_closure; }

    // 屏幕固定的毛玻璃底图：等比铺满视口，不随画布平移/缩放漂移。
    // 传入后清空按视口尺寸缓存的缩放结果，并请求重绘。
    void setBackdrop(const QPixmap &pixmap);


    // 按逻辑 id 查一个卡片实例（兼容旧接口）。周期平铺后同一 id 会有多个副本，
    // 优先返回原周期 (kx=0, ky=0) 的那个，找不到则返回任意副本或 nullptr。
    PosterCardItem *itemForId(int id) const;

    // 当前存活的卡片副本数量（含所有周期副本），用于状态栏/冒烟统计。
    int liveItemCount() const { return m_items.size(); }

    // 打开/关闭编辑模式；仅影响 drawForeground() 是否绘制吸附参考网格。
    void setEditMode(bool edit);

    // 只在新可见范围接近已裁剪边缘时才重建磁贴；force 用于 resize / 布局重置。
    // 这是整个场景的裁剪主入口：先按周期枚举待创建的副本，再回收离开
    // keepRect 的副本，最后发 liveItemsChanged。
    void syncVisibleItems(bool force = false);

    // 清空全部副本并重新按当前可见范围生成（模型换库 / 平铺周期改动时调用）。
    void rebuild();

    // 设置展开态卡片的逻辑 id（-1 表示无）；展开态作用于该 id 的所有周期副本，
    // 且该 id 的副本在裁剪阶段被强制保留（不会被 keepRect 回收）。
    void setExpandedId(int id);

    // 读取当前展开态卡片 id。
    int expandedId() const { return m_expandedId; }

    // 切换筛选镜头，只对已存在的副本重算调暗状态，不重建副本。
    void setLens(Lens lens);

    // 模型给出的世界包围盒；模型为空时返回空矩形。
    QRectF worldBounds() const;

signals:
    // 存活副本数量变化（裁剪/重建/闭合后发出），供外部统计显示。
    void liveItemsChanged(int count);

    // 卡片被激活时发出，携带逻辑 id 与场景坐标；由视图层再换算成视口矩形转发。
    void cardActivated(int id, const QPointF &scenePos);

private slots:
    // 相机 viewChanged：每次平移/缩放只做一次矩形比较，必要时启动 0ms 单次定时器
    // 延迟到事件循环空闲再同步，避免每个鼠标事件都遍历模型。
    void onViewChanged();

    // 相机 wrapped（周期回卷）：必须同帧 syncVisibleItems(true)，
    // 否则新周期方向的副本尚未创建会闪出一帧空洞。
    void onCameraWrapped();

    // 模型 libraryReset：重建全部副本并按是否有平铺周期选择 sceneRect 策略。
    void onLibraryReset();

    // 模型 geometryChanged(id)：同一逻辑 id 的所有周期副本一起 syncFromModel()，
    // 各自保留自己的 tileOffset，不会串位。
    void onGeometryChanged(int id);

    // 模型 selectionChanged：把旧选中项与新选中项的所有副本分别置 false / true。
    void onSelectionChanged(int previousId, int currentId);

    // 模型 playingChanged：只有 Playing 镜头下才需要重算全部副本的调暗状态。
    void onPlayingChanged(int previousId, int currentId);

protected:
    // 画屏幕固定的毛玻璃底层：先填主题背景色，再把按视口尺寸缓存的缩放底图
    // 映射到当前可见场景矩形（等效于固定在屏幕上，不随画布漂移）。
    void drawBackground(QPainter *painter, const QRectF &rect) override;

    // 编辑模式下画对齐吸附网格；步长随缩放自适应加倍，线宽按 1/zoom 抵消缩放。
    void drawForeground(QPainter *painter, const QRectF &rect) override;

private:
    // 为 (id, kx, ky) 创建一个副本：查模型记录 → 算 tileOffset → 先定位再加入场景
    // （防止在原周期闪一帧）→ 恢复选中/展开态 → 应用镜头 → 记入 m_items。
    PosterCardItem *createItem(int id, int kx, int ky);

    // 周期副本的真实偏移 = k*当前周期 + 该卡片所在单元的通道收缩量。
    // 由 makeItemKey 之外的所有定位逻辑共用，是闭合态与回卷一致性的关键。
    QPointF tileOffset(int kx, int ky, const PosterRecord *record) const;

    // 把 sceneRect 设为覆盖周期原点附近 5×5 个周期的大矩形，
    // 保证 items() 查询、hover 命中和大矩形绘制不被 sceneRect 裁掉。
    void updateTilingSceneRect();

    // 按当前镜头给单个副本设置/解除调暗（matchesLens 的包装）。
    void applyLensTo(PosterCardItem *item);

    // 判断逻辑 id 是否通过当前镜头：All 恒真、Favourites 看 favourite、
    // Playing 看是否等于模型 playingId()；记录缺失时保守放行。
    bool matchesLens(int id) const;

    // 判断当前可见矩形是否已经逼近上次裁剪范围边缘（padding = overscan - margin），
    // 只有逼近才需要重新裁剪；m_cullValid 为 false 时恒返回 true。
    bool needsRecull(const QRectF &visible) const;

    PosterDataModel *m_model = nullptr;          // 唯一数据源（不持有所有权）
    WallCameraController *m_camera = nullptr;    // 只读地查询可见矩形/缩放/视口尺寸
    // 复合键编码 (id, kx, ky)，见 makeItemKey；逻辑 id 不再是唯一键。
    QHash<quint64, PosterCardItem *> m_items;
    QSizeF  m_period;                            // 当前平铺周期（闭合时随 c 插值变窄）
    QPointF m_periodOrigin;                      // 周期原点，与相机 setPeriod() 一致
    qreal   m_closure = 0.0;                     // 通道闭合进度 0~1
    QTimer *m_syncTimer = nullptr;               // 0ms 单次定时器，合并高频 viewChanged

    QRectF m_cullVisibleRect;                    // 上次裁剪时的可见矩形
    bool m_cullValid = false;                    // 上述矩形是否有效（rebuild 后失效）

    int m_expandedId = -1;                       // 展开态逻辑 id，-1 表示无
    bool m_editMode = false;                     // 是否绘制编辑参考网格
    Lens m_lens = Lens::All;                     // 当前筛选镜头

    QPixmap m_backdrop;                          // 原始毛玻璃底图（QRC 资源）
    QPixmap m_backdropScaled;                    // 按视口尺寸等比放大的缓存
    QSize m_backdropScaledFor;                   // 缓存对应的视口尺寸
};

} // namespace wall
