#include "ui/FloatingToolBar.h"

#include "ui/Theme.h"

#include <QGraphicsDropShadowEffect>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
#include <QtMath>

namespace wall {

namespace {
constexpr int kButton   = 42;
constexpr int kGap      = 6;
constexpr int kPadding  = 7;
constexpr int kDividerAt = 3;   // divider drawn above this index
} // namespace

FloatingToolBar::FloatingToolBar(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TranslucentBackground, true);
    setMouseTracking(true);

    auto *shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(34);
    shadow->setOffset(0, 10);
    shadow->setColor(QColor(0, 0, 0, 140));
    setGraphicsEffect(shadow);

    connect(&ThemeManager::instance(), &ThemeManager::changed, this, [this]() { update(); });
}

QSize FloatingToolBar::sizeHint() const
{
    const int n = ButtonCount;
    const int h = kPadding * 2 + n * kButton + (n - 1) * kGap + 9;
    return QSize(kButton + kPadding * 2, h);
}

QSize FloatingToolBar::minimumSizeHint() const
{
    return sizeHint();
}

QRectF FloatingToolBar::buttonRect(int index) const
{
    const qreal x = kPadding;
    qreal y = kPadding + index * (kButton + kGap);
    if (index >= kDividerAt)
        y += 9;
    return QRectF(x, y, kButton, kButton);
}

int FloatingToolBar::buttonAt(const QPointF &pos) const
{
    for (int i = 0; i < ButtonCount; ++i) {
        if (buttonRect(i).adjusted(-2, -2, 2, 2).contains(pos))
            return i;
    }
    return -1;
}

QString FloatingToolBar::tooltipFor(int index) const
{
    switch (index) {
    case ZoomIn:  return QStringLiteral("放大  (Ctrl + 滚轮)");
    case ZoomOut: return QStringLiteral("缩小");
    case Reset:   return QStringLiteral("回到中心  (R)");
    case Edit:    return m_edit ? QStringLiteral("退出编辑模式  (E)") : QStringLiteral("编辑卡片位置  (E)");
    case Grid:    return m_grid ? QStringLiteral("关闭网格吸附") : QStringLiteral("开启网格吸附");
    case Theme:   return m_dark ? QStringLiteral("切换到浅色主题  (T)") : QStringLiteral("切换到深色主题  (T)");
    default:      return QString();
    }
}

void FloatingToolBar::setEditActive(bool active)
{
    if (m_edit == active)
        return;
    m_edit = active;
    update();
}

void FloatingToolBar::setGridActive(bool active)
{
    if (m_grid == active)
        return;
    m_grid = active;
    update();
}

void FloatingToolBar::setDarkTheme(bool dark)
{
    if (m_dark == dark)
        return;
    m_dark = dark;
    update();
}

void FloatingToolBar::paintEvent(QPaintEvent *)
{
    const ThemePalette &pal = ThemeManager::instance().palette();

    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);

    const QRectF body = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);

    QPainterPath path;
    path.addRoundedRect(body, body.width() / 2.0, body.width() / 2.0);

    QColor fill = pal.surface;
    fill.setAlpha(pal.dark ? 232 : 244);
    p.fillPath(path, fill);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(pal.borderStrong, 1.0));
    p.drawPath(path);

    // Divider between view controls and edit controls.
    const QRectF prev = buttonRect(kDividerAt - 1);
    const qreal dividerY = prev.bottom() + 4.5;
    p.setPen(QPen(pal.border, 1.0));
    p.drawLine(QPointF(body.left() + 14, dividerY), QPointF(body.right() - 14, dividerY));

    for (int i = 0; i < ButtonCount; ++i) {
        const QRectF r = buttonRect(i);
        const bool active = (i == Edit && m_edit) || (i == Grid && m_grid);
        const bool hovered = (i == m_hover);
        const bool pressed = (i == m_pressed);

        if (active) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(pal.accent.red(), pal.accent.green(), pal.accent.blue(), 46));
            p.drawEllipse(r);
        } else if (hovered) {
            p.setPen(Qt::NoPen);
            p.setBrush(pal.dark ? QColor(255, 255, 255, 22) : QColor(0, 0, 0, 18));
            p.drawEllipse(r);
        }

        QColor iconColor = active ? pal.accent : pal.textPrimary;
        if (!active && hovered)
            iconColor = pal.textPrimary;
        if (pressed)
            iconColor = pal.accent;

        paintIcon(&p, i, r, iconColor);
    }
}

