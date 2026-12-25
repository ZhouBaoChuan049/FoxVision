#pragma once

#include <QAbstractButton>
#include <QWidget>

class QPaintEvent;
class QMouseEvent;

// ---------------------------------------------------------------------------
// PlayerPlayPauseButton —— 胶囊控制条左侧的白色实心圆播放/暂停按钮
//
// 纯矢量绘制：白色实心圆 + 黑色三角形（播放）/ 双竖线（暂停），
// 不使用 Unicode 字形冒充图标。继承自 QAbstractButton，唯一承载播放/暂停槽。
// ---------------------------------------------------------------------------
class PlayerPlayPauseButton : public QAbstractButton
{
    Q_OBJECT

public:
    explicit PlayerPlayPauseButton(QWidget *parent = nullptr);

    bool isPlaying() const { return m_playing; }
    void setPlaying(bool playing);

protected:
    void paintEvent(QPaintEvent *event) override;
    QSize sizeHint() const override { return QSize(54, 54); }

private:
    bool m_playing = false;
};

// ---------------------------------------------------------------------------
// PlayerTransportBar —— 鼠标靠近进度条时浮现的底部胶囊控制条
//
// 外观严格参考用户附图（QQ_1798178045426.png）：
//   深墨蓝半透明全圆角胶囊 + 左侧白色实心圆播放/暂停钮 + 当前时间 +
//   全圆角进度轨道/白色填充 + 总时长 + 右侧随机/列表静态图标。
// 默认进度 0；总时长与当前位置由 QMediaPlayer 的实时信号驱动。
// 当前仅播放/暂停按钮接槽；其余图标为静态外观，不接槽函数。
// ---------------------------------------------------------------------------
class PlayerTransportBar : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal reveal READ reveal WRITE setReveal)

public:
    explicit PlayerTransportBar(QWidget *parent = nullptr);

    qreal reveal() const { return m_reveal; }
    void setReveal(qreal value);
    void syncGeometryBar(const QSize &contentSize);

    void setPositionMs(qint64 pos);
    void setDurationMs(qint64 dur);
    void setPlaying(bool playing);
    qint64 positionMs() const { return m_positionMs; }
    qint64 durationMs() const { return m_durationMs; }
    bool isPlaying() const;
    PlayerPlayPauseButton *playPauseButton() const { return m_playPauseBtn; }

    // 胶囊矩形（供冒烟/命中测试）。
    QRectF capsuleRect() const;

signals:
    void playPauseClicked();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    PlayerPlayPauseButton *m_playPauseBtn = nullptr;
    qreal m_reveal = 0.0;
    qint64 m_positionMs = 0;
    qint64 m_durationMs = 0;
};

// ---------------------------------------------------------------------------
// PlayerVolumeControl —— 右侧鼠标靠近时浮现的音量调节器
//
// 横向胶囊：矢量喇叭图标 + 圆角音量条 + 圆点滑块。
// 点击/拖动音量条即可改变音量，emit volumeChanged(0..1)。
// ---------------------------------------------------------------------------
class PlayerVolumeControl : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal reveal READ reveal WRITE setReveal)

public:
    explicit PlayerVolumeControl(QWidget *parent = nullptr);

    qreal reveal() const { return m_reveal; }
    void setReveal(qreal value);
    void syncGeometryBar(const QSize &contentSize);

    qreal volume() const { return m_volume; }
    void setVolume(qreal v);

    QRectF capsuleRect() const;

signals:
    void volumeChanged(qreal volume);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    void applyFromX(qreal x);
    QRectF trackRect() const;

    qreal m_reveal = 0.0;
    qreal m_volume = 1.0;
    bool m_dragging = false;
};
