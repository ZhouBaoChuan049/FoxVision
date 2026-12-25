#include "FoxVision.h"
#include "ui_FoxVision.h"
#include "TitleBar.h"
#include "SideToolbar.h"
#include "LibraryHandle.h"
#include "LoginOverlay.h"

#include "app/PosterWallPage.h"
#include "core/PosterDataModel.h"
#include "core/VideoCatalog.h"
#include "core/WallCameraController.h"
#include "media/WallCoverLibrary.h"
#include "videoinfo/VideoInfoData.h"
#include "videoinfo/VideoInfoOverlay.h"
#include "player/PlayerPage.h"
#include "player/PlayerTransition.h"

#include <QBitmap>
#include <QPropertyAnimation>
#include <QVariantAnimation>
#include <QScreen>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QEnterEvent>
#include <QResizeEvent>
#include <QEvent>
#include <QCursor>
#include <QTimer>
#include <QVBoxLayout>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {

// 主界面窗口尺寸与初始位置（200% 缩放下的逻辑坐标）
// 物理可见区域 2402x1601，四周各留 18px 柔和阴影空间（内容区尺寸保持不变）
constexpr int kWindowWidth  = 1237;
constexpr int kWindowHeight = 837;
constexpr int kWindowX      = 118;
constexpr int kWindowY      = 48;

constexpr int kCornerRadius = 8;    // 与主界面圆角保持一致
constexpr int kHideDelayMs  = 130;  // 顶部栏隐藏延迟（100~150ms 区间内）
constexpr int kShadowMargin = 18;   // 阴影留白；阴影本身淡出，不再是一圈黑边
constexpr int kShadowSteps = 18;    // 用多层细描边模拟平滑淡出
constexpr int kShadowMaxAlpha = 44; // 阴影最内侧透明度（很轻）
constexpr int kWindowAnimMs = 200;  // 最大化/还原/全屏：更短，减少卡顿感知
constexpr int kMinimizeFadeMs = 300;// 最小化淡出时长（略微放慢，淡出更自然）

// 等比铺满时的中心裁剪源矩形；背景图只会被裁剪，不会被拉伸变形。
QRectF centeredSourceRect(const QSize &source, const QSize &target)
{
    QRectF src(QPointF(0, 0), source);
    if (source.isEmpty() || target.isEmpty())
        return src;

    const qreal sourceAspect = qreal(source.width()) / qreal(source.height());
    const qreal targetAspect = qreal(target.width()) / qreal(target.height());
    if (sourceAspect > targetAspect) {
        const qreal w = qreal(source.height()) * targetAspect;
        src.moveLeft((source.width() - w) / 2.0);
        src.setWidth(w);
    } else {
        const qreal h = qreal(source.width()) / targetAspect;
        src.moveTop((source.height() - h) / 2.0);
        src.setHeight(h);
    }
    return src;
}

// 窗口几何动画期间的冻结画面：只画一张 grab() 快照，不让海报墙参与逐帧 relayout。
class FrozenContentOverlay : public QWidget
{
public:
    explicit FrozenContentOverlay(QWidget *parent)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("FrozenContentOverlay"));
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_OpaquePaintEvent, true);
    }

    void setSnapshot(const QPixmap &pixmap)
    {
        m_snapshot = pixmap;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (m_snapshot.isNull())
            return;
        QPainter painter(this);
        painter.drawPixmap(rect(), m_snapshot, m_snapshot.rect());
    }

private:
    QPixmap m_snapshot;
};

} // namespace

FoxVision::FoxVision(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::FoxVision)
{
    ui->setupUi(this);
    SetUi();
}

void FoxVision::SetUi()
{
    this->setWindowFlags(Qt::FramelessWindowHint);
    this->setWindowTitle("");
    this->setAttribute(Qt::WA_TranslucentBackground);

    //目标：物理分辨率 3072x1920 下可见区域 2402x1601
    //系统缩放 200%，Qt 逻辑坐标 = 物理坐标 / 2，故窗口 1251x851（含四周 25px 阴影空间）
    this->resize(kWindowWidth, kWindowHeight);
    this->move(kWindowX, kWindowY);

    // 阴影改由 paintEvent 直接画在留白区：不再用 QGraphicsEffect，
    // 避免它叠在自绘背景上或被内容区 mask 裁掉。
    UpdateContentMask();

    // contentWidget 覆盖了窗口大部分区域，把它的鼠标事件转发给主窗口处理拖拽与顶部栏触发
    ui->contentWidget->installEventFilter(this);
    // 不按键也要能收到鼠标移动，用于判断鼠标是否靠近上边界
    ui->contentWidget->setMouseTracking(true);
    this->setMouseTracking(true);

    // 全局按键过滤：全屏时 Esc 由主窗口统一处理（海报墙也会消费按键）。
    if (QCoreApplication::instance())
        QCoreApplication::instance()->installEventFilter(this);

    //主界面背景图：使用柔焦版本，避免卡片发丝线被高对比原图吞掉
    m_backgroundPixmap.load(":/image/background/background_frost.png");
    UpdateBackground();

    // 海报墙（集成自 Demo）：作为主内容填满 contentWidget
    m_posterWall = new wall::PosterWallPage(ui->contentWidget);
    auto *contentLayout = new QVBoxLayout(ui->contentWidget);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);
    contentLayout->addWidget(m_posterWall);

    // 左侧工具栏空白容器：覆盖在海报墙之上，不加入 contentLayout，
    // 因此不挤压画布、不改动背景；几何在 SetSideToolbar 中同步。
    SetSideToolbar();

    // 顶部栏显隐：海报墙的 QGraphicsView 会消费 contentWidget 的鼠标事件，
    // 事件驱动的触发失效，改用定时轮询全局鼠标位置
    m_hoverPollTimer = new QTimer(this);
    m_hoverPollTimer->setInterval(50);
    connect(m_hoverPollTimer, &QTimer::timeout, this, &FoxVision::PollTopBarHover);
    m_hoverPollTimer->start();

    SetTopBar();
    SetLoginOverlay();
    SetVideoInfoOverlay();
    // 播放页最后创建，activate() 时再 raise()，天然盖住其余 Overlay，
    // 但不去 hide 它们：返回时下层视频信息界面原样露出，无需重建。
    SetPlayerPage();
}

//主界面背景：等比缩放到铺满主界面，绘制时居中裁剪超出部分，保证图片不变形
void FoxVision::UpdateBackground()
{
    if (!ui || m_backgroundPixmap.isNull() || m_windowAnimating) {
        return;  // 窗口动画期间跳过重算，动画结束后统一更新
    }
    const QSize target = ui->contentWidget->size();
    if (target.isEmpty() || target == m_backgroundScaledFor) {
        return;
    }
    m_backgroundScaled = m_backgroundPixmap.scaled(target,
                                                   Qt::KeepAspectRatioByExpanding,
                                                   Qt::SmoothTransformation);
    m_backgroundScaledFor = target;
}

