#ifndef FOXVISION_H
#define FOXVISION_H

#include <QWidget>
#include <QPixmap>
#include <QSize>

QT_BEGIN_NAMESPACE
namespace Ui {
class FoxVision;
}
QT_END_NAMESPACE

class QVariantAnimation;

class FoxVision : public QWidget
{
    Q_OBJECT

public:
    explicit FoxVision(QWidget *parent = nullptr);
    ~FoxVision() override;

private:
    Ui::FoxVision *ui;

    void SetUi();
    // 顶部栏（半透明毛玻璃 + 四个窗口控制按钮）单独封装
    void SetTopBar();
    // 顶部栏入场/退场动画：从上向下滑入并渐显，反向滑出并渐隐
    void ShowTopBar();
    void HideTopBar();
    // 主界面背景：等比铺满后居中裁剪，不拉伸变形
    void UpdateBackground();

private slots:
    // 顶部栏四个窗口控制按钮
    void OnCloseClicked();
    void OnMinimizeClicked();
    void OnMaximizeClicked();
    void OnFullScreenClicked();

protected:
    // 主窗口拖拽：鼠标按下记录偏移，移动时用全局坐标反推窗口左上角
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    // 让 contentWidget 上的鼠标事件也能触发主窗口拖拽
    bool eventFilter(QObject *obj, QEvent *event) override;
    // 鼠标真正离开窗口时收起顶部栏
    void leaveEvent(QEvent *event) override;
    // 窗口尺寸变化时同步顶部栏宽度
    void resizeEvent(QResizeEvent *event) override;

private:
    QPoint m_dragOffset;  // 鼠标全局位置与窗口左上角的偏移
    QWidget *m_topBar;    // 主界面顶部栏

    QVariantAnimation *m_topBarAnim;  // 顶部栏滑入/滑出动画（同时驱动位移与透明度）
    bool m_topBarTargetVisible;       // 动画目标状态：true 显示，false 隐藏
    bool m_minimizeAnimating;         // 最小化动画是否正在播放

    QPixmap m_backgroundPixmap;  // 原始背景图
    QPixmap m_backgroundScaled;  // 按主界面尺寸等比放大后的背景图
    QSize m_backgroundScaledFor; // 已适配的主界面尺寸
};
#endif // FOXVISION_H
