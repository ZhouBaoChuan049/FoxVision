#include "player/PlayerControls.h"

#include "wall/ui/Theme.h"

#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>

namespace {

inline qreal clamp01(qreal v) { return qBound(0.0, v, 1.0); }

// 胶囊控制条配色（用户附图 + Folia ProgressBar.tsx）。
const QColor kCapsuleBg(0x0C, 0x15, 0x22, 236);
const QColor kCapsuleBgRight(0x28, 0x26, 0x22, 232);   // 附图右侧略带暖灰
const QColor kCapsuleBorder(0xFF, 0xFF, 0xFF, 24);
const QColor kPlayCircle(0xFF, 0xFF, 0xFF);
const QColor kPlayGlyph(0x0B, 0x0E, 0x14);
const QColor kTimeText(0x9A, 0xA4, 0xB6);
const QColor kTrackBg(0xFF, 0xFF, 0xFF, 34);
const QColor kTrackFill(0xF2, 0xF4, 0xF8);
const QColor kIconStroke(0x9A, 0xA4, 0xB6, 210);

QString formatTime(qint64 ms)
{
    const int totalSec = qMax(0, int(ms / 1000));
    return QStringLiteral("%1:%2")
        .arg(totalSec / 60, 2, 10, QLatin1Char('0'))
        .arg(totalSec % 60, 2, 10, QLatin1Char('0'));
}

// 矢量绘制「随机播放」图标（两条交叉箭头），不使用 Unicode 字形。
void drawShuffleGlyph(QPainter &p, const QPointF &c)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(kIconStroke, 1.5);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    const qreal s = 8.0;
    // 上支：左下 → 右上
    p.drawLine(QPointF(c.x() - s, c.y() - s * 0.7), QPointF(c.x() + s * 0.3, c.y() - s * 0.7));
    p.drawLine(QPointF(c.x() - s, c.y() + s * 0.7), QPointF(c.x() + s * 0.3, c.y() + s * 0.7));
    p.drawLine(QPointF(c.x() - s, c.y() - s * 0.7), QPointF(c.x() + s, c.y() + s * 0.7));
    p.drawLine(QPointF(c.x() - s, c.y() + s * 0.7), QPointF(c.x() + s, c.y() - s * 0.7));
    // 右上、右下箭头尖
    p.drawLine(QPointF(c.x() + s - 4, c.y() - s * 0.7), QPointF(c.x() + s, c.y() - s * 0.7));
    p.drawLine(QPointF(c.x() + s, c.y() - s * 0.7 - 4), QPointF(c.x() + s, c.y() - s * 0.7));
    p.drawLine(QPointF(c.x() + s - 4, c.y() + s * 0.7), QPointF(c.x() + s, c.y() + s * 0.7));
    p.drawLine(QPointF(c.x() + s, c.y() + s * 0.7 - 4), QPointF(c.x() + s, c.y() + s * 0.7));
    p.restore();
}

// 矢量绘制「播放列表」图标（三条横线 + 左侧小圆点），不使用 Unicode 字形。
void drawListGlyph(QPainter &p, const QPointF &c)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(kIconStroke, 1.5);
    pen.setCapStyle(Qt::RoundCap);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    const qreal s = 8.0;
    for (int i = -1; i <= 1; ++i) {
        const qreal y = c.y() + i * 5.5;
        p.drawEllipse(QPointF(c.x() - s, y), 1.2, 1.2);
        p.drawLine(QPointF(c.x() - s + 4.0, y), QPointF(c.x() + s, y));
    }
    p.restore();
}

// 矢量绘制「喇叭」图标，不使用 Unicode 字形。
void drawSpeakerGlyph(QPainter &p, const QPointF &c, qreal volume)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(kIconStroke, 1.5);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    // 喇叭本体（梯形 + 短竖）
    QPainterPath body;
    body.moveTo(c.x() - 8, c.y() - 3);
    body.lineTo(c.x() - 4, c.y() - 3);
    body.lineTo(c.x() + 1, c.y() - 7);
    body.lineTo(c.x() + 1, c.y() + 7);
    body.lineTo(c.x() - 4, c.y() + 3);
    body.lineTo(c.x() - 8, c.y() + 3);
    body.closeSubpath();
    p.drawPath(body);
    if (volume > 0.01) {
        p.drawArc(QRectF(c.x() + 2, c.y() - 4.5, 7, 9), -55 * 16, 110 * 16);
    }
    if (volume > 0.5) {
        p.drawArc(QRectF(c.x() + 3.5, c.y() - 7, 11, 14), -55 * 16, 110 * 16);
    }
    p.restore();
}

} // namespace

// ===========================================================================
// PlayerPlayPauseButton
// ===========================================================================

PlayerPlayPauseButton::PlayerPlayPauseButton(QWidget *parent)
    : QAbstractButton(parent)
{
    setObjectName(QStringLiteral("PlayerPlayPauseButton"));
    setToolTip(QStringLiteral("播放/暂停"));
    setAttribute(Qt::WA_TranslucentBackground, true);
    setFixedSize(54, 54);
    setCursor(Qt::PointingHandCursor);
}