// 内容区圆角遮罩只裁内容本身，不裁外面的阴影；最大化/全屏时直接取消。
void FoxVision::UpdateContentMask()
{
    const QSize size = ui->contentWidget->size();
    if (size.isEmpty())
        return;
    if (m_contentMaskFor == size && qFuzzyCompare(m_contentMaskRadius, m_cornerRadius))
        return;

    if (m_cornerRadius <= 0.01) {
        ui->contentWidget->clearMask();
    } else {
        // QBitmap 的 color0=透明、color1=可见；用 alpha 生成真正的圆角 mask。
        QBitmap mask(size);
        mask.fill(Qt::color0);
        QPainter painter(&mask);
        painter.setPen(Qt::NoPen);
        painter.setBrush(Qt::color1);
        painter.drawRoundedRect(QRectF(mask.rect()).adjusted(0.5, 0.5, -0.5, -0.5),
                                m_cornerRadius, m_cornerRadius);
        painter.end();
        ui->contentWidget->setMask(mask);
    }

    m_contentMaskFor = size;
    m_contentMaskRadius = m_cornerRadius;
}

// 正常态只画柔化阴影，留白其余部分保持透明；最大化/动画时才整窗填充。
void FoxVision::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const bool expanded = m_isMaximized || m_isFullScreen;
    if (m_windowAnimating || expanded) {
        QPainterPath path;
        const QRectF bounds = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        path.addRoundedRect(bounds, m_cornerRadius, m_cornerRadius);
        painter.setClipPath(path);

        // 动画期间只填纯色，不重采样大图。
        if (m_windowAnimating || m_backgroundPixmap.isNull()) {
            painter.fillRect(rect(), QColor(0x08, 0x09, 0x0B));
            return;
        }

        const QSize target = rect().size();
        if (m_windowBackgroundScaledFor != target) {
            m_windowBackgroundScaled = m_backgroundPixmap.scaled(
                target, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            m_windowBackgroundScaledFor = target;
        }
        painter.drawPixmap(rect(), m_windowBackgroundScaled,
                           centeredSourceRect(m_windowBackgroundScaled.size(), target));
        return;
    }

    // 从外向内叠加细描边，形成真正渐淡的软阴影，而不是一圈实心黑边。
    const QRectF content = QRectF(ui->contentWidget->geometry());
    painter.setBrush(Qt::NoBrush);
    for (int i = kShadowSteps; i >= 1; --i) {
        const qreal fade = 1.0 - qreal(i) / qreal(kShadowSteps + 1);
        const int alpha = qRound(kShadowMaxAlpha * fade * fade);
        if (alpha <= 0)
            continue;
        painter.setPen(QPen(QColor(0, 0, 0, alpha), 1.0));
        painter.drawRoundedRect(content.adjusted(-i, -i, i, i),
                                m_cornerRadius + i, m_cornerRadius + i);
    }
}

// 顶部栏毛玻璃只采样真实可见的海报墙，而不是被盖住的静态背景图。
// 调用方通过 m_backdropRefreshClock 限频；这里每次采样后重新计时。
void FoxVision::UpdateTitleBarBackdrop()
{
    if (!m_titleBar || m_capturingBackdrop || m_draggingWindow
        || (m_loginOverlay && m_loginOverlay->isOpen())
        || (m_videoInfoOverlay && m_videoInfoOverlay->isOpen())
        || (m_playerTransition && m_playerTransition->isActive())
        || (m_playerPage && m_playerPage->isActive())) {
        return;
    }

    // QWidget::grab() 会同步发送 Resize / LayoutRequest 事件；若不设重入保护，
    // eventFilter() 里再次调用本函数会无限递归直到栈溢出。
    m_capturingBackdrop = true;
    QPixmap strip;
    if (m_posterWall && m_posterWall->width() > 0 && m_posterWall->height() > 0) {
        const int h = qMin(TitleBarMetrics::BarHeight, m_posterWall->height());
        strip = m_posterWall->grab(QRect(0, 0, m_posterWall->width(), h));
    }
    m_capturingBackdrop = false;

    m_titleBar->setBackdropSource(strip, ui->contentWidget->size());
    m_backdropRefreshClock.restart();
}

//顶部栏：覆盖式 Overlay，默认隐藏，鼠标靠近主界面上边界时平滑浮现
void FoxVision::SetSideToolbar()
{
    // 直接挂到 contentWidget 而不加入 contentLayout：
    // 布局仍只管理海报墙，工具栏作为透明 Overlay 浮在其上，互不干扰。
    m_sideToolbar = new SideToolbarWidget(ui->contentWidget);
    m_sideToolbar->syncGeometry(ui->contentWidget->size());
    m_sideToolbar->raise();  // 置于海报墙之上（顶部栏随后创建，仍在其上）

    // 工具栏随画布横向翻阅漂移：相机把「真实平移」通过 panned 送出来，
    // 周期回卷 / 缩放锚点修正 / 动画定位都不算翻阅，因此纵向不动、
    // 斜向只按横向分量移动。连接只在 SetUi() 这一处建立一次。
    if (m_posterWall && m_posterWall->camera()) {
        // 工具栏的通道周期、宽度与相位都由布局参数 + 当前相机状态推导，
        // 因此它严格占据画布预留的那一列，附近的卡片都是完整正方形。
        m_sideToolbar->setWallCamera(m_posterWall->camera());
    }

    // 「书库」小书签：工具栏完全收拢隐藏后才从窗口左边缘滑出。
    m_libraryHandle = new LibraryHandle(ui->contentWidget);
    m_libraryHandle->syncGeometry(ui->contentWidget->size());

    // 顶部收起按钮是唯一入口；点击书库书签反向展开；闭合进度逐帧同步给
    // 工具栏做渐隐收拢；动画结束决定书签的滑入 / 滑出时机。
    connect(m_sideToolbar, &SideToolbarWidget::collapseRequested,
            this, &FoxVision::onToolbarCollapseRequested);
    connect(m_libraryHandle, &LibraryHandle::clicked, this, [this]() {
        if (!m_posterWall || !m_libraryHandle)
            return;
        m_libraryHandle->slideOut();
        m_posterWall->animateChannelClosure(false);
    });
    connect(m_posterWall, &wall::PosterWallPage::closureChanged,
            m_sideToolbar, &SideToolbarWidget::setCollapseProgress);
    connect(m_posterWall, &wall::PosterWallPage::closureFinished,
            this, [this](bool collapsed) {
        if (!m_libraryHandle)
            return;
        if (collapsed)
            m_libraryHandle->slideIn();
        else
            m_libraryHandle->slideOut();
    });
}

void FoxVision::onToolbarCollapseRequested()
{
    if (!m_posterWall)
        return;
    if (m_libraryHandle)
        m_libraryHandle->slideOut();   // 幂等：通常此时书签已隐藏
    m_posterWall->animateChannelClosure(true);
}

