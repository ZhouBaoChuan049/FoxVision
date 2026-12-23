#include "videoinfo/VideoInfoWidgets.h"

#include "ui/Theme.h"

#include <QButtonGroup>
#include <QEnterEvent>
#include <QFontMetrics>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QResizeEvent>
#include <QVariantAnimation>
#include <QtMath>

namespace wall {
namespace {

const QColor kInk(0xF2, 0xF2, 0xF4);
const QColor kInkSoft(0xD4, 0xD6, 0xDE);
const QColor kInkMuted(0xAC, 0xB0, 0xBC);
const QColor kHairline(0xFF, 0xFF, 0xFF, 30);
const QColor kBadgeFill(0x4A, 0x5B, 0x78);
const QColor kBadgeInk(0xE2, 0xEA, 0xF7);

// 正方形卡片在 widget 内的留白：必须覆盖旋转外接框的膨胀
// （正方形边长 × (cos6°+sin6°≈1.099)）+ 软阴影的偏移，否则倾斜后
// 四角会被 widget 边界裁掉，形成标注里说的「缺角」。
qreal cardInset(qreal widgetSide)
{
    return qMax(30.0, widgetSide * 0.095);
}

void drawChevron(QPainter &p, const QPointF &c, qreal size, const QColor &color)
{
    QPainterPath path;
    path.moveTo(c.x() + size * 0.35, c.y() - size);
    path.lineTo(c.x() - size * 0.35, c.y());
    path.lineTo(c.x() + size * 0.35, c.y() + size);
    p.setPen(QPen(color, 2.1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPath(path);
}

QRectF coverSourceRect(const QSize &source, const QSizeF &target)
{
    QRectF src(QPointF(0, 0), QSizeF(source));
    if (source.isEmpty() || target.isEmpty())
        return src;
    const qreal sourceAspect = qreal(source.width()) / source.height();
    const qreal targetAspect = target.width() / target.height();
    if (sourceAspect > targetAspect) {
        const qreal w = source.height() * targetAspect;
        src.moveLeft((source.width() - w) / 2.0);
        src.setWidth(w);
    } else {
        const qreal h = source.width() / targetAspect;
        src.moveTop((source.height() - h) / 2.0);
        src.setHeight(h);
    }
    return src;
}

} // namespace

// ---------------------------------------------------------------------------
VideoBackButton::VideoBackButton(QWidget *parent)
    : QAbstractButton(parent)
{
    setFixedSize(46, 46);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setAttribute(Qt::WA_Hover, true);
    setToolTip(QStringLiteral("返回画布"));
}

void VideoBackButton::setFade(qreal value)
{
    const qreal v = qBound(0.0, value, 1.0);
    if (qFuzzyCompare(m_fade, v))
        return;
    m_fade = v;
    setEnabled(v > 0.5);
    update();
}

void VideoBackButton::setHovered(bool hovered)
{
    if (m_hovered == hovered)
        return;
    m_hovered = hovered;
    update();
}

void VideoBackButton::paintEvent(QPaintEvent *)
{
    if (m_fade <= 0.001)
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setOpacity(m_fade);

    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x0C, 0x0D, 0x10, m_hovered || isDown() ? 235 : 205));
    p.drawEllipse(r);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255, m_hovered ? 46 : 28), 1.0));
    p.drawEllipse(r.adjusted(0.5, 0.5, -0.5, -0.5));

    drawChevron(p, r.center(), 6.2,
                QColor(0xE8, 0xE9, 0xEE, m_hovered ? 245 : 205));

    if (hasFocus()) {
        p.setPen(QPen(QColor(0xA9, 0x9B, 0xC9, 200), 1.4));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(r.adjusted(-2, -2, 2, 2));
    }
}

void VideoBackButton::enterEvent(QEnterEvent *e)
{
    m_hovered = true;
    update();
    QAbstractButton::enterEvent(e);
}

void VideoBackButton::leaveEvent(QEvent *e)
{
    m_hovered = false;
    update();
    QAbstractButton::leaveEvent(e);
}

