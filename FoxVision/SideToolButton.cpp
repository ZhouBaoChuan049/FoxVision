#include "SideToolButton.h"

#include <QPainter>
#include <QFontMetrics>
#include <QVariantAnimation>
#include <QEasingCurve>
#include <QMouseEvent>
#include <QEnterEvent>
#include <QSizePolicy>
#include <QtMath>

namespace {
constexpr int   kHoverAnimMs = 180;   // Operate 模式：150~250ms 的状态过渡
constexpr qreal kBaseStroke  = 1.5;

// 中性色板：默认浅灰，悬停/选中提到近白；强调色由调用方注入。
const QColor kIdleColor   = QColor(0xB8, 0xBA, 0xC0);
const QColor kActiveColor = QColor(0xF2, 0xF3, 0xF5);
} // namespace

SideToolButton::SideToolButton(ToolbarIcon icon, const QString &text, Style style,
                               QWidget *parent, bool checkable)
    : QAbstractButton(parent)
    , m_icon(icon)
    , m_text(text)
    , m_style(style)
{
    setCheckable(checkable);
    // TabFocus：键盘可到达（operate 准则要求 focus 可见），焦点环在 paintEvent 绘制。
    setFocusPolicy(Qt::TabFocus);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_OpaquePaintEvent, false);
    setAutoFillBackground(false);
    // 窄胶囊：横纵都锁定 sizeHint，不随工具栏宽度拉伸；由布局负责水平居中。
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    m_hoverAnim = new QVariantAnimation(this);
    m_hoverAnim->setDuration(kHoverAnimMs);
    m_hoverAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_hoverAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_hover = v.toReal();
        update();
    });
}

void SideToolButton::setHoverProgress(qreal value)
{
    m_hover = value;
    update();
}

void SideToolButton::animateHover(qreal target)
{
    m_hoverAnim->stop();
    m_hoverAnim->setStartValue(m_hover);
    m_hoverAnim->setEndValue(target);
    m_hoverAnim->start();
}

void SideToolButton::enterEvent(QEnterEvent *event)
{
    QAbstractButton::enterEvent(event);
    animateHover(1.0);
}

void SideToolButton::leaveEvent(QEvent *event)
{
    QAbstractButton::leaveEvent(event);
    animateHover(0.0);
}

void SideToolButton::mousePressEvent(QMouseEvent *event)
{
    // QAbstractButton 会设置 down 状态；这里只拦下默认行为，让自绘支付按下反馈。
    QAbstractButton::mousePressEvent(event);
}

void SideToolButton::mouseReleaseEvent(QMouseEvent *event)
{
    QAbstractButton::mouseReleaseEvent(event);
}

QSize SideToolButton::sizeHint() const
{
    // 参考图：窄胶囊，宽度只比旋转后文字的字高略宽，不铺满工具栏。
    // 文字整体顺时针旋转 90° 后，竖向长度 = 未旋转时的文字宽度，
    // 所以高度按文字实际宽度来定，而不是按字符个数。
    // 方形圆角按钮：宽度须明显大于 2×圆角(20px)，才有足够直边呈现方块感，
    // 否则会看起来像胶囊。60px = 两侧各 20px 圆角 + 中间 20px 直边。
    constexpr int kTextPillWidth = 44;
    constexpr int kIconPillWidth = 44;
    switch (m_style) {
    case Style::Icon:
        return QSize(44, 44);
    case Style::VerticalText:
    case Style::IconVerticalText: {
        QFont font;
        font.setPixelSize(13);
        font.setWeight(QFont::Bold);
        const int textLen = QFontMetrics(font).horizontalAdvance(m_text);
        const bool withIcon = (m_style == Style::IconVerticalText);
        const int extra = withIcon ? 34 : 18;
        return QSize(withIcon ? kIconPillWidth : kTextPillWidth,
                     qBound(58, textLen + extra, 150));
    }
    }
    return QSize(44, 44);
}

