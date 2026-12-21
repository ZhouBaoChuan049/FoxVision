#include "LoginWidgets.h"

#include "ui/Theme.h"

#include <QEnterEvent>
#include <QEvent>
#include <QFontMetrics>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPen>
#include <QRegularExpressionValidator>
#include <QVariantAnimation>
#include <QHBoxLayout>

namespace {

const QColor kFieldBase   (0x33, 0x30, 0x34);
const QColor kFieldHover  (0x3A, 0x37, 0x3C);
const QColor kFieldFocus  (0xA9, 0x9B, 0xC9);   // 参考标注 #232032 的淡紫焦点反馈
const QColor kFieldError  (0xE8, 0x89, 0x7F);
const QColor kTextPrimary (0xF1, 0xF1, 0xF4);
const QColor kTextMuted   (0x8E, 0x8A, 0x92);
const QColor kIconColor   (0xC7, 0xC4, 0xCC);

// 线性锁形图标：仅在未提供 QRC 图标时使用，保持与 ToolbarIcons 一致的线性语言。
void drawLockIcon(QPainter &p, const QRectF &box)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(kIconColor, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    const qreal s = qMin(box.width(), box.height()) / 20.0;
    p.translate(box.center());
    p.scale(s, s);
    // 锁梁
    QPainterPath shackle;
    shackle.moveTo(-5.0, -1.0);
    shackle.arcTo(QRectF(-5.0, -8.5, 10.0, 10.0), 180, -180);
    p.drawPath(shackle);
    // 锁体（微圆角矩形）
    p.drawRoundedRect(QRectF(-8.0, -1.0, 16.0, 11.0), 1.8, 1.8);
    p.restore();
}

} // namespace

// ---------------------------------------------------------------------------
// LoginActionButton
// ---------------------------------------------------------------------------
LoginActionButton::LoginActionButton(Kind kind, QWidget *parent)
    : QAbstractButton(parent)
    , m_kind(kind)
{
    setFocusPolicy(kind == Kind::Clear ? Qt::NoFocus : Qt::TabFocus);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover, true);
    if (kind == Kind::Text)
        setText(QStringLiteral("获取验证码"));
    if (kind == Kind::None) {
        setVisible(false);
        setFixedSize(0, 0);
    }
}

QSize LoginActionButton::sizeHint() const
{
    if (m_kind == Kind::Text) {
        QFont f = wall::ThemeManager::uiFont(12, QFont::DemiBold);
        return QSize(QFontMetrics(f).horizontalAdvance(text()) + 14, 26);
    }
    return QSize(m_kind == Kind::Eye ? 26 : 20, 20);
}

void LoginActionButton::setEyeVisible(bool visible)
{
    if (m_eyeVisible != visible) {
        m_eyeVisible = visible;
        update();
    }
}

void LoginActionButton::enterEvent(QEnterEvent *event)
{
    m_hovered = true;
    update();
    QAbstractButton::enterEvent(event);
}

void LoginActionButton::leaveEvent(QEvent *event)
{
    m_hovered = false;
    update();
    QAbstractButton::leaveEvent(event);
}