// ---------------------------------------------------------------------------
VideoActionButton::VideoActionButton(Glyph glyph, const QString &text, QWidget *parent)
    : QAbstractButton(parent)
    , m_glyph(glyph)
    , m_text(text)
{
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setAttribute(Qt::WA_Hover, true);
    const int w = m_text.isEmpty() ? 34 : (36 + QFontMetrics(ThemeManager::uiFont(12))
                                                 .horizontalAdvance(m_text) + 14);
    m_visualSize = QSizeF(w, 30);
    // 控件留一圈 padding：内部绘制会绕中心旋转，padding 保证倾斜内容不被裁切。
    constexpr int kPad = 9;
    setFixedSize(qRound(m_visualSize.width()) + 2 * kPad,
                 qRound(m_visualSize.height()) + 2 * kPad);
    setToolTip(m_text.isEmpty() ? QStringLiteral("播放") : m_text);
}

void VideoActionButton::setTilt(qreal degrees)
{
    if (qFuzzyCompare(m_tilt, degrees))
        return;
    m_tilt = degrees;
    update();
}

QSizeF VideoActionButton::visualSize() const
{
    return m_visualSize;
}

QRectF VideoActionButton::visualRect() const
{
    return QRectF((width() - m_visualSize.width()) / 2.0,
                  (height() - m_visualSize.height()) / 2.0,
                  m_visualSize.width(), m_visualSize.height());
}

void VideoActionButton::paintVisual(QPainter &p, const QRectF &r) const
{
    if (m_hovered || isDown()) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, isDown() ? 32 : 20));
        p.drawRoundedRect(r, 6, 6);
    }

    const QColor ink(0xF0, 0xF1, 0xF4, m_hovered ? 250 : 220);
    const qreal cy = r.center().y();
    if (m_glyph == Glyph::Play) {
        QPainterPath tri;
        tri.moveTo(r.left() + 9, cy - 7);
        tri.lineTo(r.left() + 9, cy + 7);
        tri.lineTo(r.left() + 21, cy);
        tri.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawPath(tri);
    } else {
        p.setPen(QPen(ink, 1.8, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(r.left() + 10, cy), QPointF(r.left() + 20, cy));
        p.drawLine(QPointF(r.left() + 15, cy - 5), QPointF(r.left() + 15, cy + 5));
    }

    if (!m_text.isEmpty()) {
        p.setFont(ThemeManager::uiFont(12, QFont::DemiBold));
        p.setPen(ink);
        p.drawText(QRectF(r.left() + 30, r.top(), r.width() - 34, r.height()),
                   Qt::AlignLeft | Qt::AlignVCenter, m_text);
    }

    if (hasFocus()) {
        p.setPen(QPen(QColor(0xA9, 0x9B, 0xC9, 190), 1.3));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(r, 6, 6);
    }
}

void VideoActionButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r = visualRect();
    // 与卡片标题同一旋转角：按钮视觉与标题文字保持平行。
    p.save();
    p.translate(r.center());
    p.rotate(m_tilt);
    p.translate(-r.center());
    paintVisual(p, r.adjusted(0.5, 0.5, -0.5, -0.5));
    p.restore();
}

void VideoActionButton::enterEvent(QEnterEvent *e)
{
    m_hovered = true;
    update();
    QAbstractButton::enterEvent(e);
}

void VideoActionButton::leaveEvent(QEvent *e)
{
    m_hovered = false;
    update();
    QAbstractButton::leaveEvent(e);
}