void SideToolButton::drawVerticalText(QPainter &painter, const QRectF &rect, const QColor &color)
{
    if (m_text.isEmpty())
        return;

    // 整个单词作为一行文字顺时针旋转 90°：字母也跟着躺倒，从上往下读。
    // 旋转后文字的竖向长度 = 未旋转时的横向宽度，字号按可用高度自适应。
    const qreal availH = rect.height() - 8.0;
    QFont font = painter.font();
    int px = 13;
    font.setPixelSize(px);
    font.setWeight(QFont::Bold);   // 参考图：加粗竖排文字
    QFontMetrics fm(font);
    while (px > 8 && fm.horizontalAdvance(m_text) > availH) {
        --px;
        font.setPixelSize(px);
        fm = QFontMetrics(font);
    }
    painter.setFont(font);
    painter.setPen(color);

    const qreal textW = fm.horizontalAdvance(m_text);
    const qreal textH = fm.height();

    painter.save();
    painter.translate(rect.center());
    painter.rotate(90.0);   // 顺时针 90°
    // 旋转后 x 轴朝下、y 轴朝左；用对称矩形让整行文字落在按钮中心。
    painter.drawText(QRectF(-textW / 2.0, -textH / 2.0, textW, textH),
                     Qt::AlignCenter, m_text);
    painter.restore();
}

void SideToolButton::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    const bool checked = isCheckable() && isChecked();
    const bool down = isDown();

    // 状态背景：用一个偏冷的中性灰半透明填充，而不是纯白——
    // 纯白低 alpha 在深色面板上会显出一圈亮白边（用户反馈的 hover 白边）。
    // hover 很轻、selected 加深一档、pressed 再重一点，均无描边。
    qreal bgAlpha = 0.0;
    if (m_hover > 0.0)
        bgAlpha += 10.0 * m_hover;
    if (checked)
        bgAlpha += 38.0;   // 选中 pill 在深色底上要清晰可辨
    if (down)
        bgAlpha += 8.0;
    if (bgAlpha > 0.5) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(150, 153, 160, qMin(72, qRound(bgAlpha))));
        painter.drawRoundedRect(r, m_radius, m_radius);
    }

    // Creator 的选中态在胶囊内叠一层极淡的青绿，形成绿色强调但不喧宾夺主。
    if (checked && m_accent.isValid()) {
        QColor tint = m_accent;
        tint.setAlpha(26);
        painter.setPen(Qt::NoPen);
        painter.setBrush(tint);
        painter.drawRoundedRect(r, m_radius, m_radius);
    }

    // 键盘焦点环：淡青蓝细环，内缩留出间隙，深色底上可见但不刺眼。
    if (hasFocus()) {
        painter.setPen(QPen(QColor(140, 180, 235, 100), 1.3));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(rect()).adjusted(1.6, 1.6, -1.6, -1.6),
                                m_radius + 1.5, m_radius + 1.5);
    }

    // 前景色：强调色优先（Creator 恒为青绿），否则中性灰 → 近白。
    QColor fg = kIdleColor;
    if (m_accent.isValid()) {
        fg = m_accent;
    } else {
        const qreal lift = qMax(m_hover, checked ? 1.0 : 0.0);
        fg.setRed(qRound(kIdleColor.red() + (kActiveColor.red() - kIdleColor.red()) * lift));
        fg.setGreen(qRound(kIdleColor.green() + (kActiveColor.green() - kIdleColor.green()) * lift));
        fg.setBlue(qRound(kIdleColor.blue() + (kActiveColor.blue() - kIdleColor.blue()) * lift));
    }

    switch (m_style) {
    case Style::Icon: {
        QRectF iconRect = r.adjusted(10, 10, -10, -10);
        toolbar_icons::draw(painter, m_icon, iconRect, fg, kBaseStroke);
        break;
    }
    case Style::VerticalText:
        drawVerticalText(painter, r, fg);
        break;
    case Style::IconVerticalText: {
        const qreal iconH = 22.0;
        QRectF iconRect(r.center().x() - iconH / 2.0, r.top() + 7.0, iconH, iconH);
        toolbar_icons::draw(painter, m_icon, iconRect, fg, kBaseStroke);
        QRectF textRect(r.left(), r.top() + iconH + 8.0, r.width(), r.height() - iconH - 12.0);
        drawVerticalText(painter, textRect, fg);
        break;
    }
    }
}