void LoginActionButton::paintEvent(QPaintEvent *)
{
    if (m_kind == Kind::None)
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    const bool enabled = isEnabled();

    if (m_kind == Kind::Text) {
        QColor c = enabled ? (m_hovered ? kTextPrimary : QColor(0xD2, 0xCF, 0xD6))
                           : QColor(0x74, 0x70, 0x78);
        p.setFont(wall::ThemeManager::uiFont(12, QFont::DemiBold));
        p.setPen(c);
        p.drawText(r, Qt::AlignCenter, text());
    } else if (m_kind == Kind::Clear) {
        if (m_hovered && enabled) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 255, 255, 26));
            p.drawEllipse(r.adjusted(1, 1, -1, -1));
        }
        p.setPen(QPen(QColor(0xC4, 0xC1, 0xC9, enabled ? 210 : 110),
                      1.4, Qt::SolidLine, Qt::RoundCap));
        const QPointF c = r.center();
        p.drawLine(c + QPointF(-3.2, -3.2), c + QPointF(3.2, 3.2));
        p.drawLine(c + QPointF(3.2, -3.2), c + QPointF(-3.2, 3.2));
    } else { // Eye
        p.setPen(QPen(QColor(0xC4, 0xC1, 0xC9, enabled ? (m_hovered ? 235 : 175) : 100),
                      1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        const QPointF c = r.center();
        QPainterPath lid;
        lid.moveTo(c.x() - 8.0, c.y());
        lid.quadTo(c.x(), c.y() - 6.0, c.x() + 8.0, c.y());
        lid.quadTo(c.x(), c.y() + 6.0, c.x() - 8.0, c.y());
        p.drawPath(lid);
        p.drawEllipse(c, 2.8, 2.8);
        if (!m_eyeVisible) {
            p.setPen(QPen(QColor(0xC4, 0xC1, 0xC9, enabled ? 210 : 100), 1.4,
                          Qt::SolidLine, Qt::RoundCap));
            p.drawLine(c + QPointF(-8.5, 7.5), c + QPointF(8.5, -7.5));
        }
    }

    if (hasFocus() && m_kind != Kind::Clear) {
        p.setPen(QPen(QColor(kFieldFocus.red(), kFieldFocus.green(), kFieldFocus.blue(), 140), 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(r.adjusted(1, 1, -1, -1), 4, 4);
    }
}

// ---------------------------------------------------------------------------
// LoginField
// ---------------------------------------------------------------------------
LoginField::LoginField(const QString &iconPath, const QString &placeholder,
                       LoginActionButton::Kind action, QWidget *parent)
    : QWidget(parent)
{
    setFixedHeight(LoginMetrics::FieldHeight);
    setFocusPolicy(Qt::NoFocus);
    setAttribute(Qt::WA_Hover, true);

    if (!iconPath.isEmpty()) {
        QPixmap pm(iconPath);
        if (!pm.isNull())
            m_icon = pm;
    } else {
        m_lockIcon = true;
    }

    m_edit = new QLineEdit(this);
    m_edit->setFrame(false);
    m_edit->setPlaceholderText(placeholder);
    m_edit->setAttribute(Qt::WA_TranslucentBackground, true);
    m_edit->setStyleSheet(QStringLiteral("QLineEdit { background: transparent; border: none; padding: 0; }"));
    QPalette pal = m_edit->palette();
    pal.setColor(QPalette::Text, kTextPrimary);
    pal.setColor(QPalette::PlaceholderText, kTextMuted);
    m_edit->setPalette(pal);
    m_edit->setFont(wall::ThemeManager::uiFont(13));
    m_edit->installEventFilter(this);

    m_action = new LoginActionButton(action, this);
    if (action == LoginActionButton::Kind::Clear || action == LoginActionButton::Kind::None)
        m_action->hide();

    auto *lay = new QHBoxLayout(this);
    lay->setContentsMargins(LoginMetrics::FieldIconMargin + LoginMetrics::IconBox + 10,
                            0, 10, 0);
    lay->setSpacing(8);
    lay->addWidget(m_edit, 1);
    lay->addWidget(m_action, 0, Qt::AlignVCenter);

    connect(m_edit, &QLineEdit::textChanged, this, [this](const QString &t) {
        if (m_error)
            setError(false);          // 用户开始修正时立即撤掉错误态
        if (m_action && m_action->kind() == LoginActionButton::Kind::Clear)
            m_action->setVisible(!t.isEmpty());
        emit textChanged(t);
    });
    connect(m_edit, &QLineEdit::returnPressed, this, &LoginField::returnPressed);
    connect(m_action, &LoginActionButton::clicked, this, [this]() {
        if (m_action->kind() == LoginActionButton::Kind::Clear)
            clearInput();
        emit actionTriggered();
    });

    m_focusAnim = new QVariantAnimation(this);
    m_focusAnim->setDuration(160);
    m_focusAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_focusAnim, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &v) { refreshFocus(v.toReal()); });
}

void LoginField::refreshFocus(qreal value)
{
    m_focusProgress = value;
    update();
}

bool LoginField::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == m_edit) {
        switch (event->type()) {
        case QEvent::FocusIn:
        case QEvent::FocusOut: {
            const qreal target = m_edit->hasFocus() ? 1.0 : 0.0;
            m_focusAnim->stop();
            m_focusAnim->setStartValue(m_focusProgress);
            m_focusAnim->setEndValue(target);
            m_focusAnim->start();
            break;
        }
        case QEvent::Enter:
            m_hovered = true; update(); break;
        case QEvent::Leave:
            m_hovered = false; update(); break;
        default: break;
        }
    }
    return QWidget::eventFilter(obj, event);
}

