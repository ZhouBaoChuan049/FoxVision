#include "scene/PosterWallView.h"

#include "core/WallCameraController.h"
#include "core/WallLayoutEngine.h"
#include "scene/PosterWallScene.h"

#include <QApplication>
#include <QGraphicsScene>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QtMath>

namespace wall {

// 构造视口：所有 QGraphicsView 自带行为都关掉，把变换与滚动完全交给相机。
//   NoFrame / ScrollBarAlwaysOff：无边框无滚动条；
//   NoDrag / NoAnchor / NoAnchor：禁用内建拖拽与锚点，避免和相机变换打架；
//   FullViewportUpdate：相机移动时整屏重绘更快（少一层区域计算）；
//   DontSavePainterState / DontAdjustForAntialiasing：减少每帧状态开销；
//   WA_OpaquePaintEvent：由场景 drawBackground 铺满底色，无需 Qt 擦背景。
PosterWallView::PosterWallView(QWidget *parent)
    : QGraphicsView(parent)
{
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setAlignment(Qt::AlignLeft | Qt::AlignTop);
    setDragMode(QGraphicsView::NoDrag);
    setTransformationAnchor(QGraphicsView::NoAnchor);
    setResizeAnchor(QGraphicsView::NoAnchor);

    // 相机移动时整屏重绘缓存磁贴，比 BoundingRectViewportUpdate 少一层区域计算。
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    setOptimizationFlag(QGraphicsView::DontSavePainterState, true);
    setOptimizationFlag(QGraphicsView::DontAdjustForAntialiasing, true);
    setRenderHints(QPainter::SmoothPixmapTransform);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    viewport()->setAttribute(Qt::WA_OpaquePaintEvent, true);
    viewport()->setCursor(Qt::OpenHandCursor);

    m_camera = new WallCameraController(this, this);
}

// 绑定世界层：交给基类 setScene()，清掉可能指向旧场景的 hover 指针，
// 再把本视图的相机注入场景（场景据此接 viewChanged / wrapped 并做裁剪）。
void PosterWallView::setWallScene(PosterWallScene *scene)
{
    m_wallScene = scene;
    setScene(scene);
    clearHoveredCard();
    if (scene)
        scene->setCamera(m_camera);
}

// 命中测试：QGraphicsView::items(scenePos) 只按 boundingRect 粗筛，
// 这里再逐个 dynamic_cast 成 PosterCardItem 并用 shape() 精筛，
// 避免圆角/外扩区域外的误命中；返回最上层命中的卡片或 nullptr。
PosterCardItem *PosterWallView::cardAt(const QPoint &viewportPos) const
{
    if (!scene())
        return nullptr;

    const QPointF scenePos = mapToScene(viewportPos);
    const QList<QGraphicsItem *> items = scene()->items(scenePos);
    for (QGraphicsItem *item : items) {
        auto *card = dynamic_cast<PosterCardItem *>(item);
        if (card && card->shape().contains(card->mapFromScene(scenePos)))
            return card;
    }
    return nullptr;
}

// 只做一次命中测试并在目标变化时切换 setHovered(false/true)，
// 同时把光标改成手型/张开手型。相同目标直接返回，避免逐帧触发动画。
void PosterWallView::updateHoveredCard(const QPoint &viewportPos)
{
    PosterCardItem *card = cardAt(viewportPos);
    if (m_hoverItem.data() == card)
        return;

    if (m_hoverItem)
        m_hoverItem->setHovered(false);
    m_hoverItem = card;
    if (m_hoverItem)
        m_hoverItem->setHovered(true);

    viewport()->setCursor(card ? Qt::PointingHandCursor : Qt::OpenHandCursor);
}

// 清除悬停态；仅空闲态才复位光标（交互中光标由状态机控制，不能覆盖）。
void PosterWallView::clearHoveredCard()
{
    if (m_hoverItem)
        m_hoverItem->setHovered(false);
    m_hoverItem = nullptr;
    if (m_mode == Interaction::None)
        viewport()->setCursor(Qt::OpenHandCursor);
}

// 左键/中键按下：其他按键交基类。
// 先复位本次交互的全部状态（起始点、样本、时钟）、停掉惯性滑行，
// 再按以下优先级分派：
//   中键或未命中卡片 → Panning（平移画布）
//   编辑态且命中卡片 → DraggingCard（记录偏移、抬高 Z、发 draggingChanged）
//   其余（普通点击卡片）→ PendingCard（等松键判定是否算一次点击）
void PosterWallView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton && event->button() != Qt::MiddleButton) {
        QGraphicsView::mousePressEvent(event);
        return;
    }

    clearHoveredCard();

    m_pressPos = event->pos();
    m_lastPos = event->pos();
    m_movedEnough = false;
    m_samples.clear();
    m_dragClock.restart();
    addSample(event->pos());

    m_camera->stopGlide();

    PosterCardItem *card = (event->button() == Qt::LeftButton) ? cardAt(event->pos()) : nullptr;

    if (event->button() == Qt::MiddleButton || !card) {
        m_mode = Interaction::Panning;
        viewport()->setCursor(Qt::ClosedHandCursor);
    } else if (m_editMode) {
        m_mode = Interaction::DraggingCard;
        m_dragItem = card;
        m_dragOffset = card->pos() - mapToScene(event->pos());
        m_dragStartPos = card->pos();
        card->setZValue(3000.0);
        viewport()->setCursor(Qt::ClosedHandCursor);
        emit draggingChanged(true);
    } else {
        m_mode = Interaction::PendingCard;
        m_pendingItem = card;
        viewport()->setCursor(Qt::PointingHandCursor);
    }

    event->accept();
}

