#include "player/PlayerPage.h"

#include "player/PlayerControls.h"
#include "videoinfo/VideoInfoWidgets.h"
#include "wall/ui/Theme.h"

#include <QAudioOutput>
#include <QDebug>
#include <QEvent>
#include <QMediaPlayer>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QUrl>
#include <QVariantAnimation>
#include <QVideoWidget>

namespace {

// 深黑蓝底：视频画面尚未呈现 / offscreen 时的中性底色。
const QColor kSurface(0x07, 0x09, 0x0E);

// 左上角退出按钮（与视频信息界面同一套参数）。
constexpr int kBackInset = 34;      // 退出按钮距上/左边界（逻辑像素）
constexpr int kHoverZone = 170;     // 左上角触发区（逻辑像素）
constexpr int kBackFadeMs = 170;    // 靠近浮现 / 离开淡出时长

// 底部控制条 / 右侧音量条的靠近触发区。
constexpr int kTransportHoverBand = 150;  // 距底边高度带
constexpr int kVolumeHoverX = 240;        // 距右边宽度带
constexpr int kVolumeHoverTop = 270;      // 距底边上方范围
constexpr int kControlFadeMs = 220;

} // namespace

QColor PlayerPage::surfaceColor()
{
    return kSurface;
}

PlayerPage::PlayerPage(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("PlayerPage"));
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAutoFillBackground(false);
    setFocusPolicy(Qt::StrongFocus);
    // 鼠标靠近左上角/底部/右侧需浮现交互控件，必须开启 mouse tracking。
    setMouseTracking(true);

    // 底层真实视频画面：QVideoWidget 铺满内容区，覆在 paintEvent 纯色底之上。
    m_videoWidget = new QVideoWidget(this);
    m_videoWidget->setObjectName(QStringLiteral("PlayerVideoWidget"));
    m_videoWidget->setAttribute(Qt::WA_OpaquePaintEvent, true);
    // 视频帧尚未到达 / 抓图时保持深黑底，避免原生视频控件露出白底闪一下。
    QPalette vp = m_videoWidget->palette();
    vp.setColor(QPalette::Window, kSurface);
    m_videoWidget->setPalette(vp);
    m_videoWidget->setAutoFillBackground(true);

    m_audioOutput = new QAudioOutput(this);
    m_audioOutput->setVolume(1.0);
    m_player = new QMediaPlayer(this);
    m_player->setAudioOutput(m_audioOutput);
    m_player->setVideoOutput(m_videoWidget);

    // 鼠标靠近底部进度条区浮现的胶囊控制条（播放/暂停按钮是唯一核心交互槽）。
    m_transportBar = new PlayerTransportBar(this);
    connect(m_transportBar, &PlayerTransportBar::playPauseClicked,
            this, &PlayerPage::togglePlayPause);

    // 鼠标靠近右侧浮现的音量调节器。
    m_volumeControl = new PlayerVolumeControl(this);
    connect(m_volumeControl, &PlayerVolumeControl::volumeChanged,
            this, &PlayerPage::setVolume);

    // 左上角退出按钮：靠近浮现，点击发 backRequested() 触发退出过场。
    m_backButton = new wall::VideoBackButton(this);
    m_backButton->setToolTip(QStringLiteral("退出播放"));
    m_backButton->setFade(0.0);
    m_backButton->setEnabled(false);
    connect(m_backButton, &QAbstractButton::clicked, this, &PlayerPage::backRequested);

    // 三处淡入淡出动画（只服务控件显隐，不改动视频播放逻辑）。
    auto makeFade = [this](int ms, qreal &field, auto apply) {
        auto *anim = new QVariantAnimation(this);
        anim->setDuration(ms);
        anim->setEasingCurve(QEasingCurve::OutCubic);
        connect(anim, &QVariantAnimation::valueChanged, this,
                [&field, apply](const QVariant &v) {
                    field = v.toReal();
                    apply(field);
                });
        return anim;
    };
    m_backFadeAnim = makeFade(kBackFadeMs, m_backFade, [this](qreal v) {
        if (m_backButton) m_backButton->setFade(v);
    });
    m_transportFadeAnim = makeFade(kControlFadeMs, m_transportFade, [this](qreal v) {
        if (m_transportBar) m_transportBar->setReveal(v);
    });
    m_volumeFadeAnim = makeFade(kControlFadeMs, m_volumeFade, [this](qreal v) {
        if (m_volumeControl) m_volumeControl->setReveal(v);
    });

    // 播放状态 / 进度 / 时长由 QMediaPlayer 实时信号驱动。
    connect(m_player, &QMediaPlayer::durationChanged, this, [this](qint64 d) {
        if (m_transportBar) m_transportBar->setDurationMs(d);
    });
    connect(m_player, &QMediaPlayer::positionChanged, this, [this](qint64 p) {
        if (m_transportBar) m_transportBar->setPositionMs(p);
    });
    connect(m_player, &QMediaPlayer::playbackStateChanged, this,
            [this](QMediaPlayer::PlaybackState st) {
                if (m_transportBar)
                    m_transportBar->setPlaying(st == QMediaPlayer::PlayingState);
            });
    connect(m_player, &QMediaPlayer::errorOccurred, this,
            [this](QMediaPlayer::Error, const QString &err) {
                m_lastError = err;
                qWarning() << "PlayerPage media error:" << err;
            });

    positionOverlays();
    hide();
}

