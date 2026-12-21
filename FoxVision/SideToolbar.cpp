#include "SideToolbar.h"

#include "SideToolButton.h"
#include "SideUserBadge.h"
#include "ToolbarIcons.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QRandomGenerator>

namespace {

// 参考图标注的深灰横向渐变：2F2F33 -> 2E3235 -> 2C2F33。
// 三档色差很小，避免出现明显色带。
const QColor kGradientLeft (0x2F, 0x2F, 0x33);
const QColor kGradientMid  (0x2E, 0x32, 0x35);
const QColor kGradientRight(0x2C, 0x2F, 0x33);

// 顶部留出 42px：让开 32px 的顶部栏，避免浮现时盖住星形按钮。
constexpr int kSideInset   = 10;
constexpr int kTopInset    = 42;
constexpr int kBottomInset = 18;
constexpr int kRowSpacing  = 12;   // 组间节奏；组内（导航列、功能行）另用更紧的间距

// Creator 的浅青绿强调色：只在图标/文字与选中态淡色底纹上出现。
const QColor kCreatorAccent(0x83, 0xCE, 0xBE);

} // namespace

SideToolbarWidget::SideToolbarWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("SideToolbarWidget"));
    setAutoFillBackground(false);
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

void SideToolbarWidget::syncGeometry(const QSize &contentSize)
{
    // 保持空白容器阶段的偏移与宽度，只同步高度。
    setGeometry(SideToolbarMetrics::LeftMargin,
                SideToolbarMetrics::Top,
                SideToolbarMetrics::Width,
                qMax(0, contentSize.height()));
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