// ---------------------------------------------------------------------------
VideoCoverCard::VideoCoverCard(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_OpaquePaintEvent, false);
    setMouseTracking(true);   // 长标题的滑动窗口靠真实鼠标移动触发
    m_play = new VideoActionButton(VideoActionButton::Glyph::Play, QString(), this);
    m_queue = new VideoActionButton(VideoActionButton::Glyph::AddToQueue,
                                    QStringLiteral("加入队列"), this);
    connect(m_play, &QAbstractButton::clicked, this, &VideoCoverCard::playRequested);
    connect(m_queue, &QAbstractButton::clicked, this, &VideoCoverCard::queueRequested);

    // 滑动窗口：0 → 1 → 0 的键值让文字自己左右摆动，InOutSine 让两端
    // 自然减速；整段时长按溢出像素和很慢的速度算，短标题永不启动。
    m_marqueeAnim = new QVariantAnimation(this);
    m_marqueeAnim->setKeyValueAt(0.0, 0.0);
    m_marqueeAnim->setKeyValueAt(0.5, 1.0);
    m_marqueeAnim->setKeyValueAt(1.0, 0.0);
    m_marqueeAnim->setEasingCurve(QEasingCurve::InOutSine);
    m_marqueeAnim->setLoopCount(-1);
    connect(m_marqueeAnim, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &v) {
                m_marqueeOffset = -m_marqueeOverflow * v.toReal();
                update();
            });

    m_marqueeReturn = new QVariantAnimation(this);
    m_marqueeReturn->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_marqueeReturn, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &v) {
                m_marqueeOffset = v.toReal();
                update();
            });
}

QRectF VideoCoverCard::cardBox() const
{
    const qreal inset = cardInset(qMin(qreal(width()), qreal(height())));
    return QRectF(rect()).adjusted(inset, inset, -inset, -inset);
}

void VideoCoverCard::setTilt(qreal degrees)
{
    if (qFuzzyCompare(m_tilt, degrees))
        return;
    m_tilt = degrees;
    // 按钮与卡片标题同角度，视觉上保持平行。
    m_play->setTilt(degrees);
    m_queue->setTilt(degrees);
    layoutActions();
    update();
}

QPointF VideoCoverCard::rotateAroundCenter(const QPointF &p) const
{
    const QPointF c = QRectF(rect()).center();
    const qreal rad = qDegreesToRadians(m_tilt);
    const qreal dx = p.x() - c.x();
    const qreal dy = p.y() - c.y();
    return QPointF(c.x() + dx * qCos(rad) - dy * qSin(rad),
                   c.y() + dx * qSin(rad) + dy * qCos(rad));
}

QPointF VideoCoverCard::unrotateAroundCenter(const QPointF &p) const
{
    const QPointF c = QRectF(rect()).center();
    const qreal rad = qDegreesToRadians(-m_tilt);
    const qreal dx = p.x() - c.x();
    const qreal dy = p.y() - c.y();
    return QPointF(c.x() + dx * qCos(rad) - dy * qSin(rad),
                   c.y() + dx * qSin(rad) + dy * qCos(rad));
}

QRectF VideoCoverCard::titleWindow() const
{
    const QRectF box = cardBox();
    const qreal s = qBound(0.75, box.width() / 390.0, 1.3);
    return QRectF(box.left() + 26 * s, box.bottom() - 152 * s,
                  box.width() - 44 * s, 42 * s);
}

void VideoCoverCard::layoutActions()
{
    if (!m_play || !m_queue)
        return;
    const QRectF box = cardBox();
    const qreal s = qBound(0.75, box.width() / 390.0, 1.3);
    const qreal baseline = box.bottom() - 40 * s;
    const qreal startX = box.left() + 26 * s;
    const qreal pw = m_play->visualSize().width();
    const qreal qw = m_queue->visualSize().width();
    // 局部坐标里两个视觉矩形的中心，再经与卡片相同的旋转变换落到 widget 坐标。
    const QPointF playCenter = rotateAroundCenter(QPointF(startX + pw / 2.0, baseline));
    const QPointF queueCenter = rotateAroundCenter(
        QPointF(startX + pw + 10 * s + qw / 2.0, baseline));
    m_play->move(qRound(playCenter.x() - m_play->width() / 2.0),
                 qRound(playCenter.y() - m_play->height() / 2.0));
    m_queue->move(qRound(queueCenter.x() - m_queue->width() / 2.0),
                  qRound(queueCenter.y() - m_queue->height() / 2.0));
}