// 登录 / 注册交互层：挂在 contentWidget 上，默认隐藏，不参与任何主布局。
void FoxVision::SetLoginOverlay()
{
    m_loginOverlay = new LoginOverlay(ui->contentWidget);
    m_loginOverlay->syncGeometry(ui->contentWidget->size());

    // 头像点击是登录界面的唯一入口，连接只在此处建立一次，避免重复连接。
    connect(m_sideToolbar, &SideToolbarWidget::avatarClicked,
            this, &FoxVision::OpenLogin);

    // 关闭动画结束后恢复顶部栏轮询；主界面完整恢复，其余功能不受影响。
    connect(m_loginOverlay, &LoginOverlay::closed, this, [this]() {
        if (m_hoverPollTimer && !m_hoverPollTimer->isActive())
            m_hoverPollTimer->start();
    });

    // 后端接口预留：当前工程没有账号服务，这里不做任何伪造的认证处理，
    // 仅在需要接入真实实现时把这三个信号连到服务层即可。
}

void FoxVision::OpenLogin()
{
    if (!m_loginOverlay || m_loginOverlay->isOpen())
        return;

    // 登录打开期间顶部栏收起并停掉轮询：既避免毛玻璃抓图与登录快照互相干扰，
    // 也避免每 120ms 的实时模糊挤占滑入动画的帧时间。
    CancelHide();
    if (m_titleBar)
        m_titleBar->conceal();
    if (m_hoverPollTimer)
        m_hoverPollTimer->stop();

    // grab() 会同步触发 Resize / LayoutRequest；沿用顶部栏的重入保护，
    // 让事件过滤在本轮抓图期间跳过 UpdateTitleBarBackdrop()，杜绝递归。
    m_capturingBackdrop = true;
    m_loginOverlay->open();
    m_capturingBackdrop = false;
}

// 视频信息界面：挂在 contentWidget 上，默认隐藏；卡片激活是唯一入口。
void FoxVision::SetVideoInfoOverlay()
{
    m_videoInfoOverlay = new wall::VideoInfoOverlay(ui->contentWidget);
    m_videoInfoOverlay->syncGeometry(ui->contentWidget->size());

    connect(m_posterWall, &wall::PosterWallPage::cardActivated,
            this, &FoxVision::OpenVideoInfo);

    // 关闭动画结束后恢复顶部栏轮询；期间主界面完整恢复，其余功能不受影响。
    connect(m_videoInfoOverlay, &wall::VideoInfoOverlay::closed, this, [this]() {
        if (m_hoverPollTimer && !m_hoverPollTimer->isActive())
            m_hoverPollTimer->start();
    });

    // 播放 / 加入队列只留信号接口，当前工程没有播放服务，不伪造播放状态。
}

void FoxVision::OpenVideoInfo(int id, const QRectF &contentRect)
{
    if (!m_videoInfoOverlay || m_videoInfoOverlay->isOpen()
        || (m_loginOverlay && m_loginOverlay->isOpen())
        || (m_playerTransition && m_playerTransition->isActive())
        || (m_playerPage && m_playerPage->isActive()))
        return;
    const wall::PosterRecord *record = m_posterWall->model()
                                     ? m_posterWall->model()->find(id) : nullptr;
    if (!record)
        return;

    // 与登录面板同样的处理：收起顶部栏、停轮询，避免抓图递归与动画抢帧。
    CancelHide();
    if (m_titleBar)
        m_titleBar->conceal();
    if (m_hoverPollTimer)
        m_hoverPollTimer->stop();

    m_currentCatalogIndex = record->catalogIndex;
    const wall::VideoInfoData data = wall::VideoInfoData::fromRecord(*record);
    // 大封面按设备像素长边挑一个已解码变体（Folia 的尺寸阶梯策略）。
    const int deviceEdge = qRound(qMax(contentRect.width(),
                                       qreal(width()) * 0.35) * 2.0);
    const QPixmap cover = wall::WallCoverLibrary::instance()
                              .pickDisplay(record->coverIndex, deviceEdge);

    m_capturingBackdrop = true;
    m_videoInfoOverlay->openFor(data, cover, contentRect);
    m_capturingBackdrop = false;
}

// 视频播放页面 + 过场动画装配：
// - PlayerPage：完全空白的独立 UI 类，最终视频画面的显示区域（不承载业务逻辑）。
// - PlayerTransition：独立过场动画组件，只管动画状态与绘制，不加载视频。
// - PlayerControlBar：阶段四末渐显的极简控制栏。
// 三者都挂在 contentWidget 上、不加入 contentLayout、不创建独立顶层窗口；
// 主窗口只做装配与状态编排，播放器业务逻辑与 UI 动画逻辑保持分离。
void FoxVision::SetPlayerPage()
{
    m_playerPage = new PlayerPage(ui->contentWidget);
    m_playerPage->syncGeometry(ui->contentWidget->size());

    m_playerControlBar = new PlayerControlBar(ui->contentWidget);
    m_playerControlBar->syncGeometryBar(ui->contentWidget->size());

    m_playerTransition = new PlayerTransition(ui->contentWidget);
    m_playerTransition->syncGeometry(ui->contentWidget->size());

    // 播放按钮是核心点击入口：VideoActionButton(Play)::clicked
    //   -> VideoCoverCard::playRequested()
    //   -> VideoInfoOverlay::playRequested(code)
    //   -> FoxVision::OpenPlayerTransition() 启动连续过场。
    connect(m_videoInfoOverlay, &wall::VideoInfoOverlay::playRequested,
            this, &FoxVision::OpenPlayerTransition);

    // 视频加载状态与动画状态解耦：过场组件在首帧就绪/失败时才发这两个信号，
    // 主窗口据此决定「进入播放页」还是「返回视频信息界面」。
    connect(m_playerTransition, &PlayerTransition::playbackReady,
            this, &FoxVision::OnPlaybackReady);
    connect(m_playerTransition, &PlayerTransition::returnRequested,
            this, &FoxVision::ClosePlayerPage);

    // 播放页左上角退出按钮 -> 启动与进入对称的退出过场，过场结束后回视频信息界面。
    connect(m_playerPage, &PlayerPage::backRequested,
            this, &FoxVision::OpenExitTransition);

    // 播放页显示期间停掉顶部栏轮询，返回后恢复；其余 Overlay 一律保留
    // （不 hide），只由播放页盖住，返回时下层视频信息界面原样露出。
    connect(m_playerPage, &PlayerPage::deactivated, this, [this]() {
        if (m_hoverPollTimer && !m_hoverPollTimer->isActive())
            m_hoverPollTimer->start();
    });
}

