#include "core/WallCameraController.h"

#include <QGraphicsView>
#include <QVariantAnimation>
#include <QtMath>
#include <cmath>

namespace wall {

namespace {
constexpr qreal kMaxGlideVelocity = 3000.0; // px/s，避免一次甩动把整面墙掠过去

// 线性插值标量 / 点，供 animateViewTo 在起止值之间过渡。
qreal lerp(qreal a, qreal b, qreal t) { return a + (b - a) * t; }
QPointF lerp(const QPointF &a, const QPointF &b, qreal t)
{
    return QPointF(lerp(a.x(), b.x(), t), lerp(a.y(), b.y(), t));
}
} // namespace

// 构造相机：保存 view 指针，配置 16ms 精确定时器并连到惯性回调 onGlideTick。
WallCameraController::WallCameraController(QGraphicsView *view, QObject *parent)
    : QObject(parent)
    , m_view(view)
{
    m_glideTimer.setInterval(16);
    m_glideTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_glideTimer, &QTimer::timeout, this, &WallCameraController::onGlideTick);
}

WallCameraController::~WallCameraController() = default;

// 当前缩放倍率：直接取 view 变换矩阵的 m11（水平缩放因子）；无 view 返回 1。
qreal WallCameraController::zoom() const
{
    return m_view ? m_view->transform().m11() : 1.0;
}

// 相机中心：把视口矩形中心映射回场景坐标，得到"玻璃中心正对世界的哪一点"。
QPointF WallCameraController::center() const
{
    if (!m_view || !m_view->viewport())
        return QPointF();
    return m_view->mapToScene(m_view->viewport()->rect().center());
}

// 可见场景矩形：把视口矩形四角映射回场景求包围盒；
// marginFactor>0 时按宽高比例向四周扩张，供场景裁剪时多留一圈缓冲。
QRectF WallCameraController::visibleSceneRect(qreal marginFactor) const
{
    if (!m_view || !m_view->viewport())
        return QRectF();

    const QRectF base = m_view->mapToScene(m_view->viewport()->rect()).boundingRect();
    if (qFuzzyIsNull(marginFactor))
        return base;
    const qreal mx = base.width() * marginFactor;
    const qreal my = base.height() * marginFactor;
    return base.adjusted(-mx, -my, mx, my);
}

// 返回视口尺寸（设备像素）；无 view 返回空 QSize。
QSize WallCameraController::viewportSize() const
{
    return (m_view && m_view->viewport()) ? m_view->viewport()->size() : QSize();
}

// 场景坐标 -> 视口坐标（mapFromScene）。
QPointF WallCameraController::sceneToViewport(const QPointF &scenePos) const
{
    return m_view ? m_view->mapFromScene(scenePos) : QPointF();
}

// 视口坐标 -> 场景坐标（mapToScene）。
QPointF WallCameraController::viewportToScene(const QPointF &viewportPos) const
{
    return m_view ? m_view->mapToScene(viewportPos.toPoint()) : QPointF();
}

// ---------------------------------------------------------------------------
// Translation primitive
// QGraphicsView::translate() moves the rendered scene content; the sign is
// verified by the calibration probe in CameraProbe (see README). All camera
// motion funnels through here so there is exactly one place to get it right.
// ---------------------------------------------------------------------------
// 唯一平移原语：把场景内容平移 sceneDelta（QGraphicsView::translate，
// 语义为使 center() 变为 center()-sceneDelta）。所有相机移动都汇经此处，
// 保证符号约定只需在一处校准。
void WallCameraController::translateContent(const QPointF &sceneDelta)
{
    if (sceneDelta.isNull() || !m_view)
        return;
    m_view->translate(sceneDelta.x(), sceneDelta.y());
}

// 真实拖动 / 惯性入口：把视口像素位移 delta 除以 zoom 换成场景位移，
// 经 translateContent 让内容跟随光标，然后回卷周期并通知 viewChanged。
// 除以 zoom 保证在任意缩放下拖动 1 像素光标，内容都跟 1 像素。
void WallCameraController::panByPixels(const QPointF &delta)
{
    if (delta.isNull())
        return;
    const qreal z = qMax(0.01, zoom());
    translateContent(delta / z);   // content follows the cursor
    wrapToPeriod();
    notifyChanged();
}

// 程序化定位：把当前中心搬到 sceneCenter（平移差 = 当前中心 - 目标中心），
// 随后回卷并通知。
void WallCameraController::setCenter(const QPointF &sceneCenter)
{
    const QPointF delta = center() - sceneCenter;
    translateContent(delta);
    wrapToPeriod();
    notifyChanged();
}

// 返回视口中心像素坐标（宽/2, 高/2），供缩放锚点与动画居中计算。
QPointF WallCameraController::viewportCenterPx() const
{
    if (!m_view || !m_view->viewport())
        return QPointF();
    const QRect vp = m_view->viewport()->rect();
    return QPointF(vp.width() / 2.0, vp.height() / 2.0);
}