void PlayerPlayPauseButton::setPlaying(bool playing)
{
    if (m_playing == playing)
        return;
    m_playing = playing;
    setToolTip(playing ? QStringLiteral("暂停") : QStringLiteral("播放"));
    update();
}

void PlayerPlayPauseButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(kPlayCircle);
    p.drawEllipse(QRectF(1, 1, width() - 2, height() - 2));

    const QPointF c(width() / 2.0, height() / 2.0);
    p.setBrush(kPlayGlyph);
    if (m_playing) {
        // 暂停：两条圆角竖条，矢量矩形。
        const qreal bw = 4.6, bh = 17.0, gap = 5.0;
        p.drawRoundedRect(QRectF(c.x() - gap / 2 - bw, c.y() - bh / 2, bw, bh), 1.2, 1.2);
        p.drawRoundedRect(QRectF(c.x() + gap / 2, c.y() - bh / 2, bw, bh), 1.2, 1.2);
    } else {
        // 播放：向右的圆角三角形，QPainterPath 矢量。
        QPainterPath tri;
        tri.moveTo(c.x() - 6.0, c.y() - 9.5);
        tri.lineTo(c.x() + 10.5, c.y());
        tri.lineTo(c.x() - 6.0, c.y() + 9.5);
        tri.closeSubpath();
        p.drawPath(tri);
    }
}

// ===========================================================================
// PlayerTransportBar
// ===========================================================================

PlayerTransportBar::PlayerTransportBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("PlayerTransportBar"));
    setAttribute(Qt::WA_TranslucentBackground, true);
    m_playPauseBtn = new PlayerPlayPauseButton(this);
    connect(m_playPauseBtn, &QAbstractButton::clicked,
            this, &PlayerTransportBar::playPauseClicked);
    hide();
}

void PlayerTransportBar::setReveal(qreal value)
{
    const qreal v = clamp01(value);
    if (qFuzzyCompare(m_reveal, v))
        return;
    m_reveal = v;
    if (v <= 0.001) {
        hide();
    } else {
        if (!isVisible()) {
            show();
            raise();
        }
    }
    update();
}

void PlayerTransportBar::syncGeometryBar(const QSize &contentSize)
{
    // 只占据胶囊自身矩形（不铺满整页），避免透明区抢占鼠标事件。
    const qreal w = qBound(520.0, contentSize.width() * 0.86, 1280.0);
    const qreal h = 76.0;
    const qreal x = (contentSize.width() - w) / 2.0;
    const qreal y = contentSize.height() - 40.0 - h;
    setGeometry(int(x), int(y), int(w), int(h));
    m_playPauseBtn->move(12, int((h - m_playPauseBtn->height()) / 2));
}

void PlayerTransportBar::setPositionMs(qint64 pos)
{
    if (m_positionMs == pos)
        return;
    m_positionMs = pos;
    update();
}

void PlayerTransportBar::setDurationMs(qint64 dur)
{
    if (m_durationMs == dur)
        return;
    m_durationMs = dur;
    update();
}

void PlayerTransportBar::setPlaying(bool playing)
{
    m_playPauseBtn->setPlaying(playing);
}

bool PlayerTransportBar::isPlaying() const
{
    return m_playPauseBtn->isPlaying();
}

QRectF PlayerTransportBar::capsuleRect() const
{
    return QRectF(0, 0, width(), height());
}

