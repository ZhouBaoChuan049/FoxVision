#include "SideToolbar.h"

#include "SideToolButton.h"
#include "SideUserBadge.h"
#include "ToolbarIcons.h"
#include "core/WallCameraController.h"
#include "core/WallLayoutEngine.h"

#include <QButtonGroup>
#include <QCoreApplication>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QRandomGenerator>
#include <QtMath>
#include <cmath>

namespace {

// 以 #232124 为基准的轻度横向渐变：三档都只在该色周围浮动 3 个色阶，
// 左端略亮、中点回到基色、右端略暗，避免出现明显色带或偏色。
//   #262428 -> #232124 -> #201E21
const QColor kGradientLeft (0x26, 0x24, 0x28);
const QColor kGradientMid  (0x23, 0x21, 0x24);
const QColor kGradientRight(0x20, 0x1E, 0x21);

// 顶部留出 42px：让开 32px 的顶部栏，避免浮现时盖住星形按钮。
constexpr int kSideInset   = 10;
constexpr int kTopInset    = 42;
constexpr int kBottomInset = 18;
constexpr int kRowSpacing  = 12;   // 组间节奏；组内（导航列、功能行）另用更紧的间距

// Creator 的浅青绿强调色：只在图标/文字与选中态淡色底纹上出现。
const QColor kCreatorAccent(0x83, 0xCE, 0xBE);

// --- 工具栏嵌入无限画布 ---------------------------------------------------
// 工具栏是画布世界里的一列：屏幕 x = 基准 + 横向世界累计平移，1:1 线性同向。
// 不再用正弦摆动（方向会反转），也不再软钳制（会卡在边缘）：
// 用户往一个方向翻，工具栏就跟着往那个方向走，越出内容区边界后自然被裁掉。
//
// 布局在每个大单元末尾预留了一条比工具栏更宽的竖直通道，通道间距（世界单位）
// 是画布平铺周期的整数分之一；换算成屏幕像素就是工具栏的平铺周期 span。
// 工具栏宽度取「工具栏宽 × zoom」并相对通道起点内缩 channelInset()，
// 因此它永远居中落在预留通道上，两侧各留一段空隙，
// 附近的卡片必然是完整的正方形，不会被切断或贴住工具栏。

} // namespace

SideToolbarWidget::SideToolbarWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("SideToolbarWidget"));
    setAutoFillBackground(false);
    // 整体透明度：收拢时与画布通道同步渐隐，不引入额外的宽度动画。
    m_opacity = new QGraphicsOpacityEffect(this);
    m_opacity->setOpacity(1.0);
    setGraphicsEffect(m_opacity);
    m_grainTile = makeGrainTile();
    buildUi();
    // 已有可交互组件：工具栏区域内接管鼠标事件，区域外仍是画布。
    setInteractive(true);
}

QPixmap SideToolbarWidget::makeGrainTile() const
{
    // 64x64 确定性噪点，alpha 极低（0~13），只提供细腻颗粒感，
    // 不引入可见彩色噪点；固定种子保证每次启动纹理一致。
    constexpr int kTile = 64;
    QImage image(kTile, kTile, QImage::Format_ARGB32);
    image.fill(Qt::transparent);

    QRandomGenerator rng(0x5EED1234u);
    for (int y = 0; y < kTile; ++y) {
        for (int x = 0; x < kTile; ++x) {
            const int a = rng.bounded(0, 14);
            if (a <= 0)
                continue;
            const bool light = (rng.bounded(2) == 0);
            image.setPixelColor(x, y, light ? QColor(255, 255, 255, a)
                                            : QColor(0, 0, 0, a));
        }
    }
    return QPixmap::fromImage(image);
}