void VideoCoverCard::configureMarquee()
{
    const QRectF box = cardBox();
    const qreal s = qBound(0.75, box.width() / 390.0, 1.3);
    const QFontMetrics fm(ThemeManager::uiFont(qRound(30 * s), QFont::Bold, -0.02 * s));
    const qreal overflow = qMax(0.0, fm.horizontalAdvance(m_data.title)
                                        - titleWindow().width() + 2.0);
    // 抓图、布局抖动、以及「大卡进入动画最后一帧」带来的亚像素级 resize
    // 都不应打断用户正在 hover 的慢速摆动。只有标题或窗口宽度真正变化
    // （溢出量差 > 2px）才重新配置并归位。
    if (m_marqueeConfigured && qAbs(overflow - m_marqueeOverflow) < 2.0)
        return;
    m_marqueeConfigured = true;
    m_marqueeOverflow = overflow;
    if (m_marqueeOverflow > 0.5) {
        // 「注意！要慢！」：约 16 逻辑像素/秒，单程 3.2s 起，往返 6.4s 起。
        const int oneWay = qBound(3200, qRound(m_marqueeOverflow / 16.0 * 1000.0), 9000);
        m_marqueeAnim->setDuration(oneWay * 2);
    }
    // 用户正 hover 着标题窗口时，几何变化（进入动画尾帧、抓图、窗口缩放）
    // 只更新溢出量与时长，不打断已经在跑的摆动。
    if (m_marqueeHovered)
        return;
    m_marqueeAnim->stop();
    m_marqueeReturn->stop();
    m_marqueeOffset = 0.0;
    update();
}

void VideoCoverCard::setMarqueeHovered(bool hovered)
{
    if (m_marqueeHovered == hovered)
        return;
    m_marqueeHovered = hovered;
    if (hovered && m_marqueeOverflow > 0.5) {
        m_marqueeReturn->stop();
        m_marqueeAnim->start();
    } else {
        m_marqueeAnim->stop();
        // 离开时不瞬间跳回，用一小段缓动让文字滑回开头，保持「和谐」。
        if (qAbs(m_marqueeOffset) > 0.5) {
            m_marqueeReturn->stop();
            m_marqueeReturn->setDuration(420);
            m_marqueeReturn->setStartValue(m_marqueeOffset);
            m_marqueeReturn->setEndValue(0.0);
            m_marqueeReturn->start();
        } else {
            m_marqueeOffset = 0.0;
            update();
        }
    }
}

qreal VideoCoverCard::actionTilt() const
{
    return m_play ? m_play->tilt() : 0.0;
}

bool VideoCoverCard::marqueeAvailable() const
{
    return m_marqueeOverflow > 0.5;
}

qreal VideoCoverCard::marqueeOffset() const
{
    return m_marqueeOffset;
}

int VideoCoverCard::marqueeDuration() const
{
    return m_marqueeAnim ? m_marqueeAnim->duration() : 0;
}

bool VideoCoverCard::marqueeHovered() const
{
    return m_marqueeHovered;
}

qreal VideoCoverCard::marqueeOverflow() const
{
    return m_marqueeOverflow;
}

bool VideoCoverCard::marqueeRunning() const
{
    return m_marqueeAnim && m_marqueeAnim->state() == QAbstractAnimation::Running;
}

QPointF VideoCoverCard::titleHoverPoint() const
{
    return rotateAroundCenter(titleWindow().center());
}

void VideoCoverCard::setContent(const VideoInfoData &data, const QPixmap &cover)
{
    m_data = data;
    m_cover = cover;
    // 换了内容，旧摆动必须彻底停掉再重新测量。
    m_marqueeAnim->stop();
    m_marqueeReturn->stop();
    m_marqueeHovered = false;
    m_marqueeOffset = 0.0;
    m_marqueeConfigured = false;
    layoutActions();
    configureMarquee();
    update();
}

void VideoCoverCard::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    layoutActions();
    configureMarquee();
}

