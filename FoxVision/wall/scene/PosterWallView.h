#pragma once

#include "scene/PosterCardItem.h"

#include <QElapsedTimer>
#include <QGraphicsView>
#include <QPointer>
#include <QPoint>
#include <QVector>

namespace wall {

class PosterWallScene;
class WallCameraController;

// 无限画布视口。相机、惯性和指针状态机都在这里；卡片悬停只在真实
// 鼠标移动时更新，避免画布从指针底下经过时误触发动画（对应 BravaisTile
// 的 pointerStayed 规则）。
class PosterWallView : public QGraphicsView
{
    Q_OBJECT

public:
    explicit PosterWallView(QWidget *parent = nullptr);

    WallCameraController *camera() const { return m_camera; }

    void setWallScene(PosterWallScene *scene);
    PosterWallScene *wallScene() const { return m_wallScene; }

    void setEditMode(bool edit);
    bool isEditMode() const { return m_editMode; }

    void setSnapEnabled(bool enabled) { m_snapEnabled = enabled; }
    bool isSnapEnabled() const { return m_snapEnabled; }

    void setSnapGrid(qreal grid) { m_snapGrid = qMax(2.0, grid); }
    qreal snapGrid() const { return m_snapGrid; }

signals:
    void blankClicked();
    void cardClicked(int id, const QPointF &scenePos);
    // 点击卡片进入详情界面：附带卡片当前在视口里的屏幕矩形，
    // 供覆盖层把这张卡从画布中「脱离」出来做放大动画。
    void cardActivated(int id, const QRectF &viewportRect);
    void cardMoved(int id);
    void draggingChanged(bool dragging);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    enum class Interaction { None, PendingCard, Panning, DraggingCard };

    PosterCardItem *cardAt(const QPoint &viewportPos) const;
    void updateHoveredCard(const QPoint &viewportPos);
    void clearHoveredCard();
    void addSample(const QPoint &pos);
    QPointF releaseVelocity() const;
    void finishInteraction();

    WallCameraController *m_camera = nullptr;
    PosterWallScene *m_wallScene = nullptr;

    Interaction m_mode = Interaction::None;
    QPointer<PosterCardItem> m_hoverItem;
    QPointer<PosterCardItem> m_pendingItem;
    QPointer<PosterCardItem> m_dragItem;
    QPointF m_dragOffset;
    QPointF m_dragStartPos;

    QPoint m_pressPos;
    QPoint m_lastPos;
    bool m_movedEnough = false;

    QVector<QPair<qint64, QPoint>> m_samples;
    QElapsedTimer m_dragClock;

    bool m_editMode = false;
    bool m_snapEnabled = true;
    qreal m_snapGrid = 136.0; // Folia pitch = 128 cell + 8 gap
};

} // namespace wall