void FloatingToolBar::paintIcon(QPainter *p, int index, const QRectF &rect, const QColor &color)
{
    p->save();
    p->translate(rect.center());
    p->setPen(QPen(color, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p->setBrush(Qt::NoBrush);

    switch (index) {
    case ZoomIn:
    case ZoomOut: {
        p->drawEllipse(QPointF(-1.2, -1.2), 5.6, 5.6);
        p->drawLine(QPointF(3.2, 3.2), QPointF(7.0, 7.0));
        p->drawLine(QPointF(-3.6, -1.2), QPointF(1.2, -1.2));
        if (index == ZoomIn)
            p->drawLine(QPointF(-1.2, -3.6), QPointF(-1.2, 1.2));
        break;
    }
    case Reset: {
        QRectF arc(-6, -6, 12, 12);
        p->drawArc(arc, 40 * 16, 285 * 16);
        QPainterPath head;
        head.moveTo(6.2, -2.6);
        head.lineTo(6.4, 1.8);
        head.lineTo(2.3, 0.5);
        head.closeSubpath();
        p->setBrush(color);
        p->setPen(Qt::NoPen);
        p->drawPath(head);
        break;
    }
    case Edit: {
        QPainterPath pencil;
        pencil.moveTo(-5.6, 5.6);
        pencil.lineTo(-4.2, 1.9);
        pencil.lineTo(2.6, -4.9);
        pencil.lineTo(5.6, -1.9);
        pencil.lineTo(-1.2, 4.9);
        pencil.closeSubpath();
        p->drawPath(pencil);
        p->drawLine(QPointF(1.4, -3.7), QPointF(4.4, -0.7));
        p->drawLine(QPointF(-5.6, 5.6), QPointF(5.2, 5.6));
        break;
    }
    case Grid: {
        p->setBrush(color);
        p->setPen(Qt::NoPen);
        for (int gx = 0; gx < 3; ++gx) {
            for (int gy = 0; gy < 3; ++gy)
                p->drawEllipse(QPointF(-4.6 + gx * 4.6, -4.6 + gy * 4.6), 1.15, 1.15);
        }
        break;
    }
    case Theme: {
        if (m_dark) {
            p->drawEllipse(QPointF(0, 0), 3.4, 3.4);
            for (int i = 0; i < 8; ++i) {
                const qreal a = i * 3.14159265358979323846 / 4.0;
                p->drawLine(QPointF(qCos(a) * 5.4, qSin(a) * 5.4),
                            QPointF(qCos(a) * 7.2, qSin(a) * 7.2));
            }
        } else {
            QPainterPath outer;
            outer.addEllipse(QPointF(0, 0), 6.2, 6.2);
            QPainterPath cut;
            cut.addEllipse(QPointF(2.9, -1.8), 5.4, 5.4);
            p->setBrush(color);
            p->setPen(Qt::NoPen);
            p->drawPath(outer.subtracted(cut));
        }
        break;
    }
    default:
        break;
    }

    p->restore();
}

void FloatingToolBar::mouseMoveEvent(QMouseEvent *event)
{
    const int hovered = buttonAt(event->position());
    if (hovered != m_hover) {
        m_hover = hovered;
        setCursor(hovered >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        if (hovered >= 0)
            QToolTip::showText(event->globalPosition().toPoint(), tooltipFor(hovered), this);
        else
            QToolTip::hideText();
        update();
    }
    QWidget::mouseMoveEvent(event);
}

void FloatingToolBar::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    m_pressed = buttonAt(event->position());
    update();
    event->accept();
}

void FloatingToolBar::mouseReleaseEvent(QMouseEvent *event)
{
    const int released = buttonAt(event->position());
    const int pressed = m_pressed;
    m_pressed = -1;
    update();

    if (pressed >= 0 && pressed == released) {
        switch (pressed) {
        case ZoomIn:  emit zoomInRequested(); break;
        case ZoomOut: emit zoomOutRequested(); break;
        case Reset:   emit resetRequested(); break;
        case Edit:
            m_edit = !m_edit;
            emit editToggled(m_edit);
            break;
        case Grid:
            m_grid = !m_grid;
            emit gridToggled(m_grid);
            break;
        case Theme:
            emit themeToggled();
            break;
        default:
            break;
        }
    }
    event->accept();
}

void FloatingToolBar::leaveEvent(QEvent *event)
{
    if (m_hover != -1) {
        m_hover = -1;
        update();
    }
    QToolTip::hideText();
    QWidget::leaveEvent(event);
}

} // namespace wall
