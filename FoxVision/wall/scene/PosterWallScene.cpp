#include "scene/PosterWallScene.h"

#include "core/PosterDataModel.h"
#include "core/WallCameraController.h"
#include "scene/PosterCardItem.h"
#include "ui/Theme.h"

#include <QPainter>
#include <QTimer>

namespace wall {

namespace {
// 与 Folia BRAVAIS_OVERSCAN / BRAVAIS_CULL_EDGE_MARGIN 同一套裁剪策略。
constexpr qreal kOverscan = 420.0;
constexpr qreal kCullEdgeMargin = 160.0;
constexpr qreal kSnapGrid = 136.0;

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
        setSceneRect(worldBounds().adjusted(-2200, -2200, 2200, 2200));
        syncVisibleItems(true);
    }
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
    setSceneRect(worldBounds().adjusted(-2200, -2200, 2200, 2200));
}

void PosterWallScene::onGeometryChanged(int id)
{
    PosterCardItem *item = itemForId(id);
    if (!item)
        return;
    if (const PosterRecord *record = m_model->find(id))
        item->setPos(record->rect.topLeft());
}

void PosterWallScene::onSelectionChanged(int previousId, int currentId)
{
    if (PosterCardItem *item = itemForId(previousId))
        item->setSelected(false);
    if (PosterCardItem *item = itemForId(currentId))
        item->setSelected(true);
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
    return m_items.value(id, nullptr);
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

PosterCardItem *PosterWallScene::createItem(int id)
{
    const PosterRecord *record = m_model ? m_model->find(id) : nullptr;
    if (!record)
        return nullptr;

    auto *item = new PosterCardItem(*record, m_model);
    addItem(item);
    if (m_model->selectedId() == id)
        item->setSelected(true, false);
    if (m_expandedId == id)
        item->setExpanded(true, false);
    applyLensTo(item);

    m_items.insert(id, item);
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

    const QVector<int> wanted = m_model->idsIntersecting(createRect);
    for (int id : wanted) {
        if (!m_items.contains(id))
            createItem(id);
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

    if (PosterCardItem *item = itemForId(previous))
        item->setExpanded(false);
    if (PosterCardItem *item = itemForId(id))
        item->setExpanded(true);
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
