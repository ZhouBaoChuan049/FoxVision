#pragma once

#include <QColor>
#include <QSize>
#include <QString>
#include <QWidget>

class QAudioOutput;
class QMediaPlayer;
class QVariantAnimation;
class QVideoWidget;
class PlayerTransportBar;
class PlayerVolumeControl;

namespace wall {
class VideoBackButton;
}

// ---------------------------------------------------------------------------
// 视频播放页面（真实播放版）：集成在 MainWindow 的 contentWidget 内，作为独立
// Overlay 子控件，不创建独立顶层窗口，也不加入 contentLayout。
//
// - 底层 QVideoWidget 铺满内容区渲染真实视频画面；
// - 左上角 VideoBackButton 鼠标靠近浮现，点击发 backRequested() 触发退出过场；
// - 鼠标靠近底部进度条区浮现胶囊控制条（播放/暂停按钮是核心交互槽，进度与
//   总时长由 QMediaPlayer 实时信号驱动，默认进度在 0 刻度）；
// - 鼠标靠近右侧浮现音量调节器，可随时拖动/点击修改音量；
// - 移除全部自编标题/副标题文字。
// ---------------------------------------------------------------------------
class PlayerPage : public QWidget
{
    Q_OBJECT

public:
    explicit PlayerPage(QWidget *parent = nullptr);
    ~PlayerPage() override;

    // 内容区尺寸变化时铺满；只在 MainWindow 的 resize / 状态切换路径调用。
    void syncGeometry(const QSize &contentSize);
    bool isActive() const { return m_active; }

    // 供过场动画做背景色取样 / 画面衔接。
    static QColor surfaceColor();

    // 加载并播放指定本地视频文件（Qt6 Multimedia 中文路径直接用 QStringLiteral）。
    void loadVideo(const QString &filePath);
    // 停止播放并复位（退出过场开始时调用）。
    void stopPlayback();
    // 播放/暂停按钮槽：切换播放状态。
    void togglePlayPause();
    void setVolume(qreal volume);

    // 冒烟诊断接口（廉价只读）。
    bool isPlaying() const;
    qint64 positionMs() const;
    qint64 durationMs() const;
    qreal volume() const;
    QString sourcePath() const { return m_sourcePath; }
    QString lastError() const { return m_lastError; }
    PlayerTransportBar *transportBar() const { return m_transportBar; }
    PlayerVolumeControl *volumeControl() const { return m_volumeControl; }
    QVideoWidget *videoWidget() const { return m_videoWidget; }

public slots:
    void activate();     // 显示并置于最顶层
    void deactivate();   // 隐藏，露出下层的视频信息界面，并停止播放

signals:
    void activated();
    void deactivated();
    // 左上角退出按钮被点击，主窗口据此启动退出过场。
    void backRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    // 覆盖层模态保护：press/release 仅 accept，防沿父链传播导致窗口跳位。
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    void updateFade(const QPoint &pos);
    void fadeTo(QVariantAnimation *anim, qreal &field, qreal target);
    void positionOverlays();

    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audioOutput = nullptr;
    QVideoWidget *m_videoWidget = nullptr;
    PlayerTransportBar *m_transportBar = nullptr;
    PlayerVolumeControl *m_volumeControl = nullptr;

    wall::VideoBackButton *m_backButton = nullptr;
    QVariantAnimation *m_backFadeAnim = nullptr;
    QVariantAnimation *m_transportFadeAnim = nullptr;
    QVariantAnimation *m_volumeFadeAnim = nullptr;
    qreal m_backFade = 0.0;
    qreal m_transportFade = 0.0;
    qreal m_volumeFade = 0.0;

    QString m_sourcePath;
    QString m_lastError;
    bool m_active = false;
};