void FoxVision::OpenPlayerTransition()
{
    if (!m_playerTransition || m_playerTransition->isActive())
        return;
    if (!m_videoInfoOverlay || !m_videoInfoOverlay->isOpen())
        return;
    if (m_loginOverlay && m_loginOverlay->isOpen())
        return;

    CancelHide();
    if (m_titleBar)
        m_titleBar->conceal();
    if (m_hoverPollTimer)
        m_hoverPollTimer->stop();

    // 进入过场：直接黑屏（有过程）→ 变亮（背景为该视频封面）→ 暗场 → 变黑。
    // 不做卡片放大铺展；封面取当前视频资源套对应的完整封面。
    QPixmap cover = m_videoInfoOverlay->currentCover();
    if (cover.isNull())
        cover.load(wall::VideoCatalog::at(m_currentCatalogIndex).coverPath());
    m_playerTransition->start(cover, PlayerTransition::Mode::Enter);
}

void FoxVision::OpenExitTransition()
{
    if (!m_playerTransition || m_playerTransition->isActive())
        return;
    if (!m_playerPage || !m_playerPage->isActive())
        return;

    // 停止真实播放，但先不隐藏播放页（退出过场黑幕会盖住它，避免闪回详情层）。
    m_playerPage->stopPlayback();
    CancelHide();
    if (m_titleBar)
        m_titleBar->conceal();
    if (m_hoverPollTimer)
        m_hoverPollTimer->stop();

    QPixmap cover(wall::VideoCatalog::at(m_currentCatalogIndex).coverPath());
    if (cover.isNull())
        cover = m_videoInfoOverlay ? m_videoInfoOverlay->currentCover() : QPixmap();
    m_playerTransition->start(cover, PlayerTransition::Mode::Exit);
    // 退出过场结束后 emit returnRequested() -> ClosePlayerPage() 回视频信息界面。
}

void FoxVision::OnPlaybackReady()
{
    if (!m_playerPage)
        return;
    m_playerPage->activate();
    // 加载并播放当前卡片对应的真实视频（进度默认 0，总时长由媒体信号驱动）。
    m_playerPage->loadVideo(wall::VideoCatalog::at(m_currentCatalogIndex).videoPath());
    // 停用旧极简占位控制栏，避免与播放页真实控制条重叠。
    if (m_playerControlBar)
        m_playerControlBar->setReveal(0.0);
}

void FoxVision::ClosePlayerPage()
{
    // 返回原视频信息界面：过场 / 播放页 / 控制栏一起收起，下层详情层原样露出。
    if (m_playerTransition && m_playerTransition->isActive())
        m_playerTransition->cancel();
    if (m_playerControlBar)
        m_playerControlBar->setReveal(0.0);
    if (m_playerPage && m_playerPage->isActive())
        m_playerPage->deactivate();   // deactivated 信号里恢复顶部栏轮询
    else if (m_hoverPollTimer && !m_hoverPollTimer->isActive())
        m_hoverPollTimer->start();
}

void FoxVision::SetTopBar()
{
    m_titleBar = new TitleBarWidget(ui->contentWidget);
    UpdateTitleBarBackdrop();
    m_titleBar->syncGeometry(ui->contentWidget->size());

    // 隐藏延迟定时器：鼠标快速移动时不闪烁
    m_hideDelayTimer = new QTimer(this);
    m_hideDelayTimer->setSingleShot(true);
    m_hideDelayTimer->setInterval(kHideDelayMs);
    connect(m_hideDelayTimer, &QTimer::timeout, this, [this]() {
        if (m_titleBar) {
            m_titleBar->conceal();
        }
    });

    // 顶部栏内鼠标移动 → 统一判断保持显示 / 隐藏
    connect(m_titleBar, &TitleBarWidget::pointerMoved, this, &FoxVision::HandlePointer);

    // 顶部栏背景区域拖拽窗口（按钮区域不会发出此信号，天然隔离）
    connect(m_titleBar, &TitleBarWidget::dragRequested, this, [this](const QPoint &globalPos, bool pressed) {
        if (pressed) {
            m_draggingWindow = true;
            CancelHide();
            if (m_hoverPollTimer)
                m_hoverPollTimer->stop();
            m_dragOffset = globalPos - this->pos();
        } else {
            m_draggingWindow = false;
            this->move(globalPos - m_dragOffset);
            if (m_hoverPollTimer && !m_hoverPollTimer->isActive())
                m_hoverPollTimer->start();
            ScheduleHide();
        }
    });

    // 四个窗口控制按钮
    connect(m_titleBar, &TitleBarWidget::fullScreenRequested, this, &FoxVision::ToggleFullScreen);
    connect(m_titleBar, &TitleBarWidget::minimizeRequested,   this, &FoxVision::MinimizeWindow);
    connect(m_titleBar, &TitleBarWidget::maximizeRequested,   this, &FoxVision::ToggleMaximize);
    connect(m_titleBar, &TitleBarWidget::closeRequested,      this, &FoxVision::CloseWindow);
}

//统一判断：鼠标在触发区或顶部栏内则保持显示，否则延迟隐藏
void FoxVision::HandlePointer(const QPoint &globalPos)
{
    if (!m_titleBar || m_draggingWindow) {
        return;
    }
    const QPoint posInContent = ui->contentWidget->mapFromGlobal(globalPos);
    const bool inTrigger = posInContent.x() >= 0
                        && posInContent.x() <= ui->contentWidget->width()
                        && posInContent.y() >= 0
                        && posInContent.y() <= TitleBarMetrics::TriggerHeight;
    const bool inBar = m_titleBar->isRevealed()
                    && m_titleBar->geometry().contains(posInContent);

    if (inTrigger || inBar) {
        CancelHide();
        m_titleBar->reveal();
    } else {
        ScheduleHide();
    }
}

void FoxVision::ScheduleHide()
{
    // 轮询间隔 50ms、隐藏延迟 130ms。若每次轮询都 restart，
    // 定时器永远到不了 timeout，这就是顶部栏一直显示的根因。
    if (m_hideDelayTimer && !m_hideDelayTimer->isActive()) {
        m_hideDelayTimer->start();
    }
}

//定时轮询全局鼠标位置：海报墙（QGraphicsView）会消费 contentWidget 的鼠标事件，
//原事件驱动的顶部栏触发不再生效，这里每 50ms 检查一次鼠标是否靠近窗口顶部。
void FoxVision::PollTopBarHover()
{
    if (!m_titleBar || !isVisible()
        || (m_loginOverlay && m_loginOverlay->isOpen())
        || (m_videoInfoOverlay && m_videoInfoOverlay->isOpen())) {
        return;
    }
    if (m_draggingWindow) {
        // 拖拽时不再抓图/轮询，避免鼠标移动被毛玻璃采样拖慢。
        return;
    }
    if (m_windowAnimating) {
        // 动画期间顶部栏处于收起状态；冻结画面上再浮现只会造成闪烁。
        ScheduleHide();
        return;
    }

    const QPoint globalPos = QCursor::pos();
    if (!rect().contains(mapFromGlobal(globalPos))) {
        ScheduleHide();  // 鼠标离开窗口
        return;
    }

    const QPoint posInContent = ui->contentWidget->mapFromGlobal(globalPos);
    const bool inTrigger = posInContent.x() >= 0
                        && posInContent.x() <= ui->contentWidget->width()
                        && posInContent.y() >= 0
                        && posInContent.y() <= TitleBarMetrics::TriggerHeight;
    const bool inBar = m_titleBar->isRevealed()
                    && m_titleBar->geometry().contains(posInContent);

    if (inTrigger || inBar) {
        CancelHide();
        // 首次浮现必须取最新画面；显示期间最多每 120ms 刷新一次，
        // 让模糊内容跟随画布，又不让抓图和模糊挤占每一次绘帧。
        if (!m_titleBar->isRevealed()
            || !m_backdropRefreshClock.isValid()
            || m_backdropRefreshClock.elapsed() >= 120) {
            UpdateTitleBarBackdrop();
        }
        m_titleBar->reveal();
    } else {
        ScheduleHide();
    }
}

