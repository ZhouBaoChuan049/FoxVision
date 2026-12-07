#include "app/PosterWallPage.h"

#include "core/PosterDataModel.h"
#include "core/WallCameraController.h"
#include "core/WallEditStore.h"
#include "scene/PosterWallScene.h"
#include "scene/PosterWallView.h"
#include "ui/Theme.h"

#include <QKeyEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QTimer>

namespace wall {

namespace {
constexpr int kCardCount = 780;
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

    const QRectF bounds = m_model->worldBounds();
    m_camera->setSceneBounds(bounds.adjusted(-820, -820, 820, 820));

    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(650);
    connect(m_saveTimer, &QTimer::timeout, this, &PosterWallPage::saveLayoutNow);

    connect(m_view, &PosterWallView::cardClicked, this, &PosterWallPage::onCardClicked);
    connect(m_view, &PosterWallView::blankClicked, this, &PosterWallPage::onBlankClicked);
    connect(m_view, &PosterWallView::cardMoved, this, &PosterWallPage::onCardMoved);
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

    if (!m_initialised && m_view->viewport()->width() > 10) {
        m_initialised = true;
        // Folia getBravaisScale：窄屏更远，宽屏 0.76。
        m_camera->zoomAt(defaultZoomForWidth(m_view->viewport()->width()),
                         m_view->viewport()->rect().center());
        m_camera->setCenter(QPointF(0, 0));
    }
}

qreal PosterWallPage::defaultZoomForWidth(int width)
{
    if (width < 640)
        return 0.52;
    if (width < 1100)
        return 0.64;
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
    Q_UNUSED(scenePos)
    if (m_view && m_view->isEditMode())
        return;
    setExpandedCard(m_focusId == id ? -1 : id);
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
    m_camera->animateViewTo(QPointF(0, 0),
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
