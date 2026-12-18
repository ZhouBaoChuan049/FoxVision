#include "SideUserBadge.h"

#include <QPainter>
#include <QPainterPath>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QEnterEvent>
#include <QtMath>

namespace {
constexpr qreal kAvatarDiameter = 56.0;
constexpr int   kNamePixelSize  = 12;
} // namespace

SideUserBadge::SideUserBadge(QWidget *parent)
    : QAbstractButton(parent)
{
    setFocusPolicy(Qt::TabFocus);   // 键盘可达，焦点环在 paintEvent 绘制
    setCursor(Qt::PointingHandCursor);
    setAutoFillBackground(false);
    m_name = QStringLiteral("User");
}

void SideUserBadge::setName(const QString &name)
{
    m_name = name;
    update();
}

void SideUserBadge::setAvatar(const QPixmap &avatar)
{
    m_avatar = avatar;
    update();
}

QSize SideUserBadge::sizeHint() const
{
    // 头像 6px 上边距 + 直径 + 6px 间隙 + 22px 名称行 + 余量，避免名称下半部被裁掉。
    return QSize(120, qRound(kAvatarDiameter) + 6 + 6 + 22 + 8);
}

void SideUserBadge::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const qreal cx = width() / 2.0;
    const qreal cy = 6.0 + kAvatarDiameter / 2.0;
    const QRectF avatarRect(cx - kAvatarDiameter / 2.0, cy - kAvatarDiameter / 2.0,
                            kAvatarDiameter, kAvatarDiameter);

    // 圆形裁剪路径：头像与内圈都被裁在这个圆里。
    QPainterPath clip;
    clip.addEllipse(avatarRect.adjusted(2, 2, -2, -2));
    painter.save();
    painter.setClipPath(clip);

    if (!m_avatar.isNull()) {
        // 等比铺满（cover）后居中裁剪，不变形。
        const QPixmap scaled = m_avatar.scaled(
            avatarRect.size().toSize(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        const QRectF src = QRectF(QPointF(0, 0), scaled.size());
        QRectF srcCentered = src;
        const qreal targetAspect = avatarRect.width() / avatarRect.height();
        const qreal sourceAspect = qreal(scaled.width()) / qreal(scaled.height());
        if (sourceAspect > targetAspect) {
            const qreal w = scaled.height() * targetAspect;
            srcCentered.moveLeft((scaled.width() - w) / 2.0);
            srcCentered.setWidth(w);
        } else {
            const qreal h = scaled.width() / targetAspect;
            srcCentered.moveTop((scaled.height() - h) / 2.0);
            srcCentered.setHeight(h);
        }
        painter.drawPixmap(avatarRect.adjusted(2, 2, -2, -2), scaled, srcCentered);
    } else {
        // 占位：柔和的深色渐层圆底，不引入彩色装饰。
        QRadialGradient grad(cx, cy, kAvatarDiameter / 2.0);
        grad.setColorAt(0.0, QColor(0x5A, 0x5E, 0x66));
        grad.setColorAt(1.0, QColor(0x35, 0x38, 0x3D));
        painter.setPen(Qt::NoPen);
        painter.setBrush(grad);
        painter.drawEllipse(avatarRect.adjusted(2, 2, -2, -2));
        // 极简人形剪影（线性，非 Unicode 字形）
        painter.setPen(QPen(QColor(220, 222, 226, 170), 1.6, Qt::SolidLine, Qt::RoundCap));
        painter.setBrush(Qt::NoBrush);
        const qreal headR = 6.5;
        painter.drawEllipse(QPointF(cx, cy - 5.0), headR, headR);
        QPainterPath shoulders;
        shoulders.moveTo(cx - 13, cy + 16);
        shoulders.arcTo(QRectF(cx - 13, cy + 3, 26, 26), 180, -180);
        painter.drawPath(shoulders);
    }
    painter.restore();

    // 精致环形边框：外圈深色描边 + 内圈浅色细环。
    painter.setPen(QPen(QColor(0, 0, 0, 90), 2.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(avatarRect.adjusted(1, 1, -1, -1));
    painter.setPen(QPen(QColor(230, 232, 236, 110), 0.8));
    painter.drawEllipse(avatarRect.adjusted(3.5, 3.5, -3.5, -3.5));

    // 用户名：加粗、居中，位于头像下方（字重与导航按钮统一为 Bold）。
    QFont font = painter.font();
    font.setPixelSize(kNamePixelSize);
    font.setWeight(QFont::Bold);
    painter.setFont(font);
    painter.setPen(QColor(0xE4, 0xE6, 0xEA));
    const QRectF nameRect(rect().left(), cy + kAvatarDiameter / 2.0 + 6.0,
                          rect().width(), 22.0);
    painter.drawText(nameRect, Qt::AlignHCenter | Qt::AlignVCenter, m_name);

    // 键盘焦点环：围绕头像的淡青蓝细环，与按钮的焦点语言一致。
    if (hasFocus()) {
        painter.setPen(QPen(QColor(140, 180, 235, 100), 1.3));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(avatarRect.adjusted(-2.5, -2.5, 2.5, 2.5));
    }
}
