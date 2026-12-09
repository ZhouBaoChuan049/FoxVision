#ifndef TOOLBARIcons_H
#define TOOLBARIcons_H

#include <QColor>
#include <QRectF>

class QPainter;

// 工具栏线性图标：统一 1.5px 描边、圆头圆角，全部自绘，不依赖外部资源。
// 禁止用 Unicode 字形充当图标——每个图标都是一条确定性的 QPainterPath。
enum class ToolbarIcon {
    None,
    Sparkle,   // 顶部四角星 + 两个小星点（保留备用）
    Collapse,  // 收起侧栏：竖向虚线 + 左右相向箭头
    Compass,   // Creator 指南针
    Search,    // 放大镜
    Settings,  // 齿轮
    More,      // 三个横向圆点
    Layout     // 窗口分栏
};

namespace toolbar_icons {

// 在 rect 内等比居中绘制图标。color 决定描边颜色，strokeWidth 为逻辑描边宽度。
void draw(QPainter &painter, ToolbarIcon icon, const QRectF &rect,
          const QColor &color, qreal strokeWidth = 1.5);

} // namespace toolbar_icons

#endif // TOOLBARIcons_H
