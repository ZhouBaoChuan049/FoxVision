#include "FoxVision.h"
#include "ui_FoxVision.h"
#include <QGraphicsDropShadowEffect>
#include <QVariantAnimation>
#include <QPropertyAnimation>
#include <QParallelAnimationGroup>
#include <QSequentialAnimationGroup>
#include <QEasingCurve>
#include <QScreen>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QHBoxLayout>
#include <QAbstractButton>
#include <QEnterEvent>
#include <QResizeEvent>
#include <QCursor>

namespace {

// 顶部栏尺寸约定
constexpr int kBarHeight     = 32;  // 含上下一共 1px 内边距
constexpr int kButtonWidth   = 35;
constexpr int kButtonHeight  = 30;
constexpr int kButtonSpacing = 16;
constexpr int kButtonRadius  = 10;
constexpr int kRightMargin   = 8;   // 关闭按钮右边界到主界面右边界的距离
constexpr int kCornerRadius  = 8;   // 与主界面圆角保持一致
constexpr int kShowZone      = 8;   // 鼠标进入上边界 8px 内时呼出顶部栏
constexpr int kAnimDuration  = 320; // 顶部栏滑入/滑出动画时长（ms）

// 主界面窗口尺寸与初始位置（200% 缩放下的逻辑坐标）
// 物理可见区域 2402x1601，四周各留 25px 阴影空间
constexpr int kWindowWidth  = 1251;
constexpr int kWindowHeight = 851;
constexpr int kWindowX      = 118;
constexpr int kWindowY      = 48;

constexpr int kShrinkDuration = 300; // 最小化：缩放/移动/淡出时长（ms）
constexpr int kBounceDuration = 160; // 最小化完成后任务栏图标的轻微弹跳时长（ms）

// 顶部栏底座：半透明毛玻璃，顶部两角与主界面 8px 圆角对齐
class TopBar : public QWidget
{
public:
    explicit TopBar(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        // 主界面的白色圆角样式会向下继承，这里显式改回透明，改由 paintEvent 自绘
        setStyleSheet(QStringLiteral("background: transparent; border: none;"));
    }

    // 整体透明度手动绘制，避免子控件上的 QGraphicsOpacityEffect 与父控件阴影效果冲突
    void setBarOpacity(qreal opacity)
    {
        m_opacity = qBound(0.0, opacity, 1.0);
        update();
        // 子控件独立绘制，需要一起重绘才能同步淡入淡出
        const QList<QWidget *> children = findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly);
        for (QWidget *child : children) {
            child->update();
        }
    }
    qreal barOpacity() const { return m_opacity; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setOpacity(m_opacity);
        painter.setRenderHint(QPainter::Antialiasing);

        const qreal r = kCornerRadius;
        QPainterPath path;
        path.moveTo(0, height());
        path.lineTo(0, r);
        path.arcTo(QRectF(0, 0, 2 * r, 2 * r), 180, -90);
        path.lineTo(width() - r, 0);
        path.arcTo(QRectF(width() - 2 * r, 0, 2 * r, 2 * r), 90, -90);
        path.lineTo(width(), height());
        path.closeSubpath();

        // 半透明毛玻璃：低不透明度的深色玻璃，让背景画面透出来
        QLinearGradient gradient(0, 0, 0, height());
        gradient.setColorAt(0.0, QColor(28, 38, 55, 50));
        gradient.setColorAt(1.0, QColor(20, 28, 42, 30));
        painter.fillPath(path, gradient);

        // 顶部高光 + 底部分隔线，营造玻璃边缘质感
        painter.setPen(QPen(QColor(255, 255, 255, 34), 1));
        painter.drawLine(QPointF(kCornerRadius, 0.5), QPointF(width() - kCornerRadius, 0.5));
        painter.setPen(QPen(QColor(255, 255, 255, 26), 1));
        painter.drawLine(QPointF(0, height() - 0.5), QPointF(width(), height() - 0.5));
    }

private:
    qreal m_opacity = 0.0;
};

// 顶部栏控制按钮：悬停时关闭按钮变红，其余按钮变为更不透明的毛玻璃
class TopBarButton : public QAbstractButton
{
public:
    enum Kind { FullScreen, Minimize, Maximize, Close };