// ---------------------------------------------------------------------------
// 缩放原语
// QGraphicsView::scale() 会按内部滚动偏移重新锚定场景，所以这里显式重放锚点：
// 先记录锚点对应的场景坐标，缩放后用 centerOn() 粗定位，再用 translateContent()
// 做亚像素修正，从而保证 viewportAnchor 下的场景点在缩放前后位置不变。
// ---------------------------------------------------------------------------
// 把缩放设为 newZoom（钳制到 [minZoom,maxZoom]）并保持 viewportAnchor 不动。
void WallCameraController::setZoomKeepAnchor(qreal newZoom, const QPointF &viewportAnchor)
{
    if (!m_view)
        return;

    const qreal current = zoom();
    newZoom = qBound(m_minZoom, newZoom, m_maxZoom);
    if (current <= 0.0 || qAbs(newZoom - current) < 1e-6)
        return;

    const QPointF anchorScene = m_view->mapToScene(viewportAnchor.toPoint());

    m_view->scale(newZoom / current, newZoom / current);

    const QPointF vc = viewportCenterPx();
    const QPointF targetCenter = anchorScene - (viewportAnchor - vc) / newZoom;
    m_view->centerOn(targetCenter);
    translateContent(center() - targetCenter);
}

// 以 viewportAnchor 为锚点，把当前 zoom 乘以 factor 倍（滚轮即时缩放），
// 钳制到缩放范围；变化足够大时才执行缩放、回卷并通知。
void WallCameraController::zoomAt(qreal factor, const QPointF &viewportAnchor)
{
    if (!m_view || factor <= 0.0)
        return;
    const qreal target = qBound(m_minZoom, zoom() * factor, m_maxZoom);
    if (qAbs(target - zoom()) < 1e-6)
        return;

    setZoomKeepAnchor(target, viewportAnchor);
    wrapToPeriod();
    notifyChanged();
}

// 240ms OutCubic 平滑缩放到 targetZoom，锚点不动；每帧经 setZoomKeepAnchor +
// wrapToPeriod + notifyChanged 更新，动画结束清理 m_anim（避免并发动画打架）。
void WallCameraController::animateZoomTo(qreal targetZoom, const QPointF &viewportAnchor)
{
    const qreal from = zoom();
    const qreal to   = qBound(m_minZoom, targetZoom, m_maxZoom);
    if (qAbs(to - from) < 1e-4)
        return;

    if (m_anim) {
        m_anim->stop();
        m_anim->deleteLater();
        m_anim = nullptr;
    }

    auto *anim = new QVariantAnimation(this);
    m_anim = anim;
    anim->setStartValue(from);
    anim->setEndValue(to);
    anim->setDuration(240);
    anim->setEasingCurve(QEasingCurve::OutCubic);

    connect(anim, &QVariantAnimation::valueChanged, this, [this, viewportAnchor](const QVariant &v) {
        const qreal wanted = v.toReal();
        if (qAbs(wanted - zoom()) < 1e-5)
            return;
        setZoomKeepAnchor(wanted, viewportAnchor);
        wrapToPeriod();
        notifyChanged();
    });

    connect(anim, &QVariantAnimation::finished, this, [this]() {
        if (m_anim) {
            m_anim->deleteLater();
            m_anim = nullptr;
        }
    });
    anim->start();
}

// 按整数档位缩放：倍率 = 1.22^steps，以视口中心为锚点平滑过渡（工具栏 +/- 用）。
void WallCameraController::zoomToStep(int steps)
{
    const qreal factor = qPow(1.22, steps);
    animateZoomTo(zoom() * factor, m_view->viewport()->rect().center());
}

// 460ms InOutCubic 动画：把中心从 fromCenter 插值到 sceneCenter、缩放从 fromZoom
// 插值到 targetZoom；每帧先按视口中心锚定缩放，再平移到插值中心，最后回卷通知。
void WallCameraController::animateViewTo(const QPointF &sceneCenter, qreal targetZoom)
{
    const QPointF fromCenter = center();
    const qreal   fromZoom   = zoom();
    const QPointF toCenter   = sceneCenter;
    const qreal   toZoom     = qBound(m_minZoom, targetZoom, m_maxZoom);

    if (m_anim) {
        m_anim->stop();
        m_anim->deleteLater();
        m_anim = nullptr;
    }

    auto *anim = new QVariantAnimation(this);
    m_anim = anim;
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setDuration(460);
    anim->setEasingCurve(QEasingCurve::InOutCubic);

    connect(anim, &QVariantAnimation::valueChanged, this,
            [this, fromCenter, fromZoom, toCenter, toZoom](const QVariant &v) {
        const qreal t = v.toReal();
        const QPointF target = lerp(fromCenter, toCenter, t);
        const qreal   z      = lerp(fromZoom, toZoom, t);

        setZoomKeepAnchor(z, viewportCenterPx());
        translateContent(center() - target);
        wrapToPeriod();
        notifyChanged();
    });

    connect(anim, &QVariantAnimation::finished, this, [this]() {
        if (m_anim) {
            m_anim->deleteLater();
            m_anim = nullptr;
        }
    });
    anim->start();
}