void VideoCoverCard::mouseMoveEvent(QMouseEvent *event)
{
    // 把 widget 坐标逆旋转回卡片局部坐标，判断鼠标是否落在标题滑动窗口内。
    const QPointF local = unrotateAroundCenter(event->position());
    setMarqueeHovered(m_marqueeOverflow > 0.5 && titleWindow().contains(local));
    event->accept();
}

void VideoCoverCard::leaveEvent(QEvent *event)
{
    setMarqueeHovered(false);
    QWidget::leaveEvent(event);
}

void VideoCoverCard::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const QRectF box = cardBox();
    p.save();
    p.translate(box.center());
    p.rotate(m_tilt);
    p.translate(-box.center());

    // 带偏移的软阴影：向外逐层淡出，而不是零偏移的彩色光晕。
    // 用户标注「这边和这边添加的阴影非常值得点赞」，保留形态，
    // 只把最大扩张与偏移略微收进留白内，避免阴影本身被裁。
    for (int i = 8; i >= 1; --i) {
        const qreal t = qreal(i) / 8.0;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, qRound(38 * (1.0 - t) * (1.0 - t))));
        p.drawRoundedRect(box.adjusted(-i * 0.9 + 4, -i * 0.9 + 7,
                                       i * 0.9 + 4, i * 0.9 + 7), 3, 3);
    }

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x0A, 0x0A, 0x0C));
    p.drawRect(box);

    if (!m_cover.isNull()) {
        p.save();
        p.setClipRect(box);
        p.drawPixmap(box, m_cover, coverSourceRect(m_cover.size(), box.size()));
        p.restore();
    }

    // 底部 scrim：让标题与按钮在任意封面上都保持可读。
    QLinearGradient grad(box.left(), box.bottom() - box.height() * 0.46,
                         box.left(), box.bottom());
    grad.setColorAt(0.0, QColor(0, 0, 0, 0));
    grad.setColorAt(1.0, QColor(0, 0, 0, 205));
    p.setPen(Qt::NoPen);
    p.setBrush(grad);
    p.drawRect(box);

    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255, 46), 1.0));
    p.drawRect(box.adjusted(0.5, 0.5, -0.5, -0.5));

    // 卡片原有的名称与作者信息（参考图标注「保留原有的名称和作者信息」）。
    // 标题只在「过长」时启用滑动窗口：短标题走原来的绘制路径，完全不变。
    const qreal s = qBound(0.75, box.width() / 390.0, 1.3);
    const QRectF window = titleWindow();
    p.setFont(ThemeManager::uiFont(qRound(30 * s), QFont::Bold, -0.02 * s));
    p.setPen(kInk);
    if (m_marqueeOverflow > 0.5) {
        p.save();
        p.setClipRect(window);
        const qreal textW = QFontMetrics(p.font()).horizontalAdvance(m_data.title) + 2.0;
        p.drawText(QRectF(window.left() + m_marqueeOffset, window.top(),
                          textW, window.height()),
                   Qt::AlignLeft | Qt::AlignVCenter, m_data.title);
        p.restore();
    } else {
        p.drawText(window, Qt::AlignLeft | Qt::AlignVCenter, m_data.title);
    }
    p.setFont(ThemeManager::uiFont(qRound(12 * s)));
    p.setPen(kInkSoft);
    const QRectF authorLine(window.left(), window.bottom(), window.width(), 22 * s);
    QString authorText = QStringLiteral("%1 · %2 · %3").arg(
        m_data.artist, m_data.title, m_data.metas.value(1).value);
    // 长标题时作者行也拼了标题，必须省略掉超出窗口的部分，否则会溢出到卡片外。
    // 短标题走原样绘制，完全不变。
    if (m_marqueeOverflow > 0.5)
        authorText = QFontMetrics(p.font()).elidedText(
            authorText, Qt::ElideRight, qRound(authorLine.width()));
    p.drawText(authorLine, Qt::AlignLeft | Qt::AlignVCenter, authorText);
    p.restore();
}

