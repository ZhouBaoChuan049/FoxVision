#ifndef FOXVISION_H
#define FOXVISION_H

#include <QWidget>
#include <QPixmap>
#include <QRectF>
#include <QSize>
#include <QElapsedTimer>
#include <QPointer>

QT_BEGIN_NAMESPACE
namespace Ui {
class FoxVision;
}
QT_END_NAMESPACE

class TitleBarWidget;
class SideToolbarWidget;
class LibraryHandle;
class LoginOverlay;
class PlayerPage;
class PlayerTransition;
class PlayerControlBar;
class QTimer;
class QPropertyAnimation;
class QVariantAnimation;

namespace wall {
class PosterWallPage;
class VideoInfoOverlay;
}

class FoxVision : public QWidget
{
    Q_OBJECT

public:
    explicit FoxVision(QWidget *parent = nullptr);
    ~FoxVision() override;

private:
    Ui::FoxVision *ui;

    void SetUi();
    // 顶部栏（毛玻璃 + 四个窗口控制按钮）独立封装，见 TitleBarWidget
    void SetTopBar();
    // 左侧工具栏空白容器（Overlay，不参与内容区布局），见 SideToolbarWidget
    void SetSideToolbar();
    // 顶部收起按钮：启动工具栏隐藏 + 两侧卡片合拢 + 书库书签滑出
    void onToolbarCollapseRequested();
    // 登录 / 注册交互层（Overlay，挂在 contentWidget 上，不改动主布局）
    void SetLoginOverlay();
    // 点击左侧头像打开登录面板；期间停掉顶部栏轮询，避免抓图递归与多余开销
    void OpenLogin();
    // 视频信息界面（Overlay，点击画布卡片后进入）
    void SetVideoInfoOverlay();
    void OpenVideoInfo(int id, const QRectF &contentRect);
    // 视频播放页面（第一阶段：完全空白的独立 UI 类，挂在 contentWidget 上）
    void SetPlayerPage();
    // 第二阶段：过场动画由独立组件 PlayerTransition 接管展示时序，
    // 主窗口只负责装配、状态编排与最终页面切换。
    void OpenPlayerTransition();
    // 左上角退出按钮：停止播放并启动与进入对称的「黑→亮封面→暗场→黑」退出过场。
    void OpenExitTransition();
    void OnPlaybackReady();
    void ClosePlayerPage();
    // 主界面背景：等比铺满后居中裁剪，不拉伸变形
    void UpdateBackground();
    // 内容区圆角裁剪：最大化/全屏时取消，正常态只裁内容，不裁外围阴影
    void UpdateContentMask();
    // 从实时海报墙顶部抓图，供顶部栏生成真正的内容毛玻璃
    void UpdateTitleBarBackdrop();

    // 统一处理鼠标位置：决定顶部栏保持显示 / 延迟隐藏
    void HandlePointer(const QPoint &globalPos);
    // 定时轮询全局鼠标位置，驱动顶部栏显隐（海报墙消费 contentWidget 鼠标事件后的事件驱动替代）
    void PollTopBarHover();
    void ScheduleHide();
    void CancelHide();