PlayerPage::~PlayerPage()
{
    if (m_player)
        m_player->stop();
}

void PlayerPage::syncGeometry(const QSize &contentSize)
{
    setGeometry(0, 0, contentSize.width(), contentSize.height());
    if (m_videoWidget)
        m_videoWidget->setGeometry(rect());
    positionOverlays();
}

void PlayerPage::positionOverlays()
{
    if (m_backButton)
        m_backButton->move(kBackInset, kBackInset);
    if (m_transportBar)
        m_transportBar->syncGeometryBar(size());
    if (m_volumeControl)
        m_volumeControl->syncGeometryBar(size());
}

void PlayerPage::activate()
{
    if (m_active)
        return;
    m_active = true;
    if (parentWidget())
        syncGeometry(parentWidget()->size());
    show();
    raise();
    setFocus();
    emit activated();
}

void PlayerPage::deactivate()
{
    if (!m_active)
        return;
    m_active = false;
    stopPlayback();
    // 收起三处交互浮层。
    fadeTo(m_backFadeAnim, m_backFade, 0.0);
    m_backButton->setEnabled(false);
    fadeTo(m_transportFadeAnim, m_transportFade, 0.0);
    fadeTo(m_volumeFadeAnim, m_volumeFade, 0.0);
    hide();
    emit deactivated();
}

void PlayerPage::loadVideo(const QString &filePath)
{
    m_sourcePath = filePath;
    m_lastError.clear();
    if (!m_player || !m_audioOutput)
        return;
    // 默认进度在 0 刻度；总时长与当前位置由 QMediaPlayer 信号刷新。
    if (m_transportBar) {
        m_transportBar->setPositionMs(0);
        m_transportBar->setDurationMs(0);
    }
    // 注意：Qt6 QMediaPlayer::stop() 为异步操作，紧接 setSource()+play() 会让
    // 延迟到达的停止回调把刚启动的播放又停掉，故此处直接 setSource()+play()，
    // 由 setSource 自行切源；仅在确实需要复位时才由 stopPlayback() 显式停止。
    m_player->setSource(QUrl::fromLocalFile(filePath));
    m_player->play();
}

void PlayerPage::stopPlayback()
{
    if (!m_player)
        return;
    m_player->stop();
    if (m_transportBar) {
        m_transportBar->setPositionMs(0);
        m_transportBar->setPlaying(false);
    }
}

void PlayerPage::togglePlayPause()
{
    if (!m_player)
        return;
    if (m_player->playbackState() == QMediaPlayer::PlayingState)
        m_player->pause();
    else if (m_player->source().isValid())
        m_player->play();
}

void PlayerPage::setVolume(qreal volume)
{
    if (m_audioOutput)
        m_audioOutput->setVolume(qBound(0.0, volume, 1.0));
    if (m_volumeControl)
        m_volumeControl->setVolume(qBound(0.0, volume, 1.0));
}

bool PlayerPage::isPlaying() const
{
    return m_player && m_player->playbackState() == QMediaPlayer::PlayingState;
}

qint64 PlayerPage::positionMs() const
{
    return m_player ? m_player->position() : 0;
}

qint64 PlayerPage::durationMs() const
{
    return m_player ? m_player->duration() : 0;
}

qreal PlayerPage::volume() const
{
    return m_audioOutput ? m_audioOutput->volume() : 0.0;
}

void PlayerPage::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), kSurface);
}

void PlayerPage::mousePressEvent(QMouseEvent *event)
{
    event->accept();
}

void PlayerPage::mouseMoveEvent(QMouseEvent *event)
{
    updateFade(event->pos());
    event->accept();
}

void PlayerPage::mouseReleaseEvent(QMouseEvent *event)
{
    event->accept();
}

void PlayerPage::leaveEvent(QEvent *event)
{
    updateFade(QPoint(-1, -1));
    QWidget::leaveEvent(event);
}

void PlayerPage::fadeTo(QVariantAnimation *anim, qreal &field, qreal target)
{
    if (!anim || qFuzzyCompare(anim->endValue().toReal(), target))
        return;
    anim->stop();
    anim->setStartValue(field);
    anim->setEndValue(target);
    anim->start();
}

void PlayerPage::updateFade(const QPoint &pos)
{
    const bool inside = pos.x() >= 0 && pos.y() >= 0
                     && pos.x() <= width() && pos.y() <= height();
    const bool nearBack = inside
                       && pos.x() <= kHoverZone && pos.y() <= kHoverZone;
    const bool nearTransport = inside
                            && pos.y() >= height() - kTransportHoverBand;
    const bool nearVolume = inside
                         && pos.x() >= width() - kVolumeHoverX
                         && pos.y() >= height() - kVolumeHoverTop
                         && pos.y() <= height() - 60;

    fadeTo(m_backFadeAnim, m_backFade, nearBack ? 1.0 : 0.0);
    if (m_backButton)
        m_backButton->setEnabled(nearBack || m_backFade > 0.05);

    fadeTo(m_transportFadeAnim, m_transportFade, nearTransport ? 1.0 : 0.0);
    fadeTo(m_volumeFadeAnim, m_volumeFade, nearVolume ? 1.0 : 0.0);
}
