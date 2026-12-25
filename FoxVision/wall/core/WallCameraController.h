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

// ============================================================================
// WallCameraController —— 相机（唯一持有 QGraphicsView 变换的对象）
//
// "相机"指平移位置、缩放、惯性滑行速度，以及施加到 QGraphicsView 上的变换。
// 卡片始终保持世界坐标，只有本类会改动 view 的 transform，因此它是全工程
// 唯一的变换真源。viewChanged() 通知场景/工具栏/顶部栏刷新；wrapped() 表示
// 相机刚跨过一个平铺周期回卷，场景须同帧重建副本以免出现空洞。
// ============================================================================
class WallCameraController : public QObject
{
    Q_OBJECT

public:
    // 绑定一个 QGraphicsView 构造相机；内部建立 16ms 精确定时器驱动惯性滑行。
    explicit WallCameraController(QGraphicsView *view, QObject *parent = nullptr);
    ~WallCameraController() override;

    // 当前缩放倍率，直接读 view->transform().m11()；无 view 返回 1.0。
    qreal   zoom() const;
    // 视口中心对应的场景点（即"相机看的是世界的哪一点"）。
    QPointF center() const;
    // 当前视口可见的场景矩形；marginFactor>0 时按比例向外扩张（供裁剪留余量）。
    QRectF  visibleSceneRect(qreal marginFactor = 0.0) const;
    // 视口尺寸（设备像素）。
    QSize   viewportSize() const;

    // 坐标换算：场景坐标 <-> 视口坐标。
    QPointF sceneToViewport(const QPointF &scenePos) const;
    QPointF viewportToScene(const QPointF &viewportPos) const;

    // --- 平移 -------------------------------------------------------------
    // 按视口像素 delta 移动画面（拖动语义：内容跟着光标走），随后回卷并通知。
    void panByPixels(const QPointF &delta);
    // 立即把相机中心移到 sceneCenter，随后回卷并通知。
    void setCenter(const QPointF &sceneCenter);

    // --- 缩放 -------------------------------------------------------------
    // 以 viewportAnchor 为锚点按 factor 倍率缩放（相对当前 zoom），随后回卷并通知。
    void zoomAt(qreal factor, const QPointF &viewportAnchor);
    // 用 240ms OutCubic 动画平滑缩放到 targetZoom，锚点保持不动。
    void animateZoomTo(qreal zoom, const QPointF &viewportAnchor);
    // 按档位缩放（steps 为整数，1.22^steps），锚点为视口中心，供工具栏 +/- 按钮。
    void zoomToStep(int steps);

    // 用 460ms InOutCubic 动画同时把中心与缩放过渡到目标值（程序化定位）。
    void animateViewTo(const QPointF &sceneCenter, qreal zoom);

    // --- 惯性 -------------------------------------------------------------
    // 阻尼系数（1/s，越大收得越快），钳制到 [0.6, 12]。
    qreal friction() const { return m_friction; }
    void  setFriction(qreal friction);
    // 设置初始滑行速度（视口 px/s），速度过小则停滑，否则启动惯性定时器并发 glidingChanged。
    void  setVelocity(const QPointF &pixelsPerSecond);
    QPointF velocity() const { return m_velocity; }
    // 停止滑行、清零速度并发 glidingChanged(false)。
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
    void viewChanged();                 // 相机位置/缩放任意变化
    void glidingChanged(bool gliding);  // 惯性滑行开始/结束
    // 相机刚跨越一个周期并回卷：场景必须立即重建平铺副本，避免一帧空洞
    void wrapped();

private slots:
    void onGlideTick();                 // 惯性定时器每帧回调：按 dt 平移并指数衰减速度

private:
    void   translateContent(const QPointF &sceneDelta); // 唯一平移原语（QGraphicsView::translate）
    void   setZoomKeepAnchor(qreal newZoom, const QPointF &viewportAnchor); // 缩放且锚点不动
    QPointF viewportCenterPx() const;   // 视口中心像素坐标
    void   wrapToPeriod();              // 相机中心按周期取模回卷，发 wrapped()
    void   notifyChanged();             // 统一发 viewChanged()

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
