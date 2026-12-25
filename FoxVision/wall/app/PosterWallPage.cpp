#include "app/PosterWallPage.h"

#include "core/PosterDataModel.h"
#include "core/WallCameraController.h"
#include "core/WallEditStore.h"
#include "core/WallLayoutEngine.h"
#include "scene/PosterWallScene.h"
#include "scene/PosterWallView.h"
#include "ui/Theme.h"

#include <QKeyEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QTimer>
#include <QVariantAnimation>

namespace wall {

namespace {
// 64 个完整块（8 列 x 8 行）x 每块 12 个正方形 slot = 768。
constexpr int kCardCount = 768;
// 与 SideToolbarMetrics::LeftMargin 一致：启动时让最靠近画面中部的那条
// 工具栏通道恰好落在工具栏静止位置，工具栏因此真正嵌在画布网格里。
constexpr qreal kInitialToolbarScreenX = 21.0;

// 计算初始相机中心：把离场中部最近的一条工具栏通道（channelNear + inset）
// 放到屏幕 x = kInitialToolbarScreenX 处，y 取场高一半。
// 换算公式：center.x = 目标世界点.x + (视口宽/2 - 目标屏幕x) / zoom，
// 因此工具栏静止屏幕位置就对应一条真实预留通道（W0 = channelX）。
QPointF initialCameraCenter(int viewportWidth, qreal zoom)
{
    const QSizeF field = WallLayoutEngine::bravaisFieldSize();
    const qreal z = qMax(0.01, zoom);
    const qreal channelX = WallLayoutEngine::channelNear(field.width() / 2.0)
                         + WallLayoutEngine::channelInset();
    return QPointF(channelX + (viewportWidth / 2.0 - kInitialToolbarScreenX) / z,
                   field.height() / 2.0);
}
} // namespace

// 组合根构造：
//   1. 设强焦点与不透明绘制；
//   2. 建模型并生成 768 条演示数据；
//   3. 若 WallEditStore 有已保存的编辑坐标则应用；
//   4. buildUi() 装配 view/scene/camera 与信号；
//   5. 订阅 ThemeManager::changed 并立即应用一次主题。
PosterWallPage::PosterWallPage(QWidget *parent)
    : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent, true);

    m_model = new PosterDataModel(this);
    m_model->generateDemoLibrary(kCardCount);

    const QHash<int, QPointF> saved = WallEditStore::load();
    if (!saved.isEmpty())
        m_model->applyWorldPositions(saved);

    buildUi();

    connect(&ThemeManager::instance(), &ThemeManager::changed, this, [this]() { applyTheme(); });
    applyTheme();
}

PosterWallPage::~PosterWallPage() = default;

// 装配四件套（理解 wall 架构的最佳起点）：
//   1. 创建 view 与 scene，并让 view 绑定 scene、scene 绑定 camera；
//   2. 把布局引擎的 bravaisFieldSize() 同时设为相机回卷周期与场景平铺周期
//      （通道间距是周期宽的整数分之一，保证回卷前后工具栏落在同一通道）；
//   3. 建立 650ms 延迟保存定时器；
//   4. 连接 view 的 cardClicked / blankClicked / cardMoved；
//   5. 连接 cardActivated，把视口矩形经 view→page→contentWidget 逐级换算后
//      转发给主窗口，供详情覆盖层做「卡片脱离放大」动画。
void PosterWallPage::buildUi()
{
    m_view = new PosterWallView(this);
    m_scene = new PosterWallScene(m_model, this);
    m_view->setWallScene(m_scene);
    m_camera = m_view->camera();

    // 周期直接取布局的场尺寸：包含预留的工具栏通道列，且通道间距是周期宽
    // 的整数分之一，相机回卷前后工具栏始终落在同一条通道上。
    const QSizeF period = WallLayoutEngine::bravaisFieldSize();
    const QPointF origin(0.0, 0.0);

    m_camera->setPeriod(period, origin);
    m_scene->setTiling(period, origin);

    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(650);
    connect(m_saveTimer, &QTimer::timeout, this, &PosterWallPage::saveLayoutNow);

    connect(m_view, &PosterWallView::cardClicked, this, &PosterWallPage::onCardClicked);
    connect(m_view, &PosterWallView::blankClicked, this, &PosterWallPage::onBlankClicked);
    connect(m_view, &PosterWallView::cardMoved, this, &PosterWallPage::onCardMoved);

    // 卡片激活：把视口坐标的卡片矩形换算到 contentWidget 坐标后转发给主窗口，
    // 覆盖层据此把这张卡从画布中放大「脱离」出来。
    connect(m_view, &PosterWallView::cardActivated, this,
            [this](int id, const QRectF &viewportRect) {
                QRectF rect = viewportRect.translated(m_view->mapTo(this, QPoint(0, 0)));
                if (parentWidget())
                    rect.translate(mapTo(parentWidget(), QPoint(0, 0)));
                emit cardActivated(id, rect);
            });
}