void PlayerTransportBar::paintEvent(QPaintEvent *)
{
    if (m_reveal <= 0.001)
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setOpacity(m_reveal);

    const QRectF cap = capsuleRect();
    // 深墨蓝 → 右侧暖灰的细微渐变，贴用户附图的暗胶囊质感。
    QLinearGradient grad(cap.left(), cap.top(), cap.right(), cap.top());
    grad.setColorAt(0.0, kCapsuleBg);
    grad.setColorAt(1.0, kCapsuleBgRight);
    p.setPen(QPen(kCapsuleBorder, 1.0));
    p.setBrush(grad);
    p.drawRoundedRect(cap, cap.height() / 2.0, cap.height() / 2.0);

    const QFont timeFont = wall::ThemeManager::monoFont(12, QFont::DemiBold);
    const QFontMetricsF fm(timeFont);
    p.setFont(timeFont);
    p.setPen(kTimeText);

    const qreal btnRight = cap.left() + 12 + m_playPauseBtn->width();
    const qreal curX = btnRight + 20.0;
    const qreal iconZone = 92.0;   // 右侧随机/列表图标预留宽度
    const qreal durW = fm.horizontalAdvance(formatTime(m_durationMs));
    const qreal curW = fm.horizontalAdvance(formatTime(m_positionMs));
    const qreal gap = 14.0;
    const qreal trackL = curX + curW + gap;
    const qreal trackR = cap.right() - iconZone - gap - durW;
    const qreal trackW = qMax(10.0, trackR - trackL);
    const qreal trackH = 6.0;
    const qreal cy = cap.top() + cap.height() / 2.0;
    const qreal trackY = cy - trackH / 2.0;
    const qreal textY = cy + fm.height() * 0.34;

    p.drawText(QPointF(curX, textY), formatTime(m_positionMs));
    p.drawText(QPointF(cap.right() - iconZone - durW, textY),
               formatTime(m_durationMs));

    p.setPen(Qt::NoPen);
    p.setBrush(kTrackBg);
    p.drawRoundedRect(QRectF(trackL, trackY, trackW, trackH), trackH / 2.0, trackH / 2.0);

    const qreal ratio = m_durationMs > 0
                      ? clamp01(qreal(m_positionMs) / qreal(m_durationMs)) : 0.0;
    if (ratio > 0.0001) {
        p.setBrush(kTrackFill);
        p.drawRoundedRect(QRectF(trackL, trackY, qMax(trackH, trackW * ratio), trackH),
                          trackH / 2.0, trackH / 2.0);
    }

    drawShuffleGlyph(p, QPointF(cap.right() - 60.0, cy));
    drawListGlyph(p, QPointF(cap.right() - 28.0, cy));
}

// ===========================================================================
// PlayerVolumeControl
// ===========================================================================

PlayerVolumeControl::PlayerVolumeControl(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("PlayerVolumeControl"));
    setAttribute(Qt::WA_TranslucentBackground, true);
    hide();
}

void PlayerVolumeControl::setReveal(qreal value)
{
    const qreal v = clamp01(value);
    if (qFuzzyCompare(m_reveal, v))
        return;
    m_reveal = v;
    if (v <= 0.001) {
        hide();
    } else {
        if (!isVisible()) {
            show();
            raise();
        }
    }
    update();
}

void PlayerVolumeControl::syncGeometryBar(const QSize &contentSize)
{
    const qreal w = 176.0, h = 48.0;
    const qreal x = contentSize.width() - 34.0 - w;
    const qreal y = contentSize.height() - 130.0 - h;
    setGeometry(int(x), int(y), int(w), int(h));
}

void PlayerVolumeControl::setVolume(qreal v)
{
    const qreal nv = clamp01(v);
    if (qFuzzyCompare(m_volume, nv))
        return;
    m_volume = nv;
    update();
}

QRectF PlayerVolumeControl::capsuleRect() const
{
    return QRectF(0, 0, width(), height());
}

QRectF PlayerVolumeControl::trackRect() const
{
    const QRectF cap = capsuleRect();
    return QRectF(cap.left() + 46.0, cap.top() + cap.height() / 2.0 - 3.0,
                  cap.width() - 46.0 - 20.0, 6.0);
}

void PlayerVolumeControl::applyFromX(qreal x)
{
    const QRectF tr = trackRect();
    setVolume((x - tr.left()) / qMax(1.0, tr.width()));
    emit volumeChanged(m_volume);
}

void PlayerVolumeControl::mousePressEvent(QMouseEvent *event)
{
    const QPointF pos = event->pos();
    if (capsuleRect().contains(pos)) {
        m_dragging = true;
        applyFromX(pos.x());
        event->accept();
    } else {
        event->ignore();
    }
}

void PlayerVolumeControl::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging) {
        applyFromX(event->pos().x());
        event->accept();
    } else {
        event->ignore();
    }
}

void PlayerVolumeControl::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_dragging) {
        m_dragging = false;
        event->accept();
    } else {
        event->ignore();
    }
}

void PlayerVolumeControl::paintEvent(QPaintEvent *)
{
    if (m_reveal <= 0.001)
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setOpacity(m_reveal);

    const QRectF cap = capsuleRect();
    p.setPen(QPen(kCapsuleBorder, 1.0));
    p.setBrush(kCapsuleBg);
    p.drawRoundedRect(cap, cap.height() / 2.0, cap.height() / 2.0);

    drawSpeakerGlyph(p, QPointF(cap.left() + 26.0, cap.top() + cap.height() / 2.0), m_volume);

    const QRectF tr = trackRect();
    p.setPen(Qt::NoPen);
    p.setBrush(kTrackBg);
    p.drawRoundedRect(tr, tr.height() / 2.0, tr.height() / 2.0);
    if (m_volume > 0.0001) {
        p.setBrush(kTrackFill);
        p.drawRoundedRect(QRectF(tr.left(), tr.top(), qMax(tr.height(), tr.width() * m_volume), tr.height()),
                          tr.height() / 2.0, tr.height() / 2.0);
    }
    const qreal dotX = tr.left() + tr.width() * m_volume;
    p.setBrush(kPlayCircle);
    p.drawEllipse(QPointF(dotX, tr.center().y()), 6.0, 6.0);
}
