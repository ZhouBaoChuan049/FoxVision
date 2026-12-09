#include "ToolbarIcons.h"

#include <QPainter>
#include <QPainterPath>
#include <QtMath>

namespace toolbar_icons {

namespace {

// 所有图标基于 24x24 的设计网格绘制，再等比缩放居中到目标矩形。
constexpr qreal kGrid = 24.0;

QRectF centeredGrid(const QRectF &rect)
{
    const qreal side = qMin(rect.width(), rect.height());
    return QRectF(rect.center().x() - side / 2.0,
                  rect.center().y() - side / 2.0, side, side);
}

void drawSparkle(QPainter &p, const QRectF &)
{
    // 主四角星（细长十字星），中心 (12,12)
    QPainterPath star;
    star.moveTo(12, 3.5);
    star.quadTo(12.6, 10.4, 20.5, 12);
    star.quadTo(12.6, 13.6, 12, 20.5);
    star.quadTo(11.4, 13.6, 3.5, 12);
    star.quadTo(11.4, 10.4, 12, 3.5);
    star.closeSubpath();
    p.drawPath(star);

    // 右上小星点
    QPainterPath small;
    small.moveTo(19.5, 3.0);
    small.quadTo(19.8, 5.0, 21.8, 5.3);
    small.quadTo(19.8, 5.6, 19.5, 7.6);
    small.quadTo(19.2, 5.6, 17.2, 5.3);
    small.quadTo(19.2, 5.0, 19.5, 3.0);
    small.closeSubpath();
    p.drawPath(small);

    // 左下小星点
    QPainterPath small2;
    small2.moveTo(4.2, 17.2);
    small2.quadTo(4.5, 18.8, 6.1, 19.1);
    small2.quadTo(4.5, 19.4, 4.2, 21.0);
    small2.quadTo(3.9, 19.4, 2.3, 19.1);
    small2.quadTo(3.9, 18.8, 4.2, 17.2);
    small2.closeSubpath();
    p.drawPath(small2);
}

void drawCollapse(QPainter &p, const QRectF &)
{
    // 24x24 网格：一条竖向虚线（上/中/下三段，间距明显），左右两个相向箭头指向中线。
    p.drawLine(QPointF(12, 3.0), QPointF(12, 8.0));
    p.drawLine(QPointF(12, 11.0), QPointF(12, 13.0));
    p.drawLine(QPointF(12, 16.0), QPointF(12, 21.0));

    // 左箭头：横杆 + 两撇，指向右（靠近中线，与虚线留出间隙）
    p.drawLine(QPointF(3.5, 12.0), QPointF(8.5, 12.0));
    p.drawLine(QPointF(6.0, 9.5), QPointF(8.5, 12.0));
    p.drawLine(QPointF(6.0, 14.5), QPointF(8.5, 12.0));

    // 右箭头：横杆 + 两撇，指向左（靠近中线，与虚线留出间隙）
    p.drawLine(QPointF(20.5, 12.0), QPointF(15.5, 12.0));
    p.drawLine(QPointF(18.0, 9.5), QPointF(15.5, 12.0));
    p.drawLine(QPointF(18.0, 14.5), QPointF(15.5, 12.0));
}

void drawCompass(QPainter &p, const QRectF &g)
{
    // 外圈
    p.drawEllipse(g.adjusted(4, 4, -4, -4));
    // 指针：一根斜向的菱形，指向右上
    QPainterPath needle;
    needle.moveTo(15.8, 8.2);
    needle.lineTo(13.6, 13.6);
    needle.lineTo(8.2, 15.8);
    needle.lineTo(10.4, 10.4);
    needle.closeSubpath();
    p.drawPath(needle);
    // 中心点（实心）
    p.save();
    p.setBrush(p.pen().color());
    p.drawEllipse(QPointF(12, 12), 0.9, 0.9);
    p.restore();
}

void drawSearch(QPainter &p, const QRectF &g)
{
    p.drawEllipse(g.adjusted(4, 4, -7, -7));  // 镜片，左上留 4，右下留 7
    p.drawLine(QPointF(14.4, 14.4), QPointF(19.6, 19.6));  // 手柄
}

void drawSettings(QPainter &p, const QRectF &)
{
    // 齿轮：外圈用 8 段短线表示齿，内圈一个圆
    const QPointF c(12, 12);
    const qreal outer = 8.0;
    const qreal inner = 6.2;
    for (int i = 0; i < 8; ++i) {
        const qreal a = i * M_PI / 4.0;
        p.drawLine(c + QPointF(qCos(a) * inner, qSin(a) * inner),
                   c + QPointF(qCos(a) * outer, qSin(a) * outer));
    }
    p.drawEllipse(c, 5.6, 5.6);
    p.drawEllipse(c, 2.0, 2.0);
}

void drawMore(QPainter &p, const QRectF &)
{
    // 三个横向实心圆点
    const qreal r = 1.6;
    const qreal y = 12.0;
    QColor dot = p.pen().color();
    p.save();
    p.setPen(Qt::NoPen);
    p.setBrush(dot);
    for (qreal x : {6.0, 12.0, 18.0}) {
        p.drawEllipse(QPointF(x, y), r, r);
    }
    p.restore();
}

void drawLayout(QPainter &p, const QRectF &g)
{
    // 窗口分栏：外框 + 左侧竖分隔 + 上部横分隔
    const QRectF frame = g.adjusted(4.5, 5.0, -4.5, -5.0);
    p.drawRect(frame);
    p.drawLine(QPointF(frame.left() + frame.width() * 0.32, frame.top()),
               QPointF(frame.left() + frame.width() * 0.32, frame.bottom()));
    p.drawLine(QPointF(frame.left() + frame.width() * 0.32, frame.top() + frame.height() * 0.42),
               QPointF(frame.right(), frame.top() + frame.height() * 0.42));
}

} // namespace

void draw(QPainter &painter, ToolbarIcon icon, const QRectF &rect,
          const QColor &color, qreal strokeWidth)
{
    if (icon == ToolbarIcon::None || rect.isEmpty())
        return;

    const QRectF g = centeredGrid(rect);
    // 坐标系随后 translate 到 g.topLeft()，各绘制函数必须使用 24x24 的局部网格坐标，
    // 不能传绝对矩形 g，否则 g.adjusted() 画出的部分会整体偏移出按钮。
    const QRectF grid(0.0, 0.0, kGrid, kGrid);
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    QPen pen(color);
    pen.setWidthF(strokeWidth);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    // 把 24 网格映射到目标矩形，保证描边宽度不随缩放失真。
    painter.translate(g.topLeft());
    painter.scale(g.width() / kGrid, g.height() / kGrid);
    // 反向缩放描边：scale 后线宽会跟着放大，这里补偿回逻辑像素观感。
    pen.setWidthF(strokeWidth * kGrid / qMax(1.0, g.width()));
    painter.setPen(pen);

    switch (icon) {
    case ToolbarIcon::Sparkle:  drawSparkle(painter, grid); break;
    case ToolbarIcon::Collapse: drawCollapse(painter, grid); break;
    case ToolbarIcon::Compass:  drawCompass(painter, grid); break;
    case ToolbarIcon::Search:   drawSearch(painter, grid); break;
    case ToolbarIcon::Settings: drawSettings(painter, grid); break;
    case ToolbarIcon::More:     drawMore(painter, grid); break;
    case ToolbarIcon::Layout:   drawLayout(painter, grid); break;
    default: break;
    }

    painter.restore();
}

} // namespace toolbar_icons