// 用当前主题背景色铺满本页；view/scene 的底层由场景 drawBackground 负责。
void PosterWallPage::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), ThemeManager::instance().palette().background);
}

// 让 view 铺满整个页面。初始 zoom/center 故意不在 resize 中设定：
// 构造期会经历多次小尺寸 resize，若那时定下 zoom，工具栏通道宽度与回卷
// 周期都会算错，因此推迟到 showEvent 一次性初始化。
void PosterWallPage::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    m_view->setGeometry(rect());
    // 初始 zoom / center 放到 showEvent：构造期会经历多次小尺寸 resize，
    // 若在那时定下 zoom，工具栏通道宽度和回卷周期都会算错。
}

// 首次真正显示且视口已有有效宽度时做一次性初始化：
//   1. 设默认 zoom（defaultZoomForWidth，固定 0.76）；
//   2. 把相机中心对齐到最靠近场中部的一条工具栏通道，
//      使工具栏静止位置恰好落在真实预留通道上（W0 = channelX）。
void PosterWallPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_initialised || m_view->viewport()->width() <= 10)
        return;
    m_initialised = true;
    // Folia getBravaisScale：窄屏更远，宽屏 0.76。
    m_camera->zoomAt(defaultZoomForWidth(m_view->viewport()->width()),
                     m_view->viewport()->rect().center());
    // 初始中心对齐到最靠近场中部的一条工具栏通道，让工具栏静止位置
    // 恰好是一条真实预留通道（W0 = channelX）。
    m_camera->setCenter(initialCameraCenter(m_view->viewport()->width(),
                                            m_camera->zoom()));
}

// 默认缩放：固定返回 0.76。巨大海报墙的卡片尺寸与墙间隙是固定世界单位，
// 设计稿要求它们不随窗口变大/变小，窗口变窄只改变可见范围而不缩放卡片。
qreal PosterWallPage::defaultZoomForWidth(int width)
{
    Q_UNUSED(width)
    // 巨大海报墙的尺寸与墙间隙是固定世界单位，设计稿要求它们「不会随着窗口
    // 的变大而变大，也不会随着窗口的变小而变小」，因此相机缩放固定为 0.76
    // （folia-major getScale 的宽屏档），窗口变窄只改变可见范围、不缩放卡片。
    return 0.76;
}

// 主题切换时请求场景、视口与本页一并重绘，让调色板改动立即生效。
void PosterWallPage::applyTheme()
{
    if (m_scene)
        m_scene->update();
    if (m_view)
        m_view->viewport()->update();
    update();
}

// ---------------------------------------------------------------------------
// 工具栏通道合拢 / 展开
//
// 只有这里驱动动画。每一帧把同一个进度写进布局引擎、场景与相机：
//   - 布局引擎据此插值通道宽、工具栏宽、单元间距与周期宽；
//   - 场景把「周期缩短 + 通道收缩」变成卡片副本的横向偏移（不重建卡片）；
//   - 相机换成同一周期，回卷判定因此与场景平铺严格一致，不会跳帧。
// 工具栏本身通过 closureChanged 在同一个进度上渐隐收拢，画布与栏同帧合拢。
// ---------------------------------------------------------------------------
// 把闭合进度同帧写进三处唯一相关对象并广播：
//   1. 布局引擎 setChannelClosure（周期/通道宽真源）；
//   2. 场景 setChannelClosure（只移动副本，不重建封面）；
//   3. 相机 setPeriod 换成布局引擎插值出的新周期（回卷与场景一致）；
//   4. emit closureChanged 让主窗口工具栏同帧渐隐。
void PosterWallPage::applyClosure(qreal closure)
{
    WallLayoutEngine::setChannelClosure(closure);
    if (m_scene)
        m_scene->setChannelClosure(closure);
    if (m_camera)
        m_camera->setPeriod(WallLayoutEngine::bravaisFieldSize(), QPointF(0.0, 0.0));
    emit closureChanged(closure);
}

// 读取当前闭合进度（直接读布局引擎的唯一真源）。
qreal PosterWallPage::channelClosure() const
{
    return WallLayoutEngine::channelClosure();
}

