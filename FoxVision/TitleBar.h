#ifndef TITLEBAR_H
#define TITLEBAR_H

#include <QWidget>
#include <QPixmap>
#include <QSize>

class QVariantAnimation;
class QAbstractButton;

// 顶部栏几何与交互指标（Qt 逻辑像素，Qt 自动处理系统 DPI 缩放）
namespace TitleBarMetrics {
    constexpr int BarHeight     = 32;  // 顶部栏视觉高度
    constexpr int TriggerHeight = 60;  // 鼠标触发区域高度（独立于视觉高度）
    constexpr int ButtonWidth   = 44;
    constexpr int ButtonHeight  = 32;
    constexpr int RightMargin   = 8;   // 按钮组右边缘到主界面右边缘的距离
}

// 自定义窗口顶部栏：覆盖式 Overlay，叠放在主界面顶部，不参与主布局计算。
// - 毛玻璃：采样海报墙实时顶部条带并做模糊（真实内容采样，非静态背景图）。
// - 分层动画：背景透明度、按钮组（透明度 + 3~4px 位移）分别独立驱动，统一状态协调。
// - 隐藏态整条对鼠标透明，既不遮挡下方交互，也让触发区域继续有效。
class TitleBarWidget : public QWidget
{
    Q_OBJECT

public:
    explicit TitleBarWidget(QWidget *parent = nullptr);

    // 毛玻璃采样源：主内容顶部条带的实时抓图 + 显示区域尺寸
    void setBackdropSource(const QPixmap &strip, const QSize &contentSize);
    // 几何同步（主窗口 resizeEvent 调用），保持顶部栏始终贴合主界面顶部
    void syncGeometry(const QSize &contentSize);

    bool isRevealed() const { return m_revealed; }

    // 供按钮绘制读取当前动画进度
    qreal backdropOpacity() const { return m_backdropOpacity; }
    qreal controlsOpacity() const { return m_controlsOpacity; }

    // 同步窗口状态（用于切换最大化 / 全屏按钮图标）
    void setFullScreen(bool on);
    void setMaximized(bool on);
    bool fullScreenState() const { return m_fullScreen; }
    bool maximizedState() const { return m_maximized; }

public slots:
    // 触发显示 / 隐藏；动画可中途平滑反向，快速反复触发不闪烁
    void reveal();
    void conceal();

signals:
    // 顶部栏背景区域拖动窗口（globalPos 为全局坐标；pressed=true 按下 / false 移动）
    void dragRequested(const QPoint &globalPos, bool pressed);
    // 鼠标在顶部栏内移动 / 进入 / 离开（用于主窗口统一判断保持显示或隐藏）
    void pointerMoved(const QPoint &globalPos);
    // 四个窗口控制按钮的点击请求（槽函数在主窗口实现）
    void fullScreenRequested();
    void minimizeRequested();
    void maximizeRequested();
    void closeRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void setupButtons();
    void setupAnimations();
    void refreshBackdrop();
    void setMouseTransparent(bool transparent);

    QPixmap m_scaledBackdrop;
    QSize   m_contentSize;
    QPixmap m_backdrop;          // 采样 + 模糊后的顶部条带

    QWidget *m_controlsContainer = nullptr;
    QAbstractButton *m_fullScreenButton = nullptr;
    QAbstractButton *m_maximizeButton = nullptr;

    QVariantAnimation *m_backdropAnim = nullptr;
    QVariantAnimation *m_controlsAnim = nullptr;

    qreal m_backdropOpacity = 0.0;
    qreal m_controlsOpacity = 0.0;
    bool  m_revealed = false;
    bool  m_fullScreen = false;
    bool  m_maximized = false;
};

#endif // TITLEBAR_H