void LoginField::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r = QRectF(rect()).adjusted(0.8, 0.8, -0.8, -0.8);

    QColor bg = kFieldBase;
    if (m_hovered)
        bg = kFieldHover;
    p.setPen(Qt::NoPen);
    p.setBrush(bg);
    p.drawRoundedRect(r, LoginMetrics::FieldRadius, LoginMetrics::FieldRadius);

    // 左侧图标：QRC 资源优先，否则统一线性锁形图标
    const QRectF iconBox(LoginMetrics::FieldIconMargin,
                        (height() - LoginMetrics::IconBox) / 2.0,
                        LoginMetrics::IconBox, LoginMetrics::IconBox);
    if (m_lockIcon) {
        drawLockIcon(p, iconBox);
    } else if (!m_icon.isNull()) {
        p.setOpacity(0.86);
        p.drawPixmap(iconBox.toRect(), m_icon, m_icon.rect());
        p.setOpacity(1.0);
    }

    // 焦点环与错误态：颜色 + 边框 + 文案共同表达，不只靠颜色
    if (m_error) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(kFieldError, 1.4));
        p.drawRoundedRect(r.adjusted(0.6, 0.6, -0.6, -0.6),
                          LoginMetrics::FieldRadius, LoginMetrics::FieldRadius);
    } else if (m_focusProgress > 0.01) {
        QColor c = kFieldFocus;
        c.setAlphaF(qMin(1.0, m_focusProgress) * 0.9);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(c, 1.4));
        p.drawRoundedRect(r.adjusted(0.6, 0.6, -0.6, -0.6),
                          LoginMetrics::FieldRadius, LoginMetrics::FieldRadius);
    }
}

QString LoginField::text() const { return m_edit ? m_edit->text() : QString(); }

void LoginField::setText(const QString &text)
{
    if (m_edit)
        m_edit->setText(text);
}

void LoginField::setEchoMode(QLineEdit::EchoMode mode)
{
    if (m_edit)
        m_edit->setEchoMode(mode);
}

void LoginField::setValidatorDigits(int maxLength)
{
    if (!m_edit)
        return;
    m_edit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("^[0-9]*$")), m_edit));
    m_edit->setMaxLength(maxLength);
}

void LoginField::setError(bool on)
{
    if (m_error != on) {
        m_error = on;
        update();
    }
}

void LoginField::setActionText(const QString &text)
{
    if (m_action && m_action->kind() == LoginActionButton::Kind::Text) {
        m_action->setText(text);
        m_action->updateGeometry();
    }
}

void LoginField::setActionEnabled(bool enabled)
{
    if (m_action)
        m_action->setEnabled(enabled);
}

void LoginField::showClearButton(bool visible)
{
    if (m_action && m_action->kind() == LoginActionButton::Kind::Clear)
        m_action->setVisible(visible && !text().isEmpty());
}

void LoginField::focusInput()
{
    if (m_edit)
        m_edit->setFocus(Qt::OtherFocusReason);
}

void LoginField::clearInput()
{
    if (m_edit)
        m_edit->clear();
    focusInput();
}

// ---------------------------------------------------------------------------
// LoginPrimaryButton
// ---------------------------------------------------------------------------
LoginPrimaryButton::LoginPrimaryButton(const QString &text, QWidget *parent)
    : QAbstractButton(parent)
{
    setText(text);
    setFixedHeight(LoginMetrics::PrimaryHeight);
    setFocusPolicy(Qt::TabFocus);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover, true);
}

QSize LoginPrimaryButton::sizeHint() const
{
    return QSize(180, LoginMetrics::PrimaryHeight);
}

void LoginPrimaryButton::enterEvent(QEnterEvent *event)
{
    m_hovered = true; update();
    QAbstractButton::enterEvent(event);
}