// 通道合拢/展开的唯一动画发生器：从布局引擎当前进度插值到目标（1=收拢/0=展开）。
// 先停掉并清理可能正在进行的旧动画；目标已到达则直接 applyClosure 并结束。
// 动画时长 300ms(收拢)/250ms(展开)、OutCubic 自然减速不弹跳；
// valueChanged 每帧 applyClosure，finished 落最终值并 emit closureFinished。
void PosterWallPage::animateChannelClosure(bool collapsed)
{
    const qreal from = WallLayoutEngine::channelClosure();
    const qreal to   = collapsed ? 1.0 : 0.0;

    if (m_closureAnim) {
        m_closureAnim->stop();
        m_closureAnim->deleteLater();
        m_closureAnim = nullptr;
    }

    if (qAbs(to - from) < 1e-4) {
        applyClosure(to);
        emit closureFinished(collapsed);
        return;
    }

    auto *anim = new QVariantAnimation(this);
    m_closureAnim = anim;
    anim->setStartValue(from);
    anim->setEndValue(to);
    // 布局 / overlay 级变化落在 impeccable 的 150~300ms 区间上沿，
    // 退出比进入快；OutCubic 自然减速，不做弹跳。
    anim->setDuration(collapsed ? 300 : 250);
    anim->setEasingCurve(QEasingCurve::OutCubic);

    connect(anim, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &v) { applyClosure(v.toReal()); });
    connect(anim, &QVariantAnimation::finished, this, [this, collapsed, anim]() {
        applyClosure(collapsed ? 1.0 : 0.0);
        if (m_closureAnim == anim) {
            m_closureAnim->deleteLater();
            m_closureAnim = nullptr;
        }
        emit closureFinished(collapsed);
    });
    anim->start();
}

// 单击卡片回调：编辑态直接忽略；普通态清掉旧的「就地放大」展开态，
// 因为点击卡片现在走 cardActivated 进入视频信息界面，避免两种效果叠加。
void PosterWallPage::onCardClicked(int id, const QPointF &scenePos)
{
    Q_UNUSED(id)
    Q_UNUSED(scenePos)
    if (m_view && m_view->isEditMode())
        return;
    // 点击卡片现在进入视频信息界面（cardActivated 由 view 同帧发出），
    // 不再使用旧的「就地放大」态；清掉历史展开态避免两种效果叠加。
    setExpandedCard(-1);
}

// 点击空白：清除展开态与选中。
void PosterWallPage::onBlankClicked()
{
    setExpandedCard(-1);
}

// 统一设置聚焦/展开卡片：同时写场景 setExpandedId 与模型 setSelectedId，
// 保证副本高亮与数据选中状态一致（-1 表示清除）。
void PosterWallPage::setExpandedCard(int id)
{
    m_focusId = id;
    if (m_scene)
        m_scene->setExpandedId(id);
    if (m_model)
        m_model->setSelectedId(id);
}

// 卡片被拖动过：不立即写盘，启动延迟定时器合并连续拖动。
void PosterWallPage::onCardMoved(int id)
{
    Q_UNUSED(id)
    scheduleSave();
}

// 若延迟保存定时器未运行则启动（650ms 后触发 saveLayoutNow）。
void PosterWallPage::scheduleSave()
{
    if (m_saveTimer && !m_saveTimer->isActive())
        m_saveTimer->start();
}

// 立即把模型中的全部世界坐标持久化到 WallEditStore。
void PosterWallPage::saveLayoutNow()
{
    WallEditStore::save(m_model->worldPositions());
}

// 编辑模式开关变化：转发给 view；退出编辑时立即保存一次坐标。
void PosterWallPage::onEditToggled(bool active)
{
    if (m_view)
        m_view->setEditMode(active);
    if (!active)
        saveLayoutNow();
}

// 复位视图：把相机平滑动画回初始中心与默认缩放，并清除展开态。
void PosterWallPage::resetView()
{
    m_camera->animateViewTo(initialCameraCenter(m_view->viewport()->width(),
                                                defaultZoomForWidth(m_view->viewport()->width())),
                            defaultZoomForWidth(m_view->viewport()->width()));
    setExpandedCard(-1);
}

// 反转编辑模式：由 onEditToggled 统一处理同步与保存。
void PosterWallPage::toggleEditMode()
{
    onEditToggled(!m_view->isEditMode());
}

// 切换明暗主题（委托 ThemeManager 单例广播 changed 信号）。
void PosterWallPage::toggleTheme()
{
    ThemeManager::instance().toggle();
}

// 页面键盘快捷键：
//   Esc 清展开态；E 编辑模式；T 主题；R 复位视图；
//   +/= 以视口中心放大 1.25 倍；- 缩小 1.25 倍；其余交基类。
void PosterWallPage::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Escape:
        setExpandedCard(-1);
        event->accept();
        return;
    case Qt::Key_E:
        toggleEditMode();
        event->accept();
        return;
    case Qt::Key_T:
        toggleTheme();
        event->accept();
        return;
    case Qt::Key_R:
        resetView();
        event->accept();
        return;
    case Qt::Key_Plus:
    case Qt::Key_Equal:
        m_camera->animateZoomTo(m_camera->zoom() * 1.25,
                                m_view->viewport()->rect().center());
        event->accept();
        return;
    case Qt::Key_Minus:
        m_camera->animateZoomTo(m_camera->zoom() / 1.25,
                                m_view->viewport()->rect().center());
        event->accept();
        return;
    default:
        break;
    }
    QWidget::keyPressEvent(event);
}

} // namespace wall