// 鼠标移动：
//   空闲态只更新 hover（关键：惯性把画布带到静止指针下不算真实移动，
//   因此不会误触发卡片 hover 动画）；
//   交互态先算相对上一点的 delta 与是否超过系统拖拽阈值，再按状态分派：
//     PendingCard 超阈值 → 升级为 Panning 并补一次 panByPixels；
//     Panning → 平移并采样；
//     DraggingCard → 目标点 = 场景点 + 按下偏移，可吸附后 setPos。
void PosterWallView::mouseMoveEvent(QMouseEvent *event)
{
    if (m_mode == Interaction::None) {
        // 只有真实鼠标移动才更新 hover；惯性/补间把卡片带到指针下不算。
        updateHoveredCard(event->pos());
        event->accept();
        return;
    }

    const QPoint delta = event->pos() - m_lastPos;
    m_lastPos = event->pos();

    if ((event->pos() - m_pressPos).manhattanLength() > QApplication::startDragDistance())
        m_movedEnough = true;

    switch (m_mode) {
    case Interaction::PendingCard:
        if (m_movedEnough) {
            m_pendingItem = nullptr;
            m_mode = Interaction::Panning;
            viewport()->setCursor(Qt::ClosedHandCursor);
            m_camera->panByPixels(QPointF(delta));
            addSample(event->pos());
        }
        break;

    case Interaction::Panning:
        m_camera->panByPixels(QPointF(delta));
        addSample(event->pos());
        break;

    case Interaction::DraggingCard:
        if (m_dragItem) {
            QPointF target = mapToScene(event->pos()) + m_dragOffset;
            if (m_snapEnabled)
                target = WallLayoutEngine::snapPoint(target, m_snapGrid);
            m_dragItem->setPos(target);
        }
        break;

    default:
        break;
    }

    event->accept();
}

// 松键收尾：
//   PendingCard 且未超过阈值且 shape 仍命中 → 把卡片 sceneBoundingRect
//     映射回视口得到屏幕矩形，发 cardClicked 与 cardActivated（详情入口）；
//     否则发 blankClicked。
//   Panning → 估算释放速度，超过 40 才交给相机继续惯性滑行。
//   DraggingCard → 位置真的变了才发 cardMoved，并把 Z 值降回 1。
// 最后统一 finishInteraction() 并 accept()。
void PosterWallView::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_mode == Interaction::None) {
        QGraphicsView::mouseReleaseEvent(event);
        return;
    }

    if (event->button() != Qt::LeftButton && event->button() != Qt::MiddleButton) {
        QGraphicsView::mouseReleaseEvent(event);
        return;
    }

    switch (m_mode) {
    case Interaction::PendingCard: {
        if (!m_movedEnough && m_pendingItem) {
            const QPointF scenePos = mapToScene(event->pos());
            const QPointF local = m_pendingItem->mapFromScene(scenePos);
            if (m_pendingItem->shape().contains(local)) {
                const QRectF viewportRect =
                    mapFromScene(m_pendingItem->sceneBoundingRect()).boundingRect();
                emit cardClicked(m_pendingItem->recordId(), scenePos);
                emit cardActivated(m_pendingItem->recordId(), viewportRect);
            } else {
                emit blankClicked();
            }
        }
        break;
    }
    case Interaction::Panning: {
        const QPointF velocity = releaseVelocity();
        if (velocity.manhattanLength() > 40.0)
            m_camera->setVelocity(velocity);
        break;
    }
    case Interaction::DraggingCard: {
        if (m_dragItem) {
            if (m_dragItem->pos() != m_dragStartPos)
                emit cardMoved(m_dragItem->recordId());
            m_dragItem->setZValue(1.0);
        }
        break;
    }
    default:
        break;
    }

    finishInteraction();
    event->accept();
}

