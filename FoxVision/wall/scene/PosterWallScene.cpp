#include "scene/PosterWallScene.h"

#include "core/PosterDataModel.h"
#include "core/WallCameraController.h"
#include "scene/PosterCardItem.h"
#include "ui/Theme.h"

#include <QPainter>
#include <QTimer>
#include <QtMath>

namespace wall {

namespace {
// 与 Folia BRAVAIS_OVERSCAN / BRAVAIS_CULL_EDGE_MARGIN 同一套裁剪策略。
constexpr qreal kOverscan = 420.0;
constexpr qreal kCullEdgeMargin = 160.0;
constexpr qreal kSnapGrid = 136.0;

// 平铺副本的复合键：周期索引加偏置后各占 20 bit，id 占低 20 bit。
// 相机回卷后 kx/ky 只在很小的范围内，512 的偏置足够。
constexpr int kTileIndexBias = 512;
quint64 makeItemKey(int id, int kx, int ky)
{
    return (quint64(quint32(kx + kTileIndexBias)) << 40)
         | (quint64(quint32(ky + kTileIndexBias)) << 20)
         | quint64(quint32(id));
}

inline QColor withAlphaOf(QColor color, int alpha)
{
    color.setAlpha(alpha);
    return color;
}

// 等比铺满时取中心裁剪源矩形，避免背景图被拉伸变形。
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

void PosterWallScene::setTiling(const QSizeF &period, const QPointF &origin)
{
    m_period = period;
    m_periodOrigin = origin;
    updateTilingSceneRect();
    rebuild();               // 用新周期重新生成平铺副本
}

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

void PosterWallScene::setBackdrop(const QPixmap &pixmap)
{
    m_backdrop = pixmap;
    m_backdropScaled = QPixmap();
    m_backdropScaledFor = QSize();
    update();
}

QRectF PosterWallScene::worldBounds() const
{
    return m_model ? m_model->worldBounds() : QRectF();
}

void PosterWallScene::onViewChanged()
{
    if (!m_camera)
        return;
    // 每个鼠标移动事件都只做一次矩形比较，不再遍历 780 条记录。
    if (needsRecull(m_camera->visibleSceneRect()) && !m_syncTimer->isActive())
        m_syncTimer->start();
}

void PosterWallScene::onCameraWrapped()
{
    // 回卷与重绘必须在同一帧完成，不能等 0ms 的 syncTimer，
    // 否则新周期方向的副本还没建出来会闪出一帧空洞。
    syncVisibleItems(true);
}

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

void PosterWallScene::onLibraryReset()
{
    rebuild();
    if (!m_period.isEmpty())
        updateTilingSceneRect();
    else
        setSceneRect(worldBounds().adjusted(-2200, -2200, 2200, 2200));
}

void PosterWallScene::onGeometryChanged(int id)
{
    // 所有周期副本共享同一条模型记录，逐一刷新（各自保留 tileOffset）。
    for (PosterCardItem *item : std::as_const(m_items)) {
        if (item && item->recordId() == id)
            item->syncFromModel();
    }
}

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

void PosterWallScene::onPlayingChanged(int previousId, int currentId)
{
    Q_UNUSED(previousId)
    Q_UNUSED(currentId)
    if (m_lens == Lens::Playing) {
        for (PosterCardItem *item : std::as_const(m_items))
            applyLensTo(item);
    }
}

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

PosterCardItem *PosterWallScene::createItem(int id, int kx, int ky)
{
    const PosterRecord *record = m_model ? m_model->find(id) : nullptr;
    if (!record)
        return nullptr;

    const QPointF offset(kx * m_period.width(), ky * m_period.height());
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

    for (int kx = kxMin; kx <= kxMax; ++kx) {
        for (int ky = kyMin; ky <= kyMax; ++ky) {
            const QPointF offset(kx * pw, ky * ph);
            // 把查询矩形搬回原周期，模型里始终只有一套原始记录。
            const QRectF localRect = createRect.translated(-offset);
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

void PosterWallScene::setEditMode(bool edit)
{
    if (m_editMode == edit)
        return;
    m_editMode = edit;
    update();
}

void PosterWallScene::setLens(Lens lens)
{
    if (m_lens == lens)
        return;
    m_lens = lens;
    for (PosterCardItem *item : std::as_const(m_items))
        applyLensTo(item);
}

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

void PosterWallScene::applyLensTo(PosterCardItem *item)
{
    if (!item)
        return;
    item->setDimmed(!matchesLens(item->recordId()));
}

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
