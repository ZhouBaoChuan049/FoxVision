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

namespace wall {

namespace {
// 64 个完整块（8 列 x 8 行）x 每块 12 个正方形 slot = 768。
constexpr int kCardCount = 768;
// 与 SideToolbarMetrics::LeftMargin 一致：启动时让最靠近画面中部的那条
// 工具栏通道恰好落在工具栏静止位置，工具栏因此真正嵌在画布网格里。
constexpr qreal kInitialToolbarScreenX = 21.0;

// 让最靠近场中部的那条工具栏通道恰好落在工具栏静止位置，
// 工具栏的「世界位置」因此与布局预留通道严格对齐。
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

void PosterWallPage::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), ThemeManager::instance().palette().background);
}

void PosterWallPage::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    m_view->setGeometry(rect());
    // 初始 zoom / center 放到 showEvent：构造期会经历多次小尺寸 resize，
    // 若在那时定下 zoom，工具栏通道宽度和回卷周期都会算错。
}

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

qreal PosterWallPage::defaultZoomForWidth(int width)
{
    Q_UNUSED(width)
    // 巨大海报墙的尺寸与墙间隙是固定世界单位，设计稿要求它们「不会随着窗口
    // 的变大而变大，也不会随着窗口的变小而变小」，因此相机缩放固定为 0.76
    // （folia-major getScale 的宽屏档），窗口变窄只改变可见范围、不缩放卡片。
    return 0.76;
}

void PosterWallPage::applyTheme()
{
    if (m_scene)
        m_scene->update();
    if (m_view)
        m_view->viewport()->update();
    update();
}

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

void PosterWallPage::onBlankClicked()
{
    setExpandedCard(-1);
}

void PosterWallPage::setExpandedCard(int id)
{
    m_focusId = id;
    if (m_scene)
        m_scene->setExpandedId(id);
    if (m_model)
        m_model->setSelectedId(id);
}

void PosterWallPage::onCardMoved(int id)
{
    Q_UNUSED(id)
    scheduleSave();
}

void PosterWallPage::scheduleSave()
{
    if (m_saveTimer && !m_saveTimer->isActive())
        m_saveTimer->start();
}

void PosterWallPage::saveLayoutNow()
{
    WallEditStore::save(m_model->worldPositions());
}

void PosterWallPage::onEditToggled(bool active)
{
    if (m_view)
        m_view->setEditMode(active);
    if (!active)
        saveLayoutNow();
}

void PosterWallPage::resetView()
{
    m_camera->animateViewTo(initialCameraCenter(m_view->viewport()->width(),
                                                defaultZoomForWidth(m_view->viewport()->width())),
                            defaultZoomForWidth(m_view->viewport()->width()));
    setExpandedCard(-1);
}

void PosterWallPage::toggleEditMode()
{
    onEditToggled(!m_view->isEditMode());
}

void PosterWallPage::toggleTheme()
{
    ThemeManager::instance().toggle();
}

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
