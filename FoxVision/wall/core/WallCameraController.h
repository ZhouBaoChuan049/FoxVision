#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QSizeF>
#include <QTimer>

class QGraphicsView;
class QVariantAnimation;

namespace wall {

// ---------------------------------------------------------------------------
// WallCameraController
// The single owner of the "camera": pan position, zoom, glide velocity and the
// transform applied to the QGraphicsView. Cards keep their world coordinates;
// only this class ever touches the view transform.
// ---------------------------------------------------------------------------
class WallCameraController : public QObject
{
    Q_OBJECT

public:
    explicit WallCameraController(QGraphicsView *view, QObject *parent = nullptr);
    ~WallCameraController() override;

    qreal   zoom() const;
    QPointF center() const;                     // scene point under the viewport centre
    QRectF  visibleSceneRect(qreal marginFactor = 0.0) const;
    QSize   viewportSize() const;

    QPointF sceneToViewport(const QPointF &scenePos) const;
    QPointF viewportToScene(const QPointF &viewportPos) const;

    // --- panning -----------------------------------------------------------
    // Moves the rendered content by `delta` device pixels (drag semantics:
    // content follows the cursor).
    void panByPixels(const QPointF &delta);
    // Moves the camera centre to `sceneCenter` immediately.
    void setCenter(const QPointF &sceneCenter);

    // --- zoom --------------------------------------------------------------
    void zoomAt(qreal factor, const QPointF &viewportAnchor);
    void animateZoomTo(qreal zoom, const QPointF &viewportAnchor);
    void zoomToStep(int steps);                  // toolbar +/-

    void animateViewTo(const QPointF &sceneCenter, qreal zoom);

    // --- inertia -----------------------------------------------------------
    qreal friction() const { return m_friction; }
    void  setFriction(qreal friction);
    void  setVelocity(const QPointF &pixelsPerSecond);
    QPointF velocity() const { return m_velocity; }
    void  stopGlide();
    bool  isGliding() const { return m_glideTimer.isActive(); }

    // --- 无限循环画布 ------------------------------------------------------
    // 布局包围盒作为平铺周期：相机中心按周期取模回卷，场景按同一周期平铺卡片副本，
    // 因此回卷前后画面完全一致，用户永远翻不到边界。
    void setPeriod(const QSizeF &period, const QPointF &origin = QPointF());
    QSizeF period() const { return m_period; }
    QPointF periodOrigin() const { return m_periodOrigin; }

    // 兼容旧接口（仅保留查询，不再用于钳制相机）
    void setSceneBounds(const QRectF &bounds);
    QRectF sceneBounds() const { return m_bounds; }

    qreal minZoom() const { return m_minZoom; }
    qreal maxZoom() const { return m_maxZoom; }

signals:
    void viewChanged();
    void glidingChanged(bool gliding);
    // 相机刚跨越一个周期并回卷：场景必须立即重建平铺副本，避免一帧空洞
    void wrapped();

private slots:
    void onGlideTick();

private:
    void   translateContent(const QPointF &sceneDelta);
    void   setZoomKeepAnchor(qreal newZoom, const QPointF &viewportAnchor);
    QPointF viewportCenterPx() const;
    void   wrapToPeriod();
    void   notifyChanged();

    QGraphicsView *m_view = nullptr;

    QRectF  m_bounds;
    QSizeF  m_period;         // 平铺周期（布局完整块网格尺寸）
    QPointF m_periodOrigin;   // 周期原点（布局包围盒左上角）
    qreal  m_minZoom = 0.34;
    qreal  m_maxZoom = 2.20;

    QPointF m_velocity;                 // px / second in viewport space
    qreal   m_friction = 3.10;          // decay coefficient (1/s)，松手后更快收住
    QTimer  m_glideTimer;
    QElapsedTimer m_glideClock;

    QVariantAnimation *m_anim = nullptr;
};

} // namespace wall