void SideToolbarWidget::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(kSideInset, kTopInset, kSideInset, kBottomInset);
    root->setSpacing(kRowSpacing);

    // 1) 顶部收起侧栏按钮（参考图标：竖向虚线 + 左右相向箭头），微圆角方形
    auto *topRow = new QHBoxLayout;
    topRow->setContentsMargins(0, 0, 0, 0);
    topRow->setSpacing(0);
    auto *collapse = new SideToolButton(ToolbarIcon::Collapse, QString(),
                                        SideToolButton::Style::Icon, this);
    collapse->setObjectName(QStringLiteral("toolbarCollapse"));
    collapse->setCornerRadius(11.0);
    // 唯一的收拢入口：主窗口收到后启动「工具栏隐藏 + 两侧卡片合拢 + 书库书签滑出」。
    connect(collapse, &QAbstractButton::clicked,
            this, &SideToolbarWidget::collapseRequested);
    topRow->addStretch(1);
    topRow->addWidget(collapse);
    topRow->addStretch(1);
    root->addLayout(topRow);

    // 2) 三个竖排文字导航按钮，互斥选中，默认 FoxVision。
    //    组内用紧凑间距（4px）聚成一组，与上下区域之间再用根布局的大间距拉开——
    //    紧组、疏隔的节奏比全程同距更符合布局准则。
    m_navGroup = new QButtonGroup(this);
    m_navGroup->setExclusive(true);

    auto *navCol = new QVBoxLayout;
    navCol->setContentsMargins(0, 0, 0, 0);
    navCol->setSpacing(4);

    auto addNav = [this, navCol](const QString &name, const QString &objectName) {
        auto *button = new SideToolButton(ToolbarIcon::None, name,
                                          SideToolButton::Style::VerticalText,
                                          this, /*checkable=*/true);
        button->setObjectName(objectName);
        m_navGroup->addButton(button);
        navCol->addWidget(button, 0, Qt::AlignHCenter);
        return button;
    };
    auto *fox = addNav(QStringLiteral("FoxVision"), QStringLiteral("navFox"));
    addNav(QStringLiteral("Mine"), QStringLiteral("navMine"));
    addNav(QStringLiteral("Admin"), QStringLiteral("navAdmin"));
    fox->setChecked(true);
    root->addLayout(navCol);

    root->addStretch(1);

    // 3) Create：纯竖排文字（与上方三个导航完全一致的字体/字号），青绿强调，
    //    无图标；与导航共用互斥组。
    auto *creator = new SideToolButton(ToolbarIcon::None, QStringLiteral("Create"),
                                       SideToolButton::Style::VerticalText,
                                       this, /*checkable=*/true);
    creator->setAccentColor(kCreatorAccent);
    creator->setObjectName(QStringLiteral("navCreator"));
    m_navGroup->addButton(creator);
    root->addWidget(creator, 0, Qt::AlignHCenter);

    root->addStretch(1);

    // 4) 用户信息：圆形头像 + 用户名，整体可点击（后续接入个人信息页）
    m_userBadge = new SideUserBadge(this);
    m_userBadge->setName(QStringLiteral("晓此方"));
    // 示例头像替换为项目提供的默认用户头像（QRC 资源，非绝对路径）
    const QPixmap avatar(QStringLiteral(":/image/head/user.png"));
    if (!avatar.isNull())
        m_userBadge->setAvatar(avatar);
    // 点击头像 → 打开登录 / 注册交互层（连接只在此处建立一次）
    connect(m_userBadge, &SideUserBadge::clicked,
            this, &SideToolbarWidget::avatarClicked);
    root->addWidget(m_userBadge, 0, Qt::AlignHCenter);

    // 5) 功能按钮：搜索 / 设置并排，窗口布局 / 更多并排。
    //    两行同属一个功能组，用子列紧凑排列（8px），与上方用户区用根间距隔开。
    auto *funcCol = new QVBoxLayout;
    funcCol->setContentsMargins(0, 0, 0, 0);
    funcCol->setSpacing(8);
    auto addFunctionRow = [this, funcCol](ToolbarIcon first, ToolbarIcon second) {
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(6);
        auto *a = new SideToolButton(first, QString(), SideToolButton::Style::Icon, this);
        auto *b = new SideToolButton(second, QString(), SideToolButton::Style::Icon, this);
        row->addWidget(a, 1);
        row->addWidget(b, 1);
        funcCol->addLayout(row);
    };
    addFunctionRow(ToolbarIcon::Search, ToolbarIcon::Settings);
    addFunctionRow(ToolbarIcon::Layout, ToolbarIcon::More);
    root->addLayout(funcCol);
}