void FoxVision::CancelHide()
{
    if (m_hideDelayTimer) {
        m_hideDelayTimer->stop();
    }
}

// ============ 旧方案（备份，验收后删除）============
////进入 / 退出全屏
//void FoxVision::ToggleFullScreen()
//{
//    if (m_windowAnimating) {
//        return;  // 动画进行中忽略重复触发
//    }
//
//    if (m_isFullScreen) {
//        // 退出全屏：取消置顶，平滑回到 normal
//        m_isFullScreen = false;
//        ApplyTopMost(false);
//        AnimateWindowTo(m_normalGeometry);
//    } else {
//        // 进入全屏
//        if (!m_isMaximized && !m_isFullScreen) {
//            m_normalGeometry = geometry();
//        }
//        m_isFullScreen = true;
//        m_isMaximized = false;
//        // 全屏后收起顶部栏，鼠标移到顶部再唤起
//        if (m_titleBar) {
//            m_titleBar->conceal();
//        }
//        AnimateWindowTo(screen()->geometry());
//    }
//}
// ============ 当前方案（备份，验收后删除）============
////进入 / 退出全屏
//void FoxVision::ToggleFullScreen()
//{
//    if (m_windowAnimating) {
//        return;  // 动画进行中忽略重复触发
//    }
//
//    if (m_isFullScreen) {
//        // 退出全屏：取消置顶，平滑回到 normal
//        m_isFullScreen = false;
//        ApplyTopMost(false);
//        AnimateWindowTo(m_normalGeometry);
//    } else {
//        // 进入全屏
//        if (!m_isMaximized && !m_isFullScreen) {
//            m_normalGeometry = geometry();
//        }
//        m_isFullScreen = true;
//        m_isMaximized = false;
//        // 全屏后收起顶部栏，鼠标移到顶部再唤起
//        if (m_titleBar) {
//            m_titleBar->conceal();
//        }
//        AnimateWindowTo(screen()->geometry());
//    }
//}
// ============ 冻结快照方案（备份，验收后删除）============
////进入 / 退出全屏
//void FoxVision::ToggleFullScreen()
//{
//    if (m_windowAnimating) {
//        return;
//    }
//
//    if (m_isFullScreen) {
//        m_isFullScreen = false;
//        AnimateWindowTo(m_initialGeometry);
//    } else {
//        m_isFullScreen = true;
//        m_isMaximized = false;
//        AnimateWindowTo(screen()->geometry());
//    }
//}
// ============ 新方案 3：原生窗口状态（参考 QueMusic + QWindowKit）============
// 不再手写窗口几何动画：交给窗口管理器，避免放大过程中出现能看到桌面的空缺。
void FoxVision::ToggleFullScreen()
{
    if (m_windowAnimating)
        return;

    if (m_isFullScreen) {
        m_isFullScreen = false;
        ApplyTopMost(false);

        // 参考 QueMusic 的 prevVisibility：回到进入全屏前的状态。
        if (m_prevWasMaximized) {
            m_isMaximized = true;
            ApplyExpandedLayout(true);
            showMaximized();
        } else {
            m_isMaximized = false;
            ApplyExpandedLayout(false);
            showNormal();
            if (m_normalGeometry.isValid())
                setGeometry(m_normalGeometry);
        }
    } else {
        // 记录进入全屏前的窗口状态和几何，退出时精确还原。
        m_prevWasMaximized = m_isMaximized;
        m_normalGeometry = geometry();
        m_isFullScreen = true;
        m_isMaximized = false;
        ApplyExpandedLayout(true);
        showFullScreen();
        ApplyTopMost(true);
    }

    QTimer::singleShot(0, this, &FoxVision::UpdateWindowState);
}

//最小化：先淡出，再真正最小化
void FoxVision::MinimizeWindow()
{
    if (m_titleBar) {
        m_titleBar->conceal();
    }

    auto *anim = new QPropertyAnimation(this, "windowOpacity", this);
    anim->setDuration(kMinimizeFadeMs);
    anim->setEasingCurve(QEasingCurve::InOutCubic);
    anim->setStartValue(windowOpacity());
    anim->setEndValue(0.0);
    connect(anim, &QPropertyAnimation::finished, this, [this, anim]() {
        anim->deleteLater();
        showMinimized();
        setWindowOpacity(1.0);  // 还原时恢复可见
    });
    anim->start();
}

// ============ 旧方案（备份，验收后删除）============
////最大化 / 还原
//void FoxVision::ToggleMaximize()
//{
//    if (m_windowAnimating) {
//        return;  // 动画进行中忽略重复触发
//    }
//
//    if (m_isMaximized) {
//        // 还原
//        m_isMaximized = false;
//        AnimateWindowTo(m_normalGeometry);
//    } else {
//        // 进入最大化（若之前全屏，则退出全屏）
//        if (!m_isMaximized && !m_isFullScreen) {
//            m_normalGeometry = geometry();
//        }
//        m_isMaximized = true;
//        m_isFullScreen = false;
//        ApplyTopMost(false);  // 从全屏切换过来时取消置顶
//        // 贴合工作区（保留任务栏），而非铺满整个屏幕
//        AnimateWindowTo(screen()->availableGeometry());
//    }
//}
// ============ 当前方案（备份，验收后删除）============
////最大化 / 还原
//void FoxVision::ToggleMaximize()
//{
//    if (m_windowAnimating) {
//        return;  // 动画进行中忽略重复触发
//    }
//
//    if (m_isMaximized) {
//        // 还原
//        m_isMaximized = false;
//        AnimateWindowTo(m_normalGeometry);
//    } else {
//        // 进入最大化（若之前全屏，则退出全屏）
//        if (!m_isMaximized && !m_isFullScreen) {
//            m_normalGeometry = geometry();
//        }
//        m_isMaximized = true;
//        m_isFullScreen = false;
//        ApplyTopMost(false);  // 从全屏切换过来时取消置顶
//        // 贴合工作区（保留任务栏），而非铺满整个屏幕
//        AnimateWindowTo(screen()->availableGeometry());
//    }
//}
// ============ 冻结快照方案（备份，验收后删除）============
////最大化 / 还原
//void FoxVision::ToggleMaximize()
//{
//    if (m_windowAnimating) {
//        return;
//    }
//
//    if (m_isMaximized) {
//        m_isMaximized = false;
//        AnimateWindowTo(m_initialGeometry);
//    } else {
//        m_isMaximized = true;
//        m_isFullScreen = false;
//        // 贴合工作区（保留任务栏），而非铺满整个屏幕
//        AnimateWindowTo(screen()->availableGeometry());
//    }
//}
// ============ 新方案 3：原生窗口状态（参考 QueMusic + QWindowKit）============
// showMaximized()/showNormal() 使用系统动画，最大化还原由窗口管理器记住原始几何。
void FoxVision::ToggleMaximize()
{
    if (m_windowAnimating)
        return;

    if (m_isMaximized) {
        m_isMaximized = false;
        m_isFullScreen = false;
        ApplyTopMost(false);
        ApplyExpandedLayout(false);
        showNormal();
    } else {
        if (!m_isMaximized && !m_isFullScreen)
            m_normalGeometry = geometry();
        m_isMaximized = true;
        m_isFullScreen = false;
        ApplyExpandedLayout(true);
        showMaximized();
    }

    QTimer::singleShot(0, this, &FoxVision::UpdateWindowState);
}