// ---------------------------------------------------------------------------
// 惯性滑行（松手后按指数衰减速度继续平移）
// ---------------------------------------------------------------------------
// 设置阻尼系数，钳制到 [0.6, 12.0]（越大停得越快）。
void WallCameraController::setFriction(qreal friction)
{
    m_friction = qBound(0.6, friction, 12.0);
}

// 投掷起手：设置初速度（钳制到 ±kMaxGlideVelocity）；速度太小则直接停滑，
// 否则重启惯性计时器并发 glidingChanged(true)。
void WallCameraController::setVelocity(const QPointF &pixelsPerSecond)
{
    m_velocity = QPointF(qBound(-kMaxGlideVelocity, pixelsPerSecond.x(), kMaxGlideVelocity),
                         qBound(-kMaxGlideVelocity, pixelsPerSecond.y(), kMaxGlideVelocity));
    if (m_velocity.manhattanLength() < 18.0) {
        stopGlide();
        return;
    }
    if (!m_glideTimer.isActive()) {
        m_glideClock.restart();
        m_glideTimer.start();
        emit glidingChanged(true);
    }
}

// 停止惯性：停定时器、清零速度并发 glidingChanged(false)；已停止则直接返回。
void WallCameraController::stopGlide()
{
    if (!m_glideTimer.isActive())
        return;
    m_glideTimer.stop();
    m_velocity = QPointF();
    emit glidingChanged(false);
}

// 惯性每帧回调：用真实经过时间 dt 平移 velocity*dt，再按 exp(-friction*dt)
// 做帧率无关的指数衰减；速度低于阈值或疑似卡住时收尾停滑。dt 上限 0.05s 防止长卡顿积分爆炸。
void WallCameraController::onGlideTick()
{
    if (!m_glideClock.isValid()) {
        m_glideClock.restart();
        return;
    }

    const qint64 elapsedNs = m_glideClock.nsecsElapsed();
    m_glideClock.restart();
    qreal dt = elapsedNs / 1.0e9;
    if (dt <= 0.0)
        dt = 0.016;
    dt = qMin(dt, 0.05);           // never integrate huge hitches

    const QPointF before = center();
    panByPixels(m_velocity * dt);
    const QPointF travelled = center() - before;

    // Exponential decay, frame-rate independent.
    const qreal decay = qExp(-m_friction * dt);
    m_velocity *= decay;

    if (m_velocity.manhattanLength() < 14.0) {
        stopGlide();
        return;
    }
    // Stuck against the bounds -> let it die.
    if (travelled.manhattanLength() < 0.02 && m_velocity.manhattanLength() > 40.0) {
        m_velocity *= 0.5;
        if (m_velocity.manhattanLength() < 60.0)
            stopGlide();
    }
}

// ---------------------------------------------------------------------------
// 兼容旧接口：仅保存边界并触发一次回卷/通知，不再用于钳制相机（无限画布无边界）。
void WallCameraController::setSceneBounds(const QRectF &bounds)
{
    m_bounds = bounds;
    wrapToPeriod();
    notifyChanged();
}

// 设置平铺周期与原点：相机与场景必须共用同一组值。
// 通道合拢动画会随周期缩短而用新周期调用本方法，保持回卷判定与场景平铺严格一致。
void WallCameraController::setPeriod(const QSizeF &period, const QPointF &origin)
{
    m_period = period;
    m_periodOrigin = origin;
    wrapToPeriod();
    notifyChanged();
}

// 相机中心按平铺周期取模回卷，而不是被钳制在边界上。
// translateContent(d) 会让 center() 变为 center() - d，所以要把中心
// 拉回 [origin, origin+period) 时平移 k*period 即可。
// 场景按同一周期平铺了完全相同的副本，平移整数个周期后画面逐像素一致，
// 因此用户不会察觉到这次跳变，可以一直往任意方向翻阅下去。
// 无限循环的核心：把相机中心按周期取模回卷到 [origin, origin+period)。
// 因 translateContent(d) 使 center() 变为 center()-d，故平移 k*period 即可把
// 中心拉回基准周期；场景按同一周期平铺了完全相同的副本，平移整数个周期后画面
// 逐像素一致，用户察觉不到跳变，可一直往任意方向翻阅。回卷后发 wrapped() 让
// 场景同帧重建副本防空洞。
void WallCameraController::wrapToPeriod()
{
    if (!m_view || m_period.isEmpty())
        return;
    const qreal pw = m_period.width();
    const qreal ph = m_period.height();
    if (pw <= 1.0 || ph <= 1.0)
        return;

    const QPointF c = center();
    const qreal kx = std::floor((c.x() - m_periodOrigin.x()) / pw);
    const qreal ky = std::floor((c.y() - m_periodOrigin.y()) / ph);
    if (qFuzzyIsNull(kx) && qFuzzyIsNull(ky))
        return;

    translateContent(QPointF(kx * pw, ky * ph));
    emit wrapped();
}

// 统一发出 viewChanged() 信号，通知所有相机消费者（场景、工具栏、顶部栏毛玻璃）刷新。
void WallCameraController::notifyChanged()
{
    emit viewChanged();
}

} // namespace wall