qreal SideToolbarWidget::toolbarSpan(qreal contentWidth) const
{
    Q_UNUSED(contentWidth)
    // 屏幕周期 = 布局通道间距 × zoom；与画布平铺周期成整数倍关系，
    // 因此相机回卷前后工具栏落在同一条通道上。
    const qreal z = m_wallCamera ? qMax(0.01, m_wallCamera->zoom()) : 1.0;
    return wall::WallLayoutEngine::channelSpacing() * z;
}

qreal SideToolbarWidget::channelWidth() const
{
    // 屏幕宽度 = 工具栏世界宽 × zoom（不是整条通道宽）：通道比工具栏宽，
    // 两侧留出的空隙正是参考图标注的「工具栏左右到卡片有一定的空隙」。
    const qreal z = m_wallCamera ? qMax(0.01, m_wallCamera->zoom()) : 1.0;
    return wall::WallLayoutEngine::toolbarWidth() * z;
}

void SideToolbarWidget::setWallCamera(wall::WallCameraController *camera)
{
    m_wallCamera = camera;
    if (m_wallCamera) {
        // 只连接一次：相机每次变换都会发，工具栏据此在同一帧对齐到世界通道。
        connect(m_wallCamera, &wall::WallCameraController::viewChanged,
                this, &SideToolbarWidget::onCameraViewChanged, Qt::UniqueConnection);
    }
    onCameraViewChanged();
}

void SideToolbarWidget::onCameraViewChanged()
{
    if (!m_wallCamera || m_contentSize.isEmpty())
        return;

    const qreal z = qMax(0.01, m_wallCamera->zoom());
    const qreal span = toolbarSpan(m_contentSize.width());
    if (span <= 1.0)
        return;

    const qreal vpW = m_wallCamera->viewportSize().width();
    const qreal centerX = m_wallCamera->center().x();
    // 取最靠近视口中心的那条世界通道，工具栏在通道内居中（内缩 inset），
    // 于是工具栏左右两侧与卡片之间各留一段空隙。
    const qreal channelX = wall::WallLayoutEngine::channelNear(centerX)
                         + wall::WallLayoutEngine::channelInset();
    const qreal screenX = vpW / 2.0 + (channelX - centerX) * z;

    // toolbarScreenX() = base + wrapToCentered(m_pannedX, span)，反解相位。
    qreal phase = std::fmod(screenX - SideToolbarMetrics::LeftMargin + span / 2.0, span);
    if (phase < 0.0)
        phase += span;
    m_pannedX = phase - span / 2.0;

    applyGeometry(m_contentSize);
}

qreal SideToolbarWidget::toolbarScreenX(qreal contentWidth) const
{
    if (contentWidth <= 1.0)
        return SideToolbarMetrics::LeftMargin;

    const qreal span = toolbarSpan(contentWidth);
    const qreal baseX = SideToolbarMetrics::LeftMargin;
    // 把累计横向平移按 span 取模，且把零点移到静止基准：
    //   m_pannedX = 0  -> x = baseX（保持原有几何）
    //   m_pannedX > 0  -> x 线性增大（跟随画布同向），移出右边界后回卷
    //   m_pannedX < 0  -> x 线性减小（反向同样跟手），移出左边界后回卷
    qreal phase = std::fmod(m_pannedX + span / 2.0, span);
    if (phase < 0.0)
        phase += span;
    return baseX - span / 2.0 + phase;
}