//关闭
void FoxVision::CloseWindow()
{
    close();
}

// ============ 旧方案（备份，验收后删除）============
////平滑动画窗口到目标几何（同时过渡边距与圆角），动画结束后统一同步状态
//void FoxVision::AnimateWindowTo(const QRect &target)
//{
//    if (m_windowAnim) {
//        m_windowAnim->stop();
//        m_windowAnim->deleteLater();
//        m_windowAnim = nullptr;
//    }
//
//    const QRect startGeometry = geometry();
//    const int   startMargin   = ui->rootLayout->contentsMargins().left();
//    const bool  expanded      = m_isMaximized || m_isFullScreen;
//    const int   endMargin     = expanded ? 0 : kShadowMargin;
//    const qreal startRadius   = m_cornerRadius;
//    const qreal endRadius     = expanded ? 0.0 : qreal(kCornerRadius);
//
//    const QSize startContent(startGeometry.width()  - 2 * startMargin,
//                             startGeometry.height() - 2 * startMargin);
//    const QSize endContent(target.width()  - 2 * endMargin,
//                           target.height() - 2 * endMargin);
//    const QSize preScale(qMax(startContent.width(),  endContent.width()),
//                         qMax(startContent.height(), endContent.height()));
//    if (!m_backgroundPixmap.isNull() && preScale.isValid() && !preScale.isEmpty()) {
//        m_backgroundScaled = m_backgroundPixmap.scaled(preScale,
//                                                       Qt::KeepAspectRatioByExpanding,
//                                                       Qt::SmoothTransformation);
//        m_backgroundScaledFor = preScale;
//    }
//
//    m_windowAnimating = true;
//
//    auto *anim = new QVariantAnimation(this);
//    anim->setDuration(kWindowAnimMs);
//    anim->setEasingCurve(QEasingCurve::InOutCubic);
//    anim->setStartValue(0.0);
//    anim->setEndValue(1.0);
//    connect(anim, &QVariantAnimation::valueChanged, this,
//            [this, startGeometry, target, startMargin, endMargin, startRadius, endRadius](const QVariant &value) {
//        const qreal t = value.toReal();
//        setGeometry(QRect(
//            qRound(startGeometry.x() + (target.x() - startGeometry.x()) * t),
//            qRound(startGeometry.y() + (target.y() - startGeometry.y()) * t),
//            qRound(startGeometry.width()  + (target.width()  - startGeometry.width())  * t),
//            qRound(startGeometry.height() + (target.height() - startGeometry.height()) * t)));
//        const int margin = qRound(startMargin + (endMargin - startMargin) * t);
//        ui->rootLayout->setContentsMargins(margin, margin, margin, margin);
//        m_cornerRadius = startRadius + (endRadius - startRadius) * t;
//        ui->contentWidget->update();
//    });
//    connect(anim, &QVariantAnimation::finished, this, [this, anim]() {
//        m_windowAnimating = false;
//        if (m_windowAnim == anim) {
//            m_windowAnim = nullptr;
//        }
//        anim->deleteLater();
//        UpdateWindowState();
//    });
//    m_windowAnim = anim;
//    anim->start();
//}
// ============ 当前方案（备份，验收后删除）============
////平滑动画窗口到目标几何（同时过渡边距与圆角），动画结束后统一同步状态
////优化点：
////  1) 动画期间临时关闭投影：25px 模糊阴影在每帧重算是最耗性能的一环，关掉后几何动画明显更流畅
////  2) 边距仅在数值真正变化时才写入，避免每一帧都触发一次无谓的 relayout
//void FoxVision::AnimateWindowTo(const QRect &target)
//{
//    if (m_windowAnim) {
//        m_windowAnim->stop();
//        m_windowAnim->deleteLater();
//        m_windowAnim = nullptr;
//    }
//
//    const QRect startGeometry = geometry();
//    const int   startMargin   = ui->rootLayout->contentsMargins().left();
//    const bool  expanded      = m_isMaximized || m_isFullScreen;
//    const int   endMargin     = expanded ? 0 : kShadowMargin;
//    const qreal startRadius   = m_cornerRadius;
//    const qreal endRadius     = expanded ? 0.0 : qreal(kCornerRadius);
//
//    // 预缩放背景图到动画期间可能达到的最大 contentWidget 尺寸，
//    // 避免放缩过程中旧图覆盖不住而露出白底（白色边）
//    const QSize startContent(startGeometry.width()  - 2 * startMargin,
//                             startGeometry.height() - 2 * startMargin);
//    const QSize endContent(target.width()  - 2 * endMargin,
//                           target.height() - 2 * endMargin);
//    const QSize preScale(qMax(startContent.width(),  endContent.width()),
//                         qMax(startContent.height(), endContent.height()));
//    if (!m_backgroundPixmap.isNull() && preScale.isValid() && !preScale.isEmpty()) {
//        m_backgroundScaled = m_backgroundPixmap.scaled(preScale,
//                                                       Qt::KeepAspectRatioByExpanding,
//                                                       Qt::SmoothTransformation);
//        m_backgroundScaledFor = preScale;
//    }
//
//    // 优化1：动画期间关闭投影，结束后 UpdateWindowState 会按状态恢复
//    if (m_shadowEffect) {
//        m_shadowEffect->setEnabled(false);
//    }
//
//    m_windowAnimating = true;
//
//    auto *anim = new QVariantAnimation(this);
//    anim->setDuration(kWindowAnimMs);
//    anim->setEasingCurve(QEasingCurve::InOutCubic);  // 两端缓动，柔和
//    anim->setStartValue(0.0);
//    anim->setEndValue(1.0);
//    connect(anim, &QVariantAnimation::valueChanged, this,
//            [this, startGeometry, target, startMargin, endMargin, startRadius, endRadius](const QVariant &value) {
//        const qreal t = value.toReal();
//        // 窗口几何线性插值
//        setGeometry(QRect(
//            qRound(startGeometry.x() + (target.x() - startGeometry.x()) * t),
//            qRound(startGeometry.y() + (target.y() - startGeometry.y()) * t),
//            qRound(startGeometry.width()  + (target.width()  - startGeometry.width())  * t),
//            qRound(startGeometry.height() + (target.height() - startGeometry.height()) * t)));
//        // 边距与圆角同步过渡，消除瞬间跳变
//        const int margin = qRound(startMargin + (endMargin - startMargin) * t);
//        // 优化2：只在边距真正变化时写入，避免每帧触发无谓的 relayout
//        if (margin != ui->rootLayout->contentsMargins().left()) {
//            ui->rootLayout->setContentsMargins(margin, margin, margin, margin);
//        }
//        m_cornerRadius = startRadius + (endRadius - startRadius) * t;
//        ui->contentWidget->update();
//    });
//    connect(anim, &QVariantAnimation::finished, this, [this, anim]() {
//        m_windowAnimating = false;
//        if (m_windowAnim == anim) {
//            m_windowAnim = nullptr;
//        }
//        anim->deleteLater();
//        UpdateWindowState();
//    });
//    m_windowAnim = anim;
//    anim->start();
//}
// ============ 新方案 2：冻结快照 + 固定内容尺寸 ============
//思路：窗口几何逐帧变化，但内容区在动画期间保持原尺寸并由一张快照覆盖；
//      不再逐帧改 rootLayout 边距、圆角或重采样背景，彻底避开海报墙的 relayout。
void FoxVision::AnimateWindowTo(const QRect &target)
{
    if (m_windowAnim) {
        m_windowAnim->stop();
        m_windowAnim->deleteLater();
        m_windowAnim = nullptr;
    }

    // 全屏需要在动画开始时就置顶，否则任务栏会在过渡途中压在窗口上。
    ApplyTopMost(m_isFullScreen);

    const QRect startGeometry = geometry();
    const QSize keepContentSize = ui->contentWidget->size();

    CancelHide();
    if (m_titleBar) {
        m_titleBar->conceal();
    }

    // grab() 会同步触发 resize/layout 事件；沿用毛玻璃采样的重入保护。
    m_capturingBackdrop = true;
    const QPixmap snapshot = ui->contentWidget->grab();
    m_capturingBackdrop = false;

    auto *overlay = new FrozenContentOverlay(this);
    overlay->setGeometry(ui->contentWidget->geometry());
    overlay->setSnapshot(snapshot);
    overlay->raise();
    m_transitionOverlay = overlay;

    // 冻结内容区尺寸：窗口变大时只移动顶层几何，海报墙不参与逐帧布局。
    ui->contentWidget->setFixedSize(keepContentSize);
    ui->contentWidget->setUpdatesEnabled(false);

    m_windowAnimating = true;

    auto *anim = new QVariantAnimation(this);
    anim->setDuration(kWindowAnimMs);
    anim->setEasingCurve(QEasingCurve::OutQuart); // 快速启动、快速落位，减少拖泥带水
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    connect(anim, &QVariantAnimation::valueChanged, this,
            [this, startGeometry, target](const QVariant &value) {
        const qreal t = value.toReal();
        // 只动顶层窗口矩形；不写布局边距、不改圆角、不做背景重采样。
        setGeometry(QRect(
            qRound(startGeometry.x() + (target.x() - startGeometry.x()) * t),
            qRound(startGeometry.y() + (target.y() - startGeometry.y()) * t),
            qRound(startGeometry.width()  + (target.width()  - startGeometry.width())  * t),
            qRound(startGeometry.height() + (target.height() - startGeometry.height()) * t)));
    });
    connect(anim, &QVariantAnimation::finished, this, [this, anim, target]() {
        if (m_windowAnim == anim) {
            m_windowAnim = nullptr;
        }
        anim->deleteLater();

        // 一次性落到精确目标，再解冻内容区并让布局做唯一一次 resize。
        setGeometry(target);
        ui->contentWidget->setUpdatesEnabled(true);
        ui->contentWidget->setMinimumSize(QSize(0, 0));
        ui->contentWidget->setMaximumSize(QSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX));
        if (m_transitionOverlay) {
            m_transitionOverlay->deleteLater();
            m_transitionOverlay = nullptr;
        }
        m_windowAnimating = false;
        UpdateWindowState();
    });
    m_windowAnim = anim;
    anim->start();
}

