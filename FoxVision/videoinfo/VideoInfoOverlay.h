#pragma once

#include "videoinfo/VideoInfoData.h"

#include <QPixmap>
#include <QRectF>
#include <QSize>
#include <QWidget>

class QPropertyAnimation;
class QVariantAnimation;

namespace wall {

class VideoBackButton;
class VideoCoverCard;
class VideoInfoPanel;

// 视频信息界面：点击画布卡片后进入的模态覆盖层。
// - 不改动主窗口布局，作为 contentWidget 的子控件覆盖显示。
// - 背景是主界面实时快照 + 分离式 box blur + 倾斜卡片氛围 + 暗色遮罩，
//   在进入前一次性合成，动画帧里只贴图，不重采样。
// - 左侧大封面卡从被点击卡片的屏幕矩形「脱离」出来（几何 + 倾角动画）。
// - 右侧信息区淡入；左上角鼠标靠近后才浮现圆形返回按钮。
// - 没有底部播放进度条（设计参考明确标注「没有这个东西」）。
class VideoInfoOverlay : public QWidget
{
    Q_OBJECT

public:
    explicit VideoInfoOverlay(QWidget *parent = nullptr);

    void syncGeometry(const QSize &contentSize);
    bool isOpen() const { return m_open; }
    bool isCapturing() const { return m_capturing; }

    // 过场动画起点（只读）：大封面卡在 contentWidget 坐标系里的视觉矩形、
    // 当前倾角与完整封面。供 PlayerTransition 做「卡片 → 全屏」的连续铺展。
    QRectF coverCardRect() const;
    qreal coverCardTilt() const;
    QPixmap currentCover() const;

    // originRect：被点击卡片在 contentWidget 坐标系里的屏幕矩形，
    // 用于「整张卡片直接从背景画布中脱离出来」的起点。
    void openFor(const VideoInfoData &data, const QPixmap &cover,
                 const QRectF &originRect);

public slots:
    void closePanel();

signals:
    void opened();
    void closed();
    // 后续接入真实播放/队列逻辑的信号预留，当前不伪造播放状态。
    void playRequested(const QString &code);
    void queueRequested(const QString &code);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void buildUi();
    void captureBackdrop();
    QRectF coverTargetRect() const;
    QRectF panelTargetRect() const;
    void layoutContent(bool animateOpen, const QRectF &originRect);
    void animateBackButton(qreal target);

    VideoCoverCard *m_coverCard = nullptr;
    VideoInfoPanel *m_panel = nullptr;
    VideoBackButton *m_backButton = nullptr;

    VideoInfoData m_data;
    QPixmap m_backdrop;
    QSize m_backdropFor;

    qreal m_backdropOpacity = 0.0;
    qreal m_backFade = 0.0;
    QVariantAnimation *m_backdropAnim = nullptr;   // 背景淡入/淡出
    QVariantAnimation *m_revealAnim = nullptr;     // 信息区淡入
    QVariantAnimation *m_tiltAnim = nullptr;       // 大卡倾角
    QVariantAnimation *m_backFadeAnim = nullptr;   // 返回按钮显隐
    QPropertyAnimation *m_cardAnim = nullptr;      // 大卡几何

    bool m_open = false;
    bool m_capturing = false;
};

} // namespace wall