// ---------------------------------------------------------------------------
VideoTabButton::VideoTabButton(const QString &text, QWidget *parent)
    : QAbstractButton(parent)
{
    setText(text);
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setFixedHeight(30);
    setAttribute(Qt::WA_Hover, true);
}

void VideoTabButton::setReveal(qreal value)
{
    const qreal v = qBound(0.0, value, 1.0);
    if (qFuzzyCompare(m_reveal, v))
        return;
    m_reveal = v;
    update();
}

void VideoTabButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setOpacity(m_reveal);
    p.setFont(ThemeManager::uiFont(13, isChecked() ? QFont::DemiBold : QFont::Normal));
    p.setPen(isChecked() ? kInk : kInkSoft);
    p.drawText(QRectF(rect()).adjusted(0, 0, 0, -4), Qt::AlignCenter, text());

    if (isChecked()) {
        p.setPen(Qt::NoPen);
        p.setBrush(kInk);
        const qreal w = qMin(qreal(width()) - 8, 56.0);
        p.drawRoundedRect(QRectF((width() - w) / 2.0, height() - 3.0, w, 2.0), 1, 1);
    } else if (hasFocus()) {
        p.setPen(QPen(QColor(0xA9, 0x9B, 0xC9, 180), 1.2));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 4, 4);
    }
}

// ---------------------------------------------------------------------------
VideoInfoPanel::VideoInfoPanel(QWidget *parent)
    : QWidget(parent)
{
    m_videoTab = new VideoTabButton(QStringLiteral("视频资料"), this);
    m_audioTab = new VideoTabButton(QStringLiteral("音频资料"), this);
    m_videoTab->setChecked(true);
    auto *group = new QButtonGroup(this);
    group->setExclusive(true);
    group->addButton(m_videoTab);
    group->addButton(m_audioTab);
    connect(m_videoTab, &QAbstractButton::clicked, this, [this]() { update(); });
    connect(m_audioTab, &QAbstractButton::clicked, this, [this]() { update(); });
}

bool VideoInfoPanel::audioTabSelected() const
{
    return m_audioTab && m_audioTab->isChecked();
}

void VideoInfoPanel::setReveal(qreal value)
{
    const qreal v = qBound(0.0, value, 1.0);
    if (qFuzzyCompare(m_reveal, v))
        return;
    m_reveal = v;
    m_videoTab->setReveal(v);
    m_audioTab->setReveal(v);
    update();
}

void VideoInfoPanel::setContent(const VideoInfoData &data)
{
    m_data = data;
    update();
}

void VideoInfoPanel::layoutTabs()
{
    if (!m_videoTab || !m_audioTab)
        return;
    const int w = 76;
    m_audioTab->setGeometry(width() - w, 0, w, 30);
    m_videoTab->setGeometry(width() - w * 2 - 12, 0, w, 30);
    m_videoTab->raise();
    m_audioTab->raise();
}

void VideoInfoPanel::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    layoutTabs();
}

QString VideoInfoPanel::bodyText() const
{
    if (audioTabSelected()) {
        return QStringLiteral(
            "音频轨沿用母带直出的立体声混音，没有额外的响度压缩。"
            "时长 %1，由 %2 完成最终校对；切换回「视频资料」可查看画面相关信息。")
            .arg(m_data.metas.value(1).value, m_data.metas.value(7).value);
    }
    return m_data.intro;
}

void VideoInfoPanel::drawMetaCell(QPainter *painter, const QRectF &cell,
                                 const VideoInfoMeta &meta,
                                 int labelSize, int valueSize) const
{
    painter->setFont(ThemeManager::uiFont(labelSize, QFont::DemiBold, 0.06));
    painter->setPen(kInkMuted);
    painter->drawText(QRectF(cell.left(), cell.top(), cell.width(), labelSize + 6),
                      Qt::AlignLeft | Qt::AlignVCenter, meta.label);
    painter->setFont(ThemeManager::uiFont(valueSize));
    painter->setPen(kInk);
    painter->drawText(QRectF(cell.left(), cell.top() + labelSize + 8,
                             cell.width(), valueSize + 8),
                      Qt::AlignLeft | Qt::AlignVCenter, meta.value);
}