void LoginPrimaryButton::leaveEvent(QEvent *event)
{
    m_hovered = false; update();
    QAbstractButton::leaveEvent(event);
}

void LoginPrimaryButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);

    QColor fill(0xF4, 0xF4, 0xF6);
    if (!isEnabled())
        fill = QColor(0x8B, 0x89, 0x8E);
    else if (isDown())
        fill = QColor(0xDD, 0xDC, 0xE0);
    else if (m_hovered)
        fill = QColor(0xFF, 0xFF, 0xFF);
    p.setPen(Qt::NoPen);
    p.setBrush(fill);
    p.drawRoundedRect(r, LoginMetrics::PrimaryRadius, LoginMetrics::PrimaryRadius);

    p.setFont(wall::ThemeManager::uiFont(14, QFont::DemiBold));
    p.setPen(isEnabled() ? QColor(0x25, 0x23, 0x27) : QColor(0x55, 0x53, 0x58));
    p.drawText(r, Qt::AlignCenter, text());

    if (hasFocus()) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(0xA9, 0x9B, 0xC9, 190), 1.6));
        p.drawRoundedRect(r.adjusted(-2.5, -2.5, 2.5, 2.5),
                          LoginMetrics::PrimaryRadius + 2, LoginMetrics::PrimaryRadius + 2);
    }
}

// ---------------------------------------------------------------------------
// LoginTextButton
// ---------------------------------------------------------------------------
LoginTextButton::LoginTextButton(const QString &text, QWidget *parent)
    : QAbstractButton(parent)
{
    setText(text);
    setFocusPolicy(Qt::TabFocus);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover, true);
}

QSize LoginTextButton::sizeHint() const
{
    QFont f = wall::ThemeManager::uiFont(12);
    return QSize(QFontMetrics(f).horizontalAdvance(text()) + 12, 24);
}

void LoginTextButton::enterEvent(QEnterEvent *event)
{
    m_hovered = true; update();
    QAbstractButton::enterEvent(event);
}

void LoginTextButton::leaveEvent(QEvent *event)
{
    m_hovered = false; update();
    QAbstractButton::leaveEvent(event);
}

void LoginTextButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setFont(wall::ThemeManager::uiFont(12, m_hovered ? QFont::DemiBold : QFont::Normal));
    p.setPen(m_hovered ? kTextPrimary : QColor(0x9C, 0x98, 0xA2));
    p.drawText(rect(), Qt::AlignCenter, text());
    if (hasFocus()) {
        p.setPen(QPen(QColor(0xA9, 0x9B, 0xC9, 150), 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 4, 4);
    }
}

// ---------------------------------------------------------------------------
// LoginIconButton
// ---------------------------------------------------------------------------
LoginIconButton::LoginIconButton(const QString &iconPath, QWidget *parent)
    : QAbstractButton(parent)
{
    setFixedSize(LoginMetrics::AltButtonSize, LoginMetrics::AltButtonSize);
    setFocusPolicy(Qt::TabFocus);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover, true);
    setIconPath(iconPath);
}

void LoginIconButton::setIconPath(const QString &iconPath)
{
    QPixmap pm(iconPath);
    m_icon = pm.isNull() ? QPixmap() : pm;
    update();
}

void LoginIconButton::enterEvent(QEnterEvent *event)
{
    m_hovered = true; update();
    QAbstractButton::enterEvent(event);
}

void LoginIconButton::leaveEvent(QEvent *event)
{
    m_hovered = false; update();
    QAbstractButton::leaveEvent(event);
}

void LoginIconButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);

    if (m_icon.isNull()) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0x35, 0x33, 0x37));
        p.drawRoundedRect(r, 12, 12);
        drawLockIcon(p, r.adjusted(9, 9, -9, -9));
    } else {
        p.setOpacity(m_hovered ? 1.0 : 0.88);
        p.drawPixmap(r.toRect(), m_icon, m_icon.rect());
        p.setOpacity(1.0);
    }
    if (m_hovered) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(255, 255, 255, 40), 1.0));
        p.drawRoundedRect(r, 12, 12);
    }
    if (hasFocus()) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(0xA9, 0x9B, 0xC9, 190), 1.6));
        p.drawRoundedRect(r.adjusted(-2, -2, 2, 2), 14, 14);
    }
}