void SideToolbarWidget::syncGeometry(const QSize &contentSize)
{
    // 窗口尺寸 / 状态变化：换基准尺寸后由相机重新对齐到世界通道，
    // 工具栏宽度与相位都自动适配，不会突然跳位或弹回基准位置。
    m_contentSize = contentSize;
    onCameraViewChanged();
    applyGeometry(contentSize);
}

void SideToolbarWidget::applyGeometry(const QSize &contentSize)
{
    // channelWidth() = toolbarWidth()*zoom，而 toolbarWidth() 随通道闭合插值到 0，
    // 所以工具栏宽度天然跟着合拢动画收窄，无需第二套宽度动画。
    const int w = qMax(0, qRound(channelWidth()));
    const int h = qMax(0, contentSize.height());
    // 不做任何钳制：越出内容区边界就由父控件自然裁掉，实现「看不到这个窗口」。
    const QRect target(qRound(toolbarScreenX(contentSize.width())),
                       SideToolbarMetrics::Top, w, h);
    if (geometry() != target)
        setGeometry(target);   // 几何没变就跳过，避免多余重绘
}

void SideToolbarWidget::setCollapseProgress(qreal progress)
{
    const qreal c = qBound(0.0, progress, 1.0);
    if (qFuzzyCompare(m_collapse, c))
        return;
    m_collapse = c;

    if (m_opacity)
        m_opacity->setOpacity(1.0 - c);

    // 布局的 minimumSize 会阻止 QWidget 缩到 0 宽；收拢期间冻结布局，
    // 子控件保持原位被父控件裁掉，配合整体渐隐形成干净的「合上」效果。
    // ⚠️ 解冻不能在旧几何上直接 activate()：那时 widget 还停留在收拢/展开
    // 动画的中间宽度，布局会按那个窄内容区重排，子控件被永久压小且整体偏左
    // （按钮 44→39、居中偏移 10px）。必须先把几何落到最终宽度，再清空
    // 布局缓存完整重排一次，保证展开后与收拢前逐像素一致。
    bool restoredLayout = false;
    if (QLayout *lay = layout()) {
        const bool freeze = c > 0.001;
        if (freeze && lay->isEnabled()) {
            lay->setEnabled(false);
        } else if (!freeze && !lay->isEnabled()) {
            lay->setEnabled(true);
            restoredLayout = true;
        }
    }

    applyGeometry(m_contentSize);

    if (restoredLayout) {
        if (QLayout *lay = layout()) {
            lay->invalidate();      // 丢弃中间宽度算出的几何缓存
            lay->activate();        // 按最终 122 宽的内容区重排
        }
        // 把 activate() 排队的布局请求同帧落地，避免下一帧还停在旧几何。
        QCoreApplication::sendPostedEvents(this, QEvent::LayoutRequest);
    }

    if (c >= 0.999) {
        setInteractive(false);
        hide();
    } else {
        if (!isVisible())
            show();
        raise();
        setInteractive(true);
    }
}

void SideToolbarWidget::setInteractive(bool enabled)
{
    setAttribute(Qt::WA_TransparentForMouseEvents, !enabled);
}

void SideToolbarWidget::setUserName(const QString &name)
{
    if (m_userBadge)
        m_userBadge->setName(name);
}

void SideToolbarWidget::setUserAvatar(const QPixmap &avatar)
{
    if (m_userBadge)
        m_userBadge->setAvatar(avatar);
}

void SideToolbarWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);

    // 从左到右的深灰渐变 + 极轻颗粒，色差很小，不出现明显色带。
    QLinearGradient gradient(rect().topLeft(), rect().topRight());
    gradient.setColorAt(0.0, kGradientLeft);
    gradient.setColorAt(0.5, kGradientMid);
    gradient.setColorAt(1.0, kGradientRight);
    painter.fillRect(rect(), gradient);

    if (!m_grainTile.isNull())
        painter.drawTiledPixmap(rect(), m_grainTile);
}