    // 四个窗口控制按钮槽函数
    void ToggleFullScreen();
    void MinimizeWindow();
    void ToggleMaximize();
    void CloseWindow();
    // 窗口状态变化时同步按钮图标、阴影留白与阴影效果
    void UpdateWindowState();
    // 只在窗口状态切换时写入一次边距/圆角，绝不在逐帧动画里调用
    void ApplyExpandedLayout(bool expanded);
    // 平滑动画窗口到目标几何（最大化/还原/全屏的过渡）
    void AnimateWindowTo(const QRect &target);
    // 全屏时置顶覆盖任务栏（Windows）
    void ApplyTopMost(bool on);

protected:
    // 主窗口拖拽：鼠标按下记录偏移，移动时用全局坐标反推窗口左上角
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    // 让 contentWidget 上的鼠标事件也能触发主窗口拖拽与顶部栏触发判断
    bool eventFilter(QObject *obj, QEvent *event) override;
    // 鼠标真正离开窗口时收起顶部栏
    void leaveEvent(QEvent *event) override;
    // 窗口尺寸变化时同步顶部栏宽度与毛玻璃采样
    void resizeEvent(QResizeEvent *event) override;
    // 窗口背景：最大化/全屏时填满无边框窗口，避免出现白边
    void paintEvent(QPaintEvent *event) override;
    // 窗口失去激活状态时收起顶部栏
    void changeEvent(QEvent *event) override;

private:
    QPoint m_dragOffset;      // 鼠标全局位置与窗口左上角的偏移
    TitleBarWidget *m_titleBar = nullptr;
    SideToolbarWidget *m_sideToolbar = nullptr;  // 左侧工具栏空白容器（Overlay，不参与布局）
    LibraryHandle *m_libraryHandle = nullptr;    // 收拢后滑出的「书库」小书签
    LoginOverlay *m_loginOverlay = nullptr;      // 登录 / 注册交互层（Overlay，默认隐藏）
    wall::VideoInfoOverlay *m_videoInfoOverlay = nullptr;  // 视频信息界面（Overlay，默认隐藏）
    PlayerPage *m_playerPage = nullptr;          // 视频播放页面（第一阶段空白，默认隐藏）
    PlayerTransition *m_playerTransition = nullptr;  // 第二阶段过场动画（独立组件，默认隐藏）
    PlayerControlBar *m_playerControlBar = nullptr; // 旧极简占位控制栏（常态不显示）
    int m_currentCatalogIndex = 0;    // 当前打开卡片对应的 VideoCatalog 资源套下标 0..8
    QTimer *m_hideDelayTimer = nullptr;  // 顶部栏隐藏延迟（避免鼠标快速移动闪烁）
    QTimer *m_hoverPollTimer = nullptr;  // 顶部栏显隐轮询定时器
    QElapsedTimer m_backdropRefreshClock; // 限制实时毛玻璃抓图频率，避免影响画布帧率
    bool m_capturingBackdrop = false;      // grab() 会触发 Resize，必须防止事件过滤重入
    bool m_draggingWindow = false;         // 拖拽期间停掉轮询与毛玻璃抓图
    QPointer<QWidget> m_transitionOverlay = nullptr;      // 窗口动画期间的冻结画面覆盖层

    wall::PosterWallPage *m_posterWall = nullptr;  // 集成自 Demo 的无限画布海报墙

    bool  m_isMaximized = false;      // 手动维护的最大化状态
    bool  m_isFullScreen = false;     // 手动维护的全屏状态
    bool  m_windowAnimating = false;  // 窗口几何动画进行中（期间跳过背景重算）
    QRect m_normalGeometry;           // 进入全屏前的普通窗口几何（作为兜底）
    bool m_prevWasMaximized = false;  // 进入全屏前是否处于最大化（参考 QueMusic prevVisibility）
    QVariantAnimation *m_windowAnim = nullptr;  // 窗口几何/边距/圆角的过渡动画
    qreal m_cornerRadius = 8.0;       // 当前圆角半径（最大化/全屏时过渡为 0）

    QPixmap m_backgroundPixmap;       // 原始柔焦背景图
    QPixmap m_backgroundScaled;       // 按主界面尺寸等比放大后的背景图
    QSize m_backgroundScaledFor;      // 已适配的主界面尺寸
    QPixmap m_windowBackgroundScaled; // 无边框窗口自身背景（含阴影留白区）
    QSize m_windowBackgroundScaledFor;
    QSize m_contentMaskFor;           // 已应用圆角遮罩的内容区尺寸
    qreal m_contentMaskRadius = -1.0; // 已应用圆角遮罩的半径
};
#endif // FOXVISION_H