//全屏时置顶覆盖任务栏（Windows）
void FoxVision::ApplyTopMost(bool on)
{
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(winId());
    SetWindowPos(hwnd, on ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
#else
    Q_UNUSED(on);
#endif
}

//窗口状态变化：同步按钮图标、阴影留白与阴影效果
void FoxVision::ApplyExpandedLayout(bool expanded)
{
    const int margin = expanded ? 0 : kShadowMargin;
    if (ui->rootLayout->contentsMargins().left() != margin)
        ui->rootLayout->setContentsMargins(margin, margin, margin, margin);
    m_cornerRadius = expanded ? 0.0 : qreal(kCornerRadius);
    UpdateContentMask();
}

void FoxVision::UpdateWindowState()
{
    const bool expanded = m_isMaximized || m_isFullScreen;

    if (m_titleBar) {
        m_titleBar->setFullScreen(m_isFullScreen);
        m_titleBar->setMaximized(m_isMaximized);
    }

    ApplyExpandedLayout(expanded);
    ui->rootLayout->activate();  // 立即应用布局，保证后续读取到最终尺寸

    // 窗口状态切换后补齐背景与覆盖层同步
    UpdateBackground();
    if (m_sideToolbar)
        m_sideToolbar->syncGeometry(ui->contentWidget->size());
    if (m_libraryHandle)
        m_libraryHandle->syncGeometry(ui->contentWidget->size());
    if (m_loginOverlay)
        m_loginOverlay->syncGeometry(ui->contentWidget->size());
    if (m_videoInfoOverlay)
        m_videoInfoOverlay->syncGeometry(ui->contentWidget->size());
    if (m_playerPage)
        m_playerPage->syncGeometry(ui->contentWidget->size());
    if (m_playerTransition)
        m_playerTransition->syncGeometry(ui->contentWidget->size());
    if (m_playerControlBar)
        m_playerControlBar->syncGeometryBar(ui->contentWidget->size());
    if (m_titleBar) {
        m_titleBar->syncGeometry(ui->contentWidget->size());
        // 最大化/全屏后顶部栏是收起的，没必要在动画结束这一帧抓图+模糊。
        if (m_titleBar->isRevealed())
            UpdateTitleBarBackdrop();
    }

    ApplyTopMost(m_isFullScreen);
    ui->contentWidget->update();
}

//把 contentWidget 收到的事件交给主窗口处理（集成海报墙后，仅剩尺寸同步）
bool FoxVision::eventFilter(QObject *obj, QEvent *event)
{
    // 登录交互层打开时，Esc 优先关闭登录面板（焦点可能在输入框内）。
    if (m_loginOverlay && m_loginOverlay->isOpen() && event->type() == QEvent::KeyPress) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->key() == Qt::Key_Escape) {
            m_loginOverlay->closePanel();
            return true;
        }
    }

    // 过场动画 / 播放页激活时 Esc 优先返回原视频信息界面：此时详情层仍
    // isOpen()，若不先拦截会被下面的详情 Esc 分支 closePanel() 直接关掉详情。
    const bool playerActive = (m_playerTransition && m_playerTransition->isActive())
                            || (m_playerPage && m_playerPage->isActive());
    if (playerActive && event->type() == QEvent::KeyPress) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->key() == Qt::Key_Escape) {
            ClosePlayerPage();
            return true;
        }
    }

    // 视频信息界面打开时，Esc 优先退出详情，避免被全屏 Esc 或画布抢先消费。
    if (m_videoInfoOverlay && m_videoInfoOverlay->isOpen()
        && event->type() == QEvent::KeyPress) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->key() == Qt::Key_Escape) {
            m_videoInfoOverlay->closePanel();
            return true;
        }
    }

    // 全屏时 Esc 统一由主窗口处理，避免被海报墙的 keyPressEvent 抢先消费。
    if (m_isFullScreen && event->type() == QEvent::KeyPress) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->key() == Qt::Key_Escape) {
            ToggleFullScreen();
            return true;
        }
    }

    if (obj == ui->contentWidget) {
        if (event->type() == QEvent::Resize) {
            // contentWidget 尺寸变化（如全屏/最大化切换边距）时同步圆角遮罩和顶部栏
            if (!m_windowAnimating) {
                UpdateContentMask();
                UpdateBackground();
                if (m_sideToolbar)
                    m_sideToolbar->syncGeometry(ui->contentWidget->size());
                if (m_libraryHandle)
                    m_libraryHandle->syncGeometry(ui->contentWidget->size());
                if (m_loginOverlay)
                    m_loginOverlay->syncGeometry(ui->contentWidget->size());
                if (m_videoInfoOverlay)
                    m_videoInfoOverlay->syncGeometry(ui->contentWidget->size());
                if (m_playerPage)
                    m_playerPage->syncGeometry(ui->contentWidget->size());
                if (m_playerTransition)
                    m_playerTransition->syncGeometry(ui->contentWidget->size());
                if (m_playerControlBar)
                    m_playerControlBar->syncGeometryBar(ui->contentWidget->size());
                if (m_titleBar) {
                    // 快照抓图期间跳过顶部栏采样，避免 grab() 递归。
                    const bool capturing = (m_loginOverlay && m_loginOverlay->isCapturing())
                                        || (m_videoInfoOverlay && m_videoInfoOverlay->isCapturing());
                    if (!capturing)
                        UpdateTitleBarBackdrop();
                    m_titleBar->syncGeometry(ui->contentWidget->size());
                }
            }
        }
        // 注：集成海报墙后，不透明的 PosterWallPage 填满 contentWidget：
        //  - 鼠标事件由海报墙的 QGraphicsView 消费，窗口拖拽改由顶部栏负责，
        //    顶部栏显隐改由 PollTopBarHover() 定时轮询；
        //  - 窗口自身背景由 FoxVision::paintEvent() 绘制，海报墙背景由
        //    PosterWallScene::drawBackground() 绘制柔焦底图。
    }
    return QWidget::eventFilter(obj, event);
}