    explicit TopBarButton(Kind kind, QWidget *parent = nullptr)
        : QAbstractButton(parent)
        , m_kind(kind)
    {
        setFixedSize(kButtonWidth, kButtonHeight);
        setFocusPolicy(Qt::NoFocus);
        setStyleSheet(QStringLiteral("background: transparent; border: none;"));
    }

protected:
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    void enterEvent(QEnterEvent *event) override
#else
    void enterEvent(QEvent *event) override
#endif
    {
        QAbstractButton::enterEvent(event);
        update();
    }

    void leaveEvent(QEvent *event) override
    {
        QAbstractButton::leaveEvent(event);
        update();
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        // 跟随顶部栏整体淡入淡出
        const TopBar *bar = static_cast<const TopBar *>(parentWidget());
        painter.setOpacity(bar ? bar->barOpacity() : 1.0);

        const bool hovered = underMouse();

        if (hovered) {
            // 关闭按钮：悬停变 #E54340；其余按钮：更不透明一点的玻璃
            painter.setPen(Qt::NoPen);
            painter.setBrush(m_kind == Close ? QColor(0xE5, 0x43, 0x40)
                                             : QColor(255, 255, 255, 52));
            painter.drawRoundedRect(rect(), kButtonRadius, kButtonRadius);
        }

        // 深色玻璃上使用浅色图标，保证可读性
        const QColor iconColor = (m_kind == Close && hovered)
                ? QColor(255, 255, 255)
                : QColor(238, 243, 250, 235);
        QPen pen(iconColor, 1.6);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);

        const QPointF c(width() / 2.0, height() / 2.0);
        const qreal s = 5.5;

        switch (m_kind) {
        case Close:
            painter.drawLine(c + QPointF(-s, -s), c + QPointF(s, s));
            painter.drawLine(c + QPointF(-s, s), c + QPointF(s, -s));
            break;
        case Minimize:
            painter.drawLine(c + QPointF(-s, 0), c + QPointF(s, 0));
            break;
        case Maximize:
            painter.drawRect(QRectF(c.x() - s, c.y() - s, 2 * s, 2 * s));
            break;
        case FullScreen: {
            // 四角括号表示全屏
            const qreal half = 6.5;
            const qreal arm  = 4.5;
            painter.drawLine(c + QPointF(-half, -half + arm), c + QPointF(-half, -half));
            painter.drawLine(c + QPointF(-half, -half), c + QPointF(-half + arm, -half));
            painter.drawLine(c + QPointF(half - arm, -half), c + QPointF(half, -half));
            painter.drawLine(c + QPointF(half, -half), c + QPointF(half, -half + arm));
            painter.drawLine(c + QPointF(-half, half - arm), c + QPointF(-half, half));
            painter.drawLine(c + QPointF(-half, half), c + QPointF(-half + arm, half));
            painter.drawLine(c + QPointF(half - arm, half), c + QPointF(half, half));
            painter.drawLine(c + QPointF(half, half), c + QPointF(half, half - arm));
            break;
        }
        }
    }

private:
    Kind m_kind;
};

// 最小化动画的轻量代理窗口：只绘制一张窗口截图，避免真实窗口逐帧重排
class MinimizeOverlay : public QWidget
{
public:
    explicit MinimizeOverlay(const QPixmap &snapshot, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_snapshot(snapshot)
    {
        setWindowFlags(Qt::Tool | Qt::FramelessWindowHint);
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_ShowWithoutActivating);
    }

    void setOverlayOpacity(qreal opacity)
    {
        m_opacity = qBound(0.0, opacity, 1.0);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.setOpacity(m_opacity);
        painter.drawPixmap(rect(), m_snapshot);
    }

private:
    QPixmap m_snapshot;
    qreal m_opacity = 1.0;
};

} // namespace

FoxVision::FoxVision(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::FoxVision)
    , m_topBar(nullptr)
    , m_topBarAnim(nullptr)
    , m_topBarTargetVisible(false)
    , m_minimizeAnimating(false)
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
    this->setFixedSize(kWindowWidth, kWindowHeight);
    this->move(kWindowX, kWindowY);

    //阴影效果
    QGraphicsDropShadowEffect* shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(25);
    shadow->setOffset(0, 3);
    shadow->setColor(QColor(0, 0, 0, 110));
    ui->contentWidget->setGraphicsEffect(shadow);

    // contentWidget 覆盖了窗口大部分区域，把它的鼠标事件转发给主窗口处理拖拽
    ui->contentWidget->installEventFilter(this);
    // 不按键也要能收到鼠标移动，用于判断鼠标是否靠近上边界
    ui->contentWidget->setMouseTracking(true);
    this->setMouseTracking(true);

    //主界面背景图
    m_backgroundPixmap.load(":/image/background/background.png");
    UpdateBackground();

    SetTopBar();
}

