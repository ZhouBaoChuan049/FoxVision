#ifndef SIDETOOLBAR_H
#define SIDETOOLBAR_H

#include <QWidget>
#include <QPixmap>

class QButtonGroup;
class SideUserBadge;
class SideToolButton;

// 左侧工具栏几何指标（Qt 逻辑像素，系统 DPI 缩放由 Qt 自动处理）
// 数值保持与空白容器阶段一致：本阶段只加组件，不改几何。
namespace SideToolbarMetrics {
    constexpr int LeftMargin = 21;  // 左边缘距主界面（contentWidget）左边框
    constexpr int Width      = 121; // 容器宽度
    constexpr int Top        = 0;   // 纵向铺满，从内容区顶部开始
}

// 左侧纵向导航栏：覆盖式 Overlay，作为主内容区的子控件存在。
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

signals:
    // 底部用户头像（含用户名）被点击：主窗口据此打开登录 / 注册交互层
    void avatarClicked();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void buildUi();
    QPixmap makeGrainTile() const;

    QButtonGroup *m_navGroup = nullptr;
    SideUserBadge *m_userBadge = nullptr;
    QPixmap m_grainTile;
};

#endif // SIDETOOLBAR_H