//鼠标按下：记录鼠标全局位置与窗口左上角的偏移
void FoxVision::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && !m_windowAnimating) {
        m_draggingWindow = true;
        CancelHide();
        if (m_hoverPollTimer)
            m_hoverPollTimer->stop();
        m_dragOffset = event->globalPosition().toPoint() - this->pos();
    }
    QWidget::mousePressEvent(event);
}

//鼠标移动：左键按住时，用当前鼠标位置减去偏移得到新的窗口左上角
void FoxVision::mouseMoveEvent(QMouseEvent *event)
{
    // 只有「由主窗口/顶部栏按下所发起」的拖拽才移动窗口。
    // Overlay 子控件的鼠标移动可能沿父链传播上来，若只判断左键按下，
    // 会用上一次（甚至全零）的 m_dragOffset 把窗口搬到鼠标位置。
    if (m_draggingWindow && (event->buttons() & Qt::LeftButton) && !m_windowAnimating) {
        this->move(event->globalPosition().toPoint() - m_dragOffset);
    }
    QWidget::mouseMoveEvent(event);
}

void FoxVision::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_draggingWindow) {
        m_draggingWindow = false;
        if (m_hoverPollTimer && !m_hoverPollTimer->isActive())
            m_hoverPollTimer->start();
        ScheduleHide();
    }
    QWidget::mouseReleaseEvent(event);
}

//鼠标真正离开窗口时延迟收起顶部栏
void FoxVision::leaveEvent(QEvent *event)
{
    ScheduleHide();
    QWidget::leaveEvent(event);
}

//窗口尺寸变化时同步顶部栏宽度与毛玻璃采样
void FoxVision::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (m_windowAnimating) {
        return;  // 动画期间跳过，动画结束后 UpdateWindowState 统一同步
    }
    UpdateContentMask();
    UpdateBackground();
    if (m_sideToolbar)
        m_sideToolbar->syncGeometry(ui->contentWidget->size());
    if (m_libraryHandle)
        m_libraryHandle->syncGeometry(ui->contentWidget->size());
    if (m_loginOverlay)
        m_loginOverlay->syncGeometry(ui->contentWidget->size());
    if (m_videoInfoOverlay)
        m_videoInfoOverlay->syncGeometry(ui->contentWidget->size());
    if (m_playerPage)
        m_playerPage->syncGeometry(ui->contentWidget->size());
    if (m_playerTransition)
        m_playerTransition->syncGeometry(ui->contentWidget->size());
    if (m_playerControlBar)
        m_playerControlBar->syncGeometryBar(ui->contentWidget->size());
    if (m_titleBar) {
        UpdateTitleBarBackdrop();
        m_titleBar->syncGeometry(ui->contentWidget->size());
    }
}

//窗口失去激活状态时收起顶部栏
void FoxVision::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::WindowDeactivate && m_titleBar) {
        CancelHide();
        m_titleBar->conceal();
    }
}

FoxVision::~FoxVision()
{
    if (QCoreApplication::instance())
        QCoreApplication::instance()->removeEventFilter(this);
    delete ui;
}