void VideoInfoPanel::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setOpacity(m_reveal);
    p.translate(0, (1.0 - m_reveal) * 14.0);

    const qreal W = width();
    const qreal s = qBound(0.78, W / 540.0, 1.24);
    const int titleSize = qRound(34 * s);
    const int artistSize = qRound(15 * s);
    const int labelSize = qRound(11 * s);
    const int valueSize = qRound(15 * s);
    const int introTitleSize = qRound(14 * s);
    const int bodySize = qRound(13 * s);

    qreal y = 44 * s;

    // 卡片编号：参考图里 ALBUM 017 的小胶囊，这里换成卡片自身编号。
    p.setFont(ThemeManager::uiFont(qRound(10 * s), QFont::DemiBold, 0.08));
    const qreal badgeW = QFontMetrics(p.font()).horizontalAdvance(m_data.code) + 18 * s;
    const QRectF badge(0, y, badgeW, 20 * s);
    p.setPen(Qt::NoPen);
    p.setBrush(kBadgeFill);
    p.drawRoundedRect(badge, 3 * s, 3 * s);
    p.setPen(kBadgeInk);
    p.drawText(badge, Qt::AlignCenter, m_data.code);
    y += 20 * s + 12 * s;

    // 名称
    p.setFont(ThemeManager::uiFont(titleSize, QFont::Bold, -0.02));
    p.setPen(kInk);
    p.drawText(QRectF(0, y, W, titleSize + 12 * s),
               Qt::AlignLeft | Qt::AlignVCenter, m_data.title);
    y += titleSize + 12 * s;

    // 作者
    p.setFont(ThemeManager::uiFont(artistSize));
    p.setPen(kInkSoft);
    p.drawText(QRectF(0, y, W, artistSize + 8 * s),
               Qt::AlignLeft | Qt::AlignVCenter, m_data.artist);
    y += artistSize + 8 * s + 16 * s;

    auto hairline = [&p, W](qreal at) {
        p.setPen(QPen(kHairline, 1.0));
        p.drawLine(QPointF(0, at), QPointF(W, at));
    };
    hairline(y);
    y += 16 * s;

    // 双列 4 行元信息网格：UI 排列沿用参考图，内容换成 8 项视频业务字段。
    const qreal cellH = 56 * s;
    const qreal colW = (W - 20 * s) / 2.0;
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 2; ++col) {
            const int index = row * 2 + col;
            if (index >= m_data.metas.size())
                continue;
            const QRectF cell(col * (colW + 20 * s), y + row * cellH,
                              colW, cellH);
            drawMetaCell(&p, cell, m_data.metas.at(index), labelSize, valueSize);
        }
    }
    y += 4 * cellH + 8 * s;
    hairline(y);
    y += 20 * s;

    // 介绍标题：视频 → 视频介绍，歌曲 → 歌曲介绍。
    p.setFont(ThemeManager::uiFont(introTitleSize, QFont::DemiBold));
    p.setPen(kInk);
    p.setBrush(kInk);
    p.drawRect(QRectF(0, y + 2 * s, 2 * s, introTitleSize * 0.9));
    p.drawText(QRectF(12 * s, y, W - 12 * s, introTitleSize + 8 * s),
               Qt::AlignLeft | Qt::AlignVCenter,
               audioTabSelected() ? QStringLiteral("音频资料") : m_data.introTitle);
    y += introTitleSize + 12 * s;

    // 正文：自动换行，行距靠 QFontMetrics 计算，避免溢出面板。
    p.setFont(ThemeManager::uiFont(bodySize));
    p.setPen(kInkSoft);
    p.drawText(QRectF(0, y, W, qMax(0.0, height() - y)),
               Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, bodyText());
}

} // namespace wall