//主界面背景：等比缩放到铺满主界面，绘制时居中裁剪超出部分，保证图片不变形
void FoxVision::UpdateBackground()
{
    if (!ui || m_backgroundPixmap.isNull()) {
        return;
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

//顶部栏：默认隐藏，鼠标靠近主界面上边界时出现
void FoxVision::SetTopBar()
{
    m_topBar = new TopBar(ui->contentWidget);
    // 初始位于可视区域上方并完全透明
    m_topBar->setGeometry(0, -kBarHeight, ui->contentWidget->width(), kBarHeight);

    QHBoxLayout *layout = new QHBoxLayout(m_topBar);
    layout->setContentsMargins(0, 1, kRightMargin, 1); // 按钮高 60，栏高 62
    layout->setSpacing(kButtonSpacing);
    layout->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    // 从右到左依次为：关闭、最大化、最小化、进入全屏
    TopBarButton *fullScreenBtn = new TopBarButton(TopBarButton::FullScreen, m_topBar);
    TopBarButton *minimizeBtn   = new TopBarButton(TopBarButton::Minimize, m_topBar);
    TopBarButton *maximizeBtn   = new TopBarButton(TopBarButton::Maximize, m_topBar);
    TopBarButton *closeBtn      = new TopBarButton(TopBarButton::Close, m_topBar);
    layout->addWidget(fullScreenBtn);
    layout->addWidget(minimizeBtn);
    layout->addWidget(maximizeBtn);
    layout->addWidget(closeBtn);

    connect(fullScreenBtn, &QAbstractButton::clicked, this, &FoxVision::OnFullScreenClicked);
    connect(minimizeBtn, &QAbstractButton::clicked, this, &FoxVision::OnMinimizeClicked);
    connect(maximizeBtn, &QAbstractButton::clicked, this, &FoxVision::OnMaximizeClicked);
    connect(closeBtn, &QAbstractButton::clicked, this, &FoxVision::OnCloseClicked);

    // 入场/退场动画：同一个进度值同时驱动垂直位移与透明度
    m_topBarAnim = new QVariantAnimation(this);
    m_topBarAnim->setDuration(kAnimDuration);
    m_topBarAnim->setEasingCurve(QEasingCurve::OutCubic); // 平滑减速，无弹跳
    connect(m_topBarAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        if (!m_topBar) {
            return;
        }
        const qreal t = value.toReal();
        static_cast<TopBar *>(m_topBar)->setBarOpacity(t);
        m_topBar->move(0, qRound(-kBarHeight * (1.0 - t)));
    });
    // 动画结束后落到最终状态
    connect(m_topBarAnim, &QVariantAnimation::finished, this, [this]() {
        if (!m_topBar) {
            return;
        }
        if (m_topBarTargetVisible) {
            m_topBar->move(0, 0);
            static_cast<TopBar *>(m_topBar)->setBarOpacity(1.0);
        } else {
            m_topBar->hide();
            m_topBar->move(0, -kBarHeight);
            static_cast<TopBar *>(m_topBar)->setBarOpacity(0.0);
        }
    });

    m_topBar->hide();
}

//顶部栏滑入：从可视区域上方平滑下移并渐显
void FoxVision::ShowTopBar()
{
    if (!m_topBar || (m_topBarTargetVisible && m_topBar->y() == 0)) {
        return;
    }
    m_topBarTargetVisible = true;
    m_topBarAnim->stop();

    if (!m_topBar->isVisible()) {
        m_topBar->move(0, -kBarHeight);
        static_cast<TopBar *>(m_topBar)->setBarOpacity(0.0);
        m_topBar->show();
    }
    m_topBar->raise();

    // 从当前透明度继续，保证中途反向时也平滑
    m_topBarAnim->setStartValue(static_cast<TopBar *>(m_topBar)->barOpacity());
    m_topBarAnim->setEndValue(1.0);
    m_topBarAnim->start();
}

//顶部栏滑出：向上平滑移出可视区域并渐隐
void FoxVision::HideTopBar()
{
    if (!m_topBar || !m_topBar->isVisible() || !m_topBarTargetVisible) {
        return;
    }
    m_topBarTargetVisible = false;
    m_topBarAnim->stop();

    m_topBarAnim->setStartValue(static_cast<TopBar *>(m_topBar)->barOpacity());
    m_topBarAnim->setEndValue(0.0);
    m_topBarAnim->start();
}

//窗口控制按钮：关闭主界面
void FoxVision::OnCloseClicked()
{
    this->close();
}

//窗口控制按钮：最小化（缩入任务栏图标并渐隐，结束后图标轻微弹跳）
void FoxVision::OnMinimizeClicked()
{
    if (m_minimizeAnimating) {
        return;
    }

    // 1. 截取当前窗口外观并先显示代理窗口，确认画面就绪后再隐藏真实窗口，
    //    避免“先隐藏后显示”导致的一帧桌面/黑屏闪烁
    const QPixmap snapshot = grab();
    const QRect startRect = geometry();

    // 不挂到主窗口下，确保主窗口隐藏时代理窗口仍能正常显示
    MinimizeOverlay *overlay = new MinimizeOverlay(snapshot);
    overlay->setGeometry(startRect);
    overlay->show();
    overlay->raise();
    overlay->repaint(); // 同步完成首帧绘制，杜绝映射瞬间的空窗口
    hide();

    // 2. 收缩终点：屏幕底部任务栏中央的应用图标位置
    QScreen *scr = screen();
    if (!scr) {
        scr = QGuiApplication::primaryScreen();
    }
    const QRect screenRect = scr ? scr->geometry() : startRect;
    const QSize endSize(56, 36);
    const QPoint iconCenter(screenRect.center().x(), screenRect.bottom() - 12);
    const QRect endRect(iconCenter.x() - endSize.width() / 2,
                        iconCenter.y() - endSize.height() / 2,
                        endSize.width(), endSize.height());

    QSequentialAnimationGroup *sequence = new QSequentialAnimationGroup(overlay);

    // 阶段一：整体缩放 + 向任务栏移动 + 逐渐淡出
    QParallelAnimationGroup *shrinkPhase = new QParallelAnimationGroup;
    QPropertyAnimation *shrink = new QPropertyAnimation(overlay, "geometry");
    shrink->setDuration(kShrinkDuration);
    shrink->setEasingCurve(QEasingCurve::InOutCubic);
    shrink->setStartValue(startRect);
    shrink->setEndValue(endRect);

    QVariantAnimation *fadeOut = new QVariantAnimation;
    fadeOut->setDuration(kShrinkDuration);
    fadeOut->setEasingCurve(QEasingCurve::InOutCubic);
    fadeOut->setStartValue(1.0);
    fadeOut->setEndValue(0.7); // 保留一定可见度，供落点弹跳反馈
    connect(fadeOut, &QVariantAnimation::valueChanged, overlay, [overlay](const QVariant &value) {
        overlay->setOverlayOpacity(value.toReal());
    });

    shrinkPhase->addAnimation(shrink);
    shrinkPhase->addAnimation(fadeOut);

    // 阶段二：到达图标位置后，轻微上跳一次并淡出，模拟 Dock 图标弹跳
    QParallelAnimationGroup *bouncePhase = new QParallelAnimationGroup;
    QPropertyAnimation *bounce = new QPropertyAnimation(overlay, "geometry");
    bounce->setDuration(kBounceDuration);
    bounce->setEasingCurve(QEasingCurve::InOutQuad);
    bounce->setKeyValueAt(0.0, endRect);
    bounce->setKeyValueAt(0.45, endRect.translated(0, -10));
    bounce->setKeyValueAt(1.0, endRect);

    QVariantAnimation *fadeEnd = new QVariantAnimation;
    fadeEnd->setDuration(kBounceDuration);
    fadeEnd->setEasingCurve(QEasingCurve::InQuad);
    fadeEnd->setStartValue(0.7);
    fadeEnd->setEndValue(0.0);
    connect(fadeEnd, &QVariantAnimation::valueChanged, overlay, [overlay](const QVariant &value) {
        overlay->setOverlayOpacity(value.toReal());
    });

    bouncePhase->addAnimation(bounce);
    bouncePhase->addAnimation(fadeEnd);

    sequence->addAnimation(shrinkPhase);
    sequence->addAnimation(bouncePhase);

    // 3. 缩放/移动/淡出结束的同一时刻才真正最小化，
    //    先置零窗口透明度，避免原生最小化切换时露出一帧完整窗口
    connect(shrinkPhase, &QParallelAnimationGroup::finished, this, [this]() {
        setWindowOpacity(0.0);
        showMinimized();
        setWindowOpacity(1.0);
    });

    m_minimizeAnimating = true;
    connect(sequence, &QSequentialAnimationGroup::finished, this, [this, overlay]() {
        // 弹跳结束后再移除代理窗口，图标出现与消失之间没有空档
        overlay->deleteLater();
        m_minimizeAnimating = false;
    });
    sequence->start();
}

//窗口控制按钮：最大化 / 还原
void FoxVision::OnMaximizeClicked()
{
    if (isMaximized()) {
        showNormal();
        setFixedSize(kWindowWidth, kWindowHeight);
        move(kWindowX, kWindowY);
    } else {
        // 窗口默认固定尺寸，最大化前需解除尺寸限制
        setMinimumSize(0, 0);
        setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
        showMaximized();
    }
}

//窗口控制按钮：进入全屏 / 退出全屏
void FoxVision::OnFullScreenClicked()
{
    if (isFullScreen()) {
        showNormal();
        setFixedSize(kWindowWidth, kWindowHeight);
        move(kWindowX, kWindowY);
    } else {
        setMinimumSize(0, 0);
        setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
        showFullScreen();
    }
}

//把 contentWidget 收到的鼠标事件交给主窗口的拖拽逻辑
bool FoxVision::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == ui->contentWidget) {
        if (event->type() == QEvent::Paint) {
            // 主界面背景自绘：8px 圆角裁剪 + 白底 + 等比铺满的背景图
            UpdateBackground();
            QPainter painter(ui->contentWidget);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setRenderHint(QPainter::SmoothPixmapTransform);

            const QRect area = ui->contentWidget->rect();
            QPainterPath clipPath;
            clipPath.addRoundedRect(QRectF(area), kCornerRadius, kCornerRadius);
            painter.setClipPath(clipPath);
            painter.fillRect(area, Qt::white); // 图片缺失时仍保持白色界面
            if (!m_backgroundScaled.isNull()) {
                // 居中裁剪，保证图片铺满主界面且不挤压变形
                const int x = (m_backgroundScaled.width() - area.width()) / 2;
                const int y = (m_backgroundScaled.height() - area.height()) / 2;
                painter.drawPixmap(0, 0, m_backgroundScaled, x, y, area.width(), area.height());
            }
        } else if (event->type() == QEvent::MouseButtonPress) {
            mousePressEvent(static_cast<QMouseEvent *>(event));
        } else if (event->type() == QEvent::MouseMove) {
            QMouseEvent *mouseEvent = static_cast<QMouseEvent *>(event);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
            const QPoint pos = mouseEvent->position().toPoint();
#else
            const QPoint pos = mouseEvent->pos();
#endif
            // 鼠标贴近主界面上边界时呼出顶部栏，离开顶部区域后收起
            if (pos.y() <= kShowZone) {
                if (!m_topBarTargetVisible) {
                    ShowTopBar();
                }
            } else if (m_topBarTargetVisible && pos.y() > kBarHeight) {
                HideTopBar();
            }
            mouseMoveEvent(mouseEvent);
        }
    }
    return QWidget::eventFilter(obj, event);
}

