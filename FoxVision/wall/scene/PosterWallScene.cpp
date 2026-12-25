#include "scene/PosterWallScene.h"

#include "core/PosterDataModel.h"
#include "core/PosterRecord.h"
#include "core/WallCameraController.h"
#include "core/WallLayoutEngine.h"
#include "scene/PosterCardItem.h"
#include "ui/Theme.h"

#include <QPainter>
#include <QTimer>
#include <QtMath>

namespace wall {

namespace {
// 与 Folia BRAVAIS_OVERSCAN / BRAVAIS_CULL_EDGE_MARGIN 同一套裁剪策略。
constexpr qreal kOverscan = 420.0;          // 在可见矩形外额外创建副本的余量（场景单位）
constexpr qreal kCullEdgeMargin = 160.0;    // 回收副本时比创建余量再宽松的滞回带
constexpr qreal kSnapGrid = 136.0;          // 编辑网格基准步长 = 卡片节距 kPitch

// 平铺副本的复合键：周期索引加偏置后各占 20 bit，id 占低 20 bit。
// 相机回卷后 kx/ky 只在很小的范围内，512 的偏置足够。
constexpr int kTileIndexBias = 512;

// 把 (id, kx, ky) 打包成一个 64 位键，作为 QHash<quint64, PosterCardItem*> 的键。
// 周期平铺后同一逻辑 id 会有多个图形项，因此不能再用 id 单独作键。
// 位布局：kx+bias 占 [40,60)、ky+bias 占 [20,40)、id 占 [0,20)。
quint64 makeItemKey(int id, int kx, int ky)
{
    return (quint64(quint32(kx + kTileIndexBias)) << 40)
         | (quint64(quint32(ky + kTileIndexBias)) << 20)
         | quint64(quint32(id));
}

// 取主题色并把 alpha 改为指定值，用于编辑网格的极淡线条。
inline QColor withAlphaOf(QColor color, int alpha)
{
    color.setAlpha(alpha);
    return color;
}

// 等比铺满时取中心裁剪源矩形，避免背景图被拉伸变形。
// 源图比目标更宽 → 裁左右；源图比目标更高 → 裁上下；源或目标为空时原样返回。
QRectF centeredSourceRect(const QSize &source, const QSize &target)
{
    QRectF src(QPointF(0, 0), source);
    if (source.isEmpty() || target.isEmpty())
        return src;

    const qreal sourceAspect = qreal(source.width()) / qreal(source.height());
    const qreal targetAspect = qreal(target.width()) / qreal(target.height());
    if (sourceAspect > targetAspect) {
        const qreal w = qreal(source.height()) * targetAspect;
        src.moveLeft((source.width() - w) / 2.0);
        src.setWidth(w);
    } else {
        const qreal h = qreal(source.width()) / targetAspect;
        src.moveTop((source.height() - h) / 2.0);
        src.setHeight(h);
    }
    return src;
}
} // namespace

// 构造世界层：
//   1. 关闭 QGraphicsScene 的 BSP 索引（副本频繁增删，索引维护反而更慢）；
//   2. 预加载一次 QRC 毛玻璃底图，绘制时按视口尺寸缓存缩放结果；
//   3. 建立 0ms 单次定时器，用于把高频 viewChanged 合并成一次全量同步；
//   4. 把模型四个变更信号接到对应槽，保证数据与显示一致。
PosterWallScene::PosterWallScene(PosterDataModel *model, QObject *parent)
    : QGraphicsScene(parent)
    , m_model(model)
{
    setItemIndexMethod(QGraphicsScene::NoIndex);

    // 毛玻璃背景随资源一起编译；这里只预加载一次，绘制时按视口尺寸缓存缩放结果。
    m_backdrop.load(QStringLiteral(":/image/background/background_frost.png"));

    m_syncTimer = new QTimer(this);
    m_syncTimer->setSingleShot(true);
    m_syncTimer->setInterval(0);
    connect(m_syncTimer, &QTimer::timeout, this, [this]() {
        syncVisibleItems(true);
    });

    if (m_model) {
        connect(m_model, &PosterDataModel::libraryReset, this, &PosterWallScene::onLibraryReset);
        connect(m_model, &PosterDataModel::geometryChanged, this, &PosterWallScene::onGeometryChanged);
        connect(m_model, &PosterDataModel::selectionChanged, this, &PosterWallScene::onSelectionChanged);
        connect(m_model, &PosterDataModel::playingChanged, this, &PosterWallScene::onPlayingChanged);
    }
}

// 绑定相机：先断开旧相机的所有连接再接新的两个信号，避免重复槽调用。
// viewChanged 走延迟合并的裁剪，wrapped 走同帧强制重建；
// 最后设一个覆盖当前世界的初始 sceneRect 并立即全量同步。
void PosterWallScene::setCamera(WallCameraController *camera)
{
    if (m_camera == camera)
        return;
    if (m_camera)
        disconnect(m_camera, nullptr, this, nullptr);

    m_camera = camera;
    if (m_camera) {
        connect(m_camera, &WallCameraController::viewChanged,
                this, &PosterWallScene::onViewChanged, Qt::UniqueConnection);
        // 相机刚回卷一个周期：必须同帧重建副本，否则回卷方向会出现一帧空洞。
        // Qt 6 的 UniqueConnection 只支持成员函数槽，不能用 lambda。
        connect(m_camera, &WallCameraController::wrapped,
                this, &PosterWallScene::onCameraWrapped, Qt::UniqueConnection);
        setSceneRect(worldBounds().adjusted(-2200, -2200, 2200, 2200));
        syncVisibleItems(true);
    }
}

// 记录平铺周期与原点（必须与相机 setPeriod() 完全相同），
// 更新 sceneRect 后重建全部副本，让新的周期偏移立即生效。
void PosterWallScene::setTiling(const QSizeF &period, const QPointF &origin)
{
    m_period = period;
    m_periodOrigin = origin;
    updateTilingSceneRect();
    rebuild();               // 用新周期重新生成平铺副本
}

// 把 sceneRect 设为以周期原点为中心、跨 5×5 个周期的大矩形。
// 滚动条已禁用；这里只给 items() 查询/索引一个足够大的范围，
// 覆盖当前相机位置附近的多个周期，避免大矩形被 sceneRect 裁掉。
void PosterWallScene::updateTilingSceneRect()
{
    const qreal pw = qMax(m_period.width(), 1.0);
    const qreal ph = qMax(m_period.height(), 1.0);
    // 滚动条已禁用；这里只给 items() 查询/索引一个足够大的范围，
    // 覆盖当前相机位置附近的多个周期，避免大矩形被 sceneRect 裁掉。
    setSceneRect(QRectF(m_periodOrigin.x() - 2.0 * pw,
                        m_periodOrigin.y() - 2.0 * ph,
                        5.0 * pw, 5.0 * ph));
}

// ---------------------------------------------------------------------------
// 通道闭合：把「周期缩短 + 通道收缩」表达为副本偏移，卡片本身不重建。
//
// 基准卡片坐标 p 属于第 u = floor(p.x / baseUnitSpan()) 个大单元；闭合时
// 第 u 个单元整体左移 u*Δ*c（Δ = 通道宽 - 普通墙间隙）。第 k 个周期副本
// 再叠加 k*P'(c)，P'(c) = 4*(baseUnitSpan - Δ*c) 是闭合后的周期宽。
// 因此 p + k*P - (u+4k)*Δ*c == p + closureShift(p) + k*P'(c)，两种写法等价，
// 场景与相机只要共用同一个 P'(c) 就能逐像素回卷一致。
// ---------------------------------------------------------------------------
// 计算第 (kx, ky) 个周期副本的真实偏移：先是整数倍周期，再叠加该卡片
// 所在单元的通道收缩量 closureShift(record->rect.left())。
// 所有副本定位都必须经过这里，才能保证闭合动画与周期回卷互不打架。
QPointF PosterWallScene::tileOffset(int kx, int ky, const PosterRecord *record) const
{
    QPointF offset(kx * m_period.width(), ky * m_period.height());
    if (record)
        offset.rx() += WallLayoutEngine::closureShift(record->rect.left());
    return offset;
}

// 逐帧设置通道闭合进度：钳到 [0,1]、与旧值近似相等则跳过。
// 闭合态周期由布局引擎给出（与相机 setPeriod() 同源），随后只更新
// 已有副本的 setTileIndex（内部是 setPos，不重建封面/静态贴片），
// 最后强制同步一次可见项并广播副本数量。
void PosterWallScene::setChannelClosure(qreal closure)
{
    const qreal c = qBound(0.0, closure, 1.0);
    if (qFuzzyCompare(m_closure, c))
        return;

    m_closure = c;
    // 闭合态周期由布局引擎插值得到，与相机 setPeriod() 用的是同一个值。
    m_period = WallLayoutEngine::bravaisFieldSize();
    updateTilingSceneRect();

    // 已存在的副本只改位置：setTileIndex() 内部是 setPos()，不会重建
    // 已解码封面或静态贴片，逐帧合拢因此很轻。
    for (PosterCardItem *item : std::as_const(m_items)) {
        if (!item)
            continue;
        const PosterRecord *record = m_model ? m_model->find(item->recordId()) : nullptr;
        item->setTileIndex(item->tileKx(), item->tileKy(),
                           tileOffset(item->tileKx(), item->tileKy(), record));
    }
    syncVisibleItems(true);
    emit liveItemsChanged(m_items.size());
}

// 替换毛玻璃底图，同时让按视口尺寸的缩放缓存失效，并请求重绘整个场景。
void PosterWallScene::setBackdrop(const QPixmap &pixmap)
{
    m_backdrop = pixmap;
    m_backdropScaled = QPixmap();
    m_backdropScaledFor = QSize();
    update();
}

// 世界包围盒直接委托给模型（模型为空时返回空矩形）。
QRectF PosterWallScene::worldBounds() const
{
    return m_model ? m_model->worldBounds() : QRectF();
}

// 相机每次平移/缩放都会发出 viewChanged：这里只做一次矩形比较，
// 逼近裁剪边缘且定时器未激活时才启动 0ms 单次定时器，
// 避免每个鼠标事件都遍历 780 条记录。
void PosterWallScene::onViewChanged()
{
    if (!m_camera)
        return;
    // 每个鼠标移动事件都只做一次矩形比较，不再遍历 780 条记录。
    if (needsRecull(m_camera->visibleSceneRect()) && !m_syncTimer->isActive())
        m_syncTimer->start();
}

// 相机周期回卷：回卷与重绘必须在同一帧完成，不能等 0ms 的 syncTimer，
// 否则新周期方向的副本还没建出来会闪出一帧空洞。
void PosterWallScene::onCameraWrapped()
{
    // 回卷与重绘必须在同一帧完成，不能等 0ms 的 syncTimer，
    // 否则新周期方向的副本还没建出来会闪出一帧空洞。
    syncVisibleItems(true);
}

// 滞回判定：可见矩形只要越过「上次裁剪矩形 ± (overscan - margin)」
// 的任一边界就需要重新裁剪；m_cullValid=false（重建后）时恒为真。
bool PosterWallScene::needsRecull(const QRectF &visible) const
{
    if (!m_cullValid)
        return true;

    const qreal padding = kOverscan - kCullEdgeMargin;
    return visible.left() < m_cullVisibleRect.left() - padding
        || visible.right() > m_cullVisibleRect.right() + padding
        || visible.top() < m_cullVisibleRect.top() - padding
        || visible.bottom() > m_cullVisibleRect.bottom() + padding;
}

// 模型换库：清空并重建全部副本；有平铺周期时按 5×5 周期设 sceneRect，
// 否则退回以 worldBounds() 外扩 2200 的旧策略。
void PosterWallScene::onLibraryReset()
{
    rebuild();
    if (!m_period.isEmpty())
        updateTilingSceneRect();
    else
        setSceneRect(worldBounds().adjusted(-2200, -2200, 2200, 2200));
}

// 某条模型记录的几何被改动：所有周期副本共享同一条模型记录，逐一刷新
// （各自保留 tileOffset），避免只改到其中一个副本。
void PosterWallScene::onGeometryChanged(int id)
{
    // 所有周期副本共享同一条模型记录，逐一刷新（各自保留 tileOffset）。
    for (PosterCardItem *item : std::as_const(m_items)) {
        if (item && item->recordId() == id)
            item->syncFromModel();
    }
}

// 选中项变化：按逻辑 id 把旧项所有副本置为未选中、新项所有副本置为选中。
void PosterWallScene::onSelectionChanged(int previousId, int currentId)
{
    for (PosterCardItem *item : std::as_const(m_items)) {
        if (!item)
            continue;
        if (item->recordId() == previousId)
            item->setSelected(false);
        if (item->recordId() == currentId)
            item->setSelected(true);
    }
}

// 播放项变化：只有 Playing 镜头下高亮结果会变化，此时重算所有副本调暗状态。
void PosterWallScene::onPlayingChanged(int previousId, int currentId)
{
    Q_UNUSED(previousId)
    Q_UNUSED(currentId)
    if (m_lens == Lens::Playing) {
        for (PosterCardItem *item : std::as_const(m_items))
            applyLensTo(item);
    }
}

// 兼容旧接口：优先返回原周期 (0,0) 的副本，否则返回任意一个副本。
// 周期平铺后同一逻辑 id 可能有多个图形项，这里给出一个确定性的选择。
PosterCardItem *PosterWallScene::itemForId(int id) const
{
    // 兼容旧接口：优先返回原周期 (0,0) 的副本，否则返回任意一个副本。
    PosterCardItem *fallback = nullptr;
    for (PosterCardItem *item : std::as_const(m_items)) {
        if (!item || item->recordId() != id)
            continue;
        if (item->tileKx() == 0 && item->tileKy() == 0)
            return item;
        if (!fallback)
            fallback = item;
    }
    return fallback;
}

// 全量重建：从场景移除并 deleteLater 所有副本，清空哈希表与展开态，
// 使裁剪缓存失效，然后强制按当前可见矩形重新生成。
void PosterWallScene::rebuild()
{
    for (PosterCardItem *item : std::as_const(m_items)) {
        removeItem(item);
        item->deleteLater();
    }
    m_items.clear();
    m_expandedId = -1;
    m_cullValid = false;
    syncVisibleItems(true);
}

// 创建单个副本：查模型记录（缺失返回 nullptr）→ 算 tileOffset → 构造
// PosterCardItem → 先定位到所属周期再加入场景 → 恢复选中/展开态 →
// 应用镜头调暗 → 以 makeItemKey 记入 m_items。
PosterCardItem *PosterWallScene::createItem(int id, int kx, int ky)
{
    const PosterRecord *record = m_model ? m_model->find(id) : nullptr;
    if (!record)
        return nullptr;

    const QPointF offset = tileOffset(kx, ky, record);
    auto *item = new PosterCardItem(*record, m_model);
    // 先定位到所属周期再加入场景，避免出现"先在原周期闪一帧"的跳变。
    item->setTileIndex(kx, ky, offset);
    addItem(item);
    if (m_model->selectedId() == id)
        item->setSelected(true, false);
    if (m_expandedId == id)
        item->setExpanded(true, false);
    applyLensTo(item);

    m_items.insert(makeItemKey(id, kx, ky), item);
    return item;
}

// 裁剪主入口（无限画布性能核心）：
//   1. 取相机可见场景矩形；非强制且未逼近边缘时直接返回；
//   2. 形成 createRect（外扩 overscan）与 keepRect（再外扩滞回带）；
//   3. 按周期枚举与 createRect 相交的 (kx,ky)，把查询矩形搬回原周期后
//      向模型要 idsIntersecting，缺哪个键就 createItem 哪个；
//   4. 反向遍历 m_items，用真实 mapRectToScene(cardRect()) 与 keepRect 判定，
//      不保留的移除并 deleteLater（展开态 id 强制保留）；
//   5. 广播存活数量。
void PosterWallScene::syncVisibleItems(bool force)
{
    if (!m_model || !m_camera)
        return;

    const QRectF visible = m_camera->visibleSceneRect();
    if (!force && !needsRecull(visible))
        return;

    const QRectF createRect = visible.adjusted(-kOverscan, -kOverscan, kOverscan, kOverscan);
    const QRectF keepRect = visible.adjusted(-kOverscan - kCullEdgeMargin,
                                             -kOverscan - kCullEdgeMargin,
                                             kOverscan + kCullEdgeMargin,
                                             kOverscan + kCullEdgeMargin);
    m_cullVisibleRect = visible;
    m_cullValid = true;

    // 按平铺周期枚举所有与 createRect 相交的周期副本。
    // 周期远大于视口，通常只需 2x2 或 3x3 个周期，裁剪依旧是线性的。
    const bool tiling = !m_period.isEmpty()
                     && m_period.width() > 1.0 && m_period.height() > 1.0;
    const qreal pw = tiling ? m_period.width()  : 0.0;
    const qreal ph = tiling ? m_period.height() : 0.0;
    const int kxMin = tiling ? qFloor((createRect.left()   - m_periodOrigin.x()) / pw) : 0;
    const int kxMax = tiling ? qFloor((createRect.right()  - m_periodOrigin.x()) / pw) : 0;
    const int kyMin = tiling ? qFloor((createRect.top()    - m_periodOrigin.y()) / ph) : 0;
    const int kyMax = tiling ? qFloor((createRect.bottom() - m_periodOrigin.y()) / ph) : 0;

    // 闭合时卡片会向左收缩，查询矩形要往右放宽同样的量，才不会漏掉
    // 「原本在视口外、合拢后进入视口」的卡片。真实位置仍在 keep 阶段
    // 用 mapRectToScene() 判定，因此这里只放宽查询、不影响裁剪正确性。
    const qreal maxShift = WallLayoutEngine::closureMaxShift();

    for (int kx = kxMin; kx <= kxMax; ++kx) {
        for (int ky = kyMin; ky <= kyMax; ++ky) {
            const QPointF offset(kx * pw, ky * ph);
            // 把查询矩形搬回原周期，模型里始终只有一套原始记录。
            const QRectF localRect = createRect.adjusted(0, 0, maxShift, 0)
                                              .translated(-offset);
            const QVector<int> ids = m_model->idsIntersecting(localRect);
            for (int id : ids) {
                const quint64 key = makeItemKey(id, kx, ky);
                if (!m_items.contains(key))
                    createItem(id, kx, ky);
            }
        }
    }

    for (auto it = m_items.begin(); it != m_items.end();) {
        PosterCardItem *item = it.value();
        if (!item) {
            it = m_items.erase(it);
            continue;
        }
        const QRectF rect = item->mapRectToScene(item->cardRect());
        const bool keep = (item->recordId() == m_expandedId) || rect.intersects(keepRect);
        if (keep) {
            ++it;
            continue;
        }
        removeItem(item);
        item->deleteLater();
        it = m_items.erase(it);
    }

    emit liveItemsChanged(m_items.size());
}

// 设置展开态 id：按逻辑 id 作用于所有周期副本（旧的收起、新的展开），
// 保证相机回卷后展开状态视觉连续；相同 id 直接返回。
void PosterWallScene::setExpandedId(int id)
{
    if (m_expandedId == id)
        return;

    const int previous = m_expandedId;
    m_expandedId = id;

    // 展开态按逻辑 id 作用到所有周期副本，保证回卷后视觉连续。
    for (PosterCardItem *item : std::as_const(m_items)) {
        if (!item)
            continue;
        if (item->recordId() == previous)
            item->setExpanded(false);
        if (item->recordId() == id)
            item->setExpanded(true);
    }
}

// 切换编辑模式；仅改变标志并请求重绘（网格在 drawForeground 中按需绘制）。
void PosterWallScene::setEditMode(bool edit)
{
    if (m_editMode == edit)
        return;
    m_editMode = edit;
    update();
}

// 切换筛选镜头；不重建副本，只对现有副本重算调暗状态。
void PosterWallScene::setLens(Lens lens)
{
    if (m_lens == lens)
        return;
    m_lens = lens;
    for (PosterCardItem *item : std::as_const(m_items))
        applyLensTo(item);
}

// 镜头匹配判定：All 全部放行；Favourites 看记录 favourite；
// Playing 看是否等于模型当前 playingId()；记录缺失时保守放行（不调暗）。
bool PosterWallScene::matchesLens(int id) const
{
    if (m_lens == Lens::All)
        return true;
    const PosterRecord *record = m_model->find(id);
    if (!record)
        return true;
    if (m_lens == Lens::Favourites)
        return record->favourite;
    return m_model->playingId() == id;
}

// 把镜头判定结果转成卡片调暗状态（不匹配 → setDimmed(true)）。
void PosterWallScene::applyLensTo(PosterCardItem *item)
{
    if (!item)
        return;
    item->setDimmed(!matchesLens(item->recordId()));
}

// 绘制屏幕固定的毛玻璃底层：
//   1. 用主题背景色 fillRect（兜底不透明底）；
//   2. 按相机视口尺寸缓存一份 KeepAspectRatioByExpanding 的缩放底图；
//   3. 每帧把这张底图映射到「当前可见场景矩形」，由于 QGraphicsView 已经
//      对该矩形做了相机变换，视觉上底图固定在屏幕上，不随画布平移漂移；
//   4. 用 centeredSourceRect 做中心裁剪，避免宽高比不同导致拉伸；
//   5. 暗色主题不透明度 0.92、亮色 0.22，最后 restore。
void PosterWallScene::drawBackground(QPainter *painter, const QRectF &rect)
{
    const ThemePalette &palette = ThemeManager::instance().palette();
    painter->fillRect(rect, palette.background);

    if (!m_camera || m_backdrop.isNull())
        return;

    const QSize viewport = m_camera->viewportSize();
    if (viewport.isEmpty())
        return;
    if (m_backdropScaledFor != viewport) {
        m_backdropScaled = m_backdrop.scaled(viewport,
                                             Qt::KeepAspectRatioByExpanding,
                                             Qt::SmoothTransformation);
        m_backdropScaledFor = viewport;
    }

    // 画面固定在屏幕上：每帧把同一张底图映射到当前可见场景矩形，
    // 画布平移时底图不会跟着卡片漂移。
    const QRectF visible = m_camera->visibleSceneRect(0.0);
    if (visible.isEmpty())
        return;

    painter->save();
    painter->setClipRect(rect);
    painter->setOpacity(palette.dark ? 0.92 : 0.22);
    painter->drawPixmap(visible, m_backdropScaled,
                        centeredSourceRect(m_backdropScaled.size(), viewport));
    painter->restore();
}

// 编辑模式的对齐吸附参考网格：
//   步长从 kSnapGrid 起、在屏幕像素小于 14 时不断翻倍，避免缩小后网格糊成一片；
//   线宽取 1/zoom 抵消视图缩放，颜色用主题 textPrimary 的极低 alpha。
void PosterWallScene::drawForeground(QPainter *painter, const QRectF &rect)
{
    if (!m_editMode)
        return;

    const ThemePalette &palette = ThemeManager::instance().palette();
    const qreal zoom = m_camera ? m_camera->zoom() : 1.0;
    qreal step = kSnapGrid;
    while (step * zoom < 14.0)
        step *= 2.0;

    painter->save();
    painter->setClipRect(rect);
    painter->setPen(QPen(withAlphaOf(palette.textPrimary, palette.dark ? 18 : 26), 1.0 / qMax(0.25, zoom)));

    const qreal left = std::floor(rect.left() / step) * step;
    const qreal top = std::floor(rect.top() / step) * step;
    for (qreal x = left; x < rect.right(); x += step)
        painter->drawLine(QPointF(x, rect.top()), QPointF(x, rect.bottom()));
    for (qreal y = top; y < rect.bottom(); y += step)
        painter->drawLine(QPointF(rect.left(), y), QPointF(rect.right(), y));

    painter->restore();
}

} // namespace wall
