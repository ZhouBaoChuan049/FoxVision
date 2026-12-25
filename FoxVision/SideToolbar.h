#ifndef SIDETOOLBAR_H
#define SIDETOOLBAR_H

#include <QWidget>
#include <QPixmap>
#include <QPointF>
#include <QSize>

class QButtonGroup;
class QGraphicsOpacityEffect;
class SideUserBadge;
class SideToolButton;

namespace wall {
class WallCameraController;
}

// 左侧工具栏几何指标（Qt 逻辑像素，系统 DPI 缩放由 Qt 自动处理）
// 数值保持与空白容器阶段一致：本阶段只加组件，不改几何。
namespace SideToolbarMetrics {
    constexpr int LeftMargin = 21;  // 左边缘距主界面（contentWidget）左边框
    constexpr int Width      = 121; // 容器宽度
    constexpr int Top        = 0;   // 纵向铺满，从内容区顶部开始
}

// 左侧纵向导航栏：视觉上把无限画布分成左右两半的一道竖直「界标」。
// - 物理上仍是 contentWidget 的 Overlay 子控件（避免把 UI 重写成 QGraphicsItem），
//   但位置不再由屏幕空间的弹性动画决定，而是绑定画布相机的横向世界坐标：
//   横向翻阅时与画布 1:1 同步移动，纵向翻阅时纵向锚定在屏幕上不动。
//   左右两半本就是同一块连续画布，因此上下移动时两侧内容始终同步。
// - 不加入 contentLayout，因此不挤压无限画布海报墙，也不改动任何背景设计。
// - 深灰横向渐变 + 极轻颗粒底纹；组件自上而下：星形按钮、三个竖排文字导航、
//   Creator 探索按钮、用户信息、搜索/设置与布局/更多功能按钮。
// - 导航四按钮互斥选中，功能按钮仅 hover / pressed 反馈。
class SideToolbarWidget : public QWidget
{
    Q_OBJECT

public:
    explicit SideToolbarWidget(QWidget *parent = nullptr);

    // 同步几何：保持空白容器阶段的偏移、宽度，高度铺满父控件。
    // 由主窗口在 contentWidget 尺寸变化时调用（resizeEvent / eventFilter）。
    void syncGeometry(const QSize &contentSize);

    // 鼠标开关：本阶段已有可交互组件，构造时打开；保留接口便于后续扩展。
    void setInteractive(bool enabled);

    // 预留：后续接入真实登录用户信息。
    void setUserName(const QString &name);
    void setUserAvatar(const QPixmap &avatar);

    // 当前相对 LeftMargin 基准的横向位移（Qt 逻辑像素），供冒烟自检读取。
    qreal scrollDrift() const { return qreal(x() - SideToolbarMetrics::LeftMargin); }
    // 绑定相机：通道周期与宽度由布局参数 × 当前 zoom 推导，工具栏因此
    // 恰好占据画布预留的那一列，放大缩小时与卡片同步。
    void setWallCamera(wall::WallCameraController *camera);

    // 通道闭合进度（0=展开 / 1=完全隐藏）。由主窗口连到画布的 closureChanged，
    // 因此工具栏渐隐收拢与两侧卡片合拢严格同帧，不会出现两套动画打架。
    qreal collapseProgress() const { return m_collapse; }
    void setCollapseProgress(qreal progress);

private slots:
    // 相机状态变化：由「世界通道位置 + 当前相机」反算工具栏屏幕相位，
    // 横向 1:1 同步、纵向不动、缩放与回卷自动对齐。
    void onCameraViewChanged();

signals:
    // 底部用户头像（含用户名）被点击：主窗口据此打开登录 / 注册交互层
    void avatarClicked();
    // 顶部收起按钮被点击：主窗口据此启动工具栏通道合拢动画
    void collapseRequested();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void buildUi();
    QPixmap makeGrainTile() const;
    // 用当前内容尺寸 + 横向世界坐标重设几何；几何没变时不触发多余重绘。
    void applyGeometry(const QSize &contentSize);
    // 工具栏作为画布里的一列，按 span 周期平铺；返回当前屏幕 x。
    qreal toolbarScreenX(qreal contentWidth) const;
    qreal toolbarSpan(qreal contentWidth) const;
    qreal channelWidth() const;

    QButtonGroup *m_navGroup = nullptr;
    SideUserBadge *m_userBadge = nullptr;
    QPixmap m_grainTile;

    QSize m_contentSize;     // 最近一次同步的内容区尺寸
    qreal m_pannedX = 0.0;   // 画布横向世界累计平移（视口像素，带符号）
    qreal m_collapse = 0.0;  // 通道闭合进度：控制渐隐与收拢后的隐藏态
    QGraphicsOpacityEffect *m_opacity = nullptr;
    wall::WallCameraController *m_wallCamera = nullptr;  // 只读查询 zoom，不持有
};

#endif // SIDETOOLBAR_H