//鼠标按下：记录鼠标全局位置与窗口左上角的偏移
void FoxVision::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        m_dragOffset = event->globalPosition().toPoint() - this->pos();
#else
        m_dragOffset = event->globalPos() - this->pos();
#endif
    }
    QWidget::mousePressEvent(event);
}

//鼠标移动：左键按住时，用当前鼠标位置减去偏移得到新的窗口左上角
void FoxVision::mouseMoveEvent(QMouseEvent *event)
{
    if (event->buttons() & Qt::LeftButton) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        this->move(event->globalPosition().toPoint() - m_dragOffset);
#else
        this->move(event->globalPos() - m_dragOffset);
#endif
    }
    QWidget::mouseMoveEvent(event);
}

//鼠标真正离开窗口时收起顶部栏（移入子控件时不算离开）
void FoxVision::leaveEvent(QEvent *event)
{
    if (m_topBar && !rect().contains(mapFromGlobal(QCursor::pos()))) {
        HideTopBar();
    }
    QWidget::leaveEvent(event);
}

//窗口尺寸变化时同步顶部栏宽度
void FoxVision::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (m_topBar) {
        // 只改宽度，保留当前纵向位置（隐藏时为 -kBarHeight）
        m_topBar->resize(ui->contentWidget->width(), kBarHeight);
    }
    UpdateBackground();
}

FoxVision::~FoxVision()
{
    delete ui;
}