// 结束交互：复位状态机与全部临时指针/样本、恢复张开手型光标，
// 若本次是拖卡则补发 draggingChanged(false) 让外部恢复抓图等开销动作。
void PosterWallView::finishInteraction()
{
    const bool wasDraggingCard = (m_mode == Interaction::DraggingCard);
    m_mode = Interaction::None;
    m_pendingItem = nullptr;
    m_dragItem = nullptr;
    m_samples.clear();
    viewport()->setCursor(Qt::OpenHandCursor);
    if (wasDraggingCard)
        emit draggingChanged(false);
}

// 速度采样：记录 (elapsed 毫秒, 视口坐标)，最多保留 8 个；
// 超过 2 个时把早于 160ms 的旧样本丢弃，保证速度只反映最近一小段手势。
void PosterWallView::addSample(const QPoint &pos)
{
    const qint64 now = m_dragClock.isValid() ? m_dragClock.elapsed() : 0;
    m_samples.append({ now, pos });
    while (m_samples.size() > 8)
        m_samples.removeFirst();
    while (m_samples.size() > 2 && now - m_samples.first().first > 160)
        m_samples.removeFirst();
}

// 估算松手速度：从最早样本向前找一个距今至少 14ms 的样本，
// 用「最后一点 - 该点」的位移乘 900/dt 得到像素/秒量级速度；
// 样本不足或全都太新时返回零向量（即不产生惯性）。
QPointF PosterWallView::releaseVelocity() const
{
    if (m_samples.size() < 2)
        return QPointF();

    const qint64 now = m_dragClock.elapsed();
    const QPoint &last = m_samples.last().second;

    for (int i = 0; i < m_samples.size() - 1; ++i) {
        const qint64 dt = now - m_samples.at(i).first;
        if (dt < 14)
            continue;
        const QPoint delta = last - m_samples.at(i).second;
        return QPointF(delta) * (900.0 / qreal(dt));
    }
    return QPointF();
}

// 滚轮分派：Ctrl 修饰 → 以光标为锚按 1.18^steps 缩放（zoomAt）；
// 否则当作平移量（优先 pixelDelta，其次 angleDelta*0.85），
// Shift 修饰把纵向滚动转成横向，最后停惯性并 panByPixels。
void PosterWallView::wheelEvent(QWheelEvent *event)
{
    clearHoveredCard();

    if (event->modifiers() & Qt::ControlModifier) {
        const qreal steps = event->angleDelta().y() / 120.0;
        if (!qFuzzyIsNull(steps))
            m_camera->zoomAt(qPow(1.18, steps), event->position());
        event->accept();
        return;
    }

    QPointF delta;
    if (!event->pixelDelta().isNull())
        delta = QPointF(event->pixelDelta());
    else
        delta = QPointF(event->angleDelta()) * 0.85;

    if (event->modifiers() & Qt::ShiftModifier)
        delta = QPointF(delta.y(), 0.0);

    if (!delta.isNull()) {
        m_camera->stopGlide();
        m_camera->panByPixels(delta);
        event->accept();
        return;
    }

    QGraphicsView::wheelEvent(event);
}

// 视口尺寸变化会改变相机可见矩形与裁剪范围：清 hover、强制场景全量
// 同步一次（不等逐帧边缘检测），并补发 viewChanged 通知其它订阅者。
void PosterWallView::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    clearHoveredCard();

    // 视口尺寸变化会改变裁剪范围，强制同步一次，不等逐帧边缘检测。
    if (m_wallScene)
        m_wallScene->syncVisibleItems(true);
    if (m_camera)
        emit m_camera->viewChanged();
}

// 指针离开视口：先清悬停态，再交给基类做默认处理。
void PosterWallView::leaveEvent(QEvent *event)
{
    clearHoveredCard();
    QGraphicsView::leaveEvent(event);
}

// 切换编辑模式：清 hover 以免旧高亮残留，并把标志同步给场景
// （场景仅用它决定 drawForeground 是否画吸附网格）。
void PosterWallView::setEditMode(bool edit)
{
    if (m_editMode == edit)
        return;
    m_editMode = edit;
    clearHoveredCard();
    if (m_wallScene)
        m_wallScene->setEditMode(edit);
}

} // namespace wall
