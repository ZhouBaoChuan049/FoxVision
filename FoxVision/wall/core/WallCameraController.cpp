#include "core/WallCameraController.h"

#include <QGraphicsView>
#include <QVariantAnimation>
#include <QtMath>
#include <cmath>

namespace wall {

namespace {
constexpr qreal kMaxGlideVelocity = 3000.0; // px/s，避免一次甩动把整面墙掠过去

qreal lerp(qreal a, qreal b, qreal t) { return a + (b - a) * t; }
QPointF lerp(const QPointF &a, const QPointF &b, qreal t)
{
    return QPointF(lerp(a.x(), b.x(), t), lerp(a.y(), b.y(), t));
}
} // namespace

WallCameraController::WallCameraController(QGraphicsView *view, QObject *parent)
    : QObject(parent)
    , m_view(view)
{
    m_glideTimer.setInterval(16);
    m_glideTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_glideTimer, &QTimer::timeout, this, &WallCameraController::onGlideTick);
}

WallCameraController::~WallCameraController() = default;

qreal WallCameraController::zoom() const
{
    return m_view ? m_view->transform().m11() : 1.0;
}

QPointF WallCameraController::center() const
{
    if (!m_view || !m_view->viewport())
        return QPointF();
    return m_view->mapToScene(m_view->viewport()->rect().center());
}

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

QSize WallCameraController::viewportSize() const
{
    return (m_view && m_view->viewport()) ? m_view->viewport()->size() : QSize();
}

QPointF WallCameraController::sceneToViewport(const QPointF &scenePos) const
{
    return m_view ? m_view->mapFromScene(scenePos) : QPointF();
}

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
void WallCameraController::translateContent(const QPointF &sceneDelta)
{
    if (sceneDelta.isNull() || !m_view)
        return;
    m_view->translate(sceneDelta.x(), sceneDelta.y());
}

void WallCameraController::panByPixels(const QPointF &delta)
{
    if (delta.isNull())
        return;
    const qreal z = qMax(0.01, zoom());
    translateContent(delta / z);   // content follows the cursor
    wrapToPeriod();
    notifyChanged();
}

void WallCameraController::setCenter(const QPointF &sceneCenter)
{
    const QPointF delta = center() - sceneCenter;
    translateContent(delta);
    wrapToPeriod();
    notifyChanged();
}

QPointF WallCameraController::viewportCenterPx() const
{
    if (!m_view || !m_view->viewport())
        return QPointF();
    const QRect vp = m_view->viewport()->rect();
    return QPointF(vp.width() / 2.0, vp.height() / 2.0);
}

// ---------------------------------------------------------------------------
// Zoom primitive
// QGraphicsView::scale() re-anchors the scene by the internal scroll offsets,
// so we re-place the anchor explicitly: coarse centring via centerOn(), then a
// sub-pixel correction through the translation primitive.
// ---------------------------------------------------------------------------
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

void WallCameraController::zoomToStep(int steps)
{
    const qreal factor = qPow(1.22, steps);
    animateZoomTo(zoom() * factor, m_view->viewport()->rect().center());
}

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
// Inertia
// ---------------------------------------------------------------------------
void WallCameraController::setFriction(qreal friction)
{
    m_friction = qBound(0.6, friction, 12.0);
}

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

void WallCameraController::stopGlide()
{
    if (!m_glideTimer.isActive())
        return;
    m_glideTimer.stop();
    m_velocity = QPointF();
    emit glidingChanged(false);
}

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
void WallCameraController::setSceneBounds(const QRectF &bounds)
{
    m_bounds = bounds;
    wrapToPeriod();
    notifyChanged();
}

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

void WallCameraController::notifyChanged()
{
    emit viewChanged();
}

} // namespace wall
