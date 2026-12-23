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

void PosterWallView::setWallScene(PosterWallScene *scene)
{
    m_wallScene = scene;
    setScene(scene);
    clearHoveredCard();
    if (scene)
        scene->setCamera(m_camera);
}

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

void PosterWallView::clearHoveredCard()
{
    if (m_hoverItem)
        m_hoverItem->setHovered(false);
    m_hoverItem = nullptr;
    if (m_mode == Interaction::None)
        viewport()->setCursor(Qt::OpenHandCursor);
}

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

void PosterWallView::addSample(const QPoint &pos)
{
    const qint64 now = m_dragClock.isValid() ? m_dragClock.elapsed() : 0;
    m_samples.append({ now, pos });
    while (m_samples.size() > 8)
        m_samples.removeFirst();
    while (m_samples.size() > 2 && now - m_samples.first().first > 160)
        m_samples.removeFirst();
}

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

void PosterWallView::leaveEvent(QEvent *event)
{
    clearHoveredCard();
    QGraphicsView::leaveEvent(event);
}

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
