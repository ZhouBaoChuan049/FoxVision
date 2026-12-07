#pragma once

#include <QWidget>

class QTimer;

namespace wall {

class FloatingToolBar;
class PosterDataModel;
class PosterWallScene;
class PosterWallView;
class WallCameraController;

// 只保留无限画布：view + scene + model + camera。
// 没有中央信息条、工具条、暗角、提示文字或统计标签。
class PosterWallPage : public QWidget
{
    Q_OBJECT

public:
    explicit PosterWallPage(QWidget *parent = nullptr);
    ~PosterWallPage() override;

public slots:
    void resetView();
    void toggleEditMode();
    void toggleTheme();

protected:
    void resizeEvent(QResizeEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    void onCardClicked(int id, const QPointF &scenePos);
    void onBlankClicked();
    void onCardMoved(int id);
    void onEditToggled(bool active);
    void saveLayoutNow();

private:
    void buildUi();
    void applyTheme();
    void setExpandedCard(int id);
    void scheduleSave();
    static qreal defaultZoomForWidth(int width);

    PosterDataModel *m_model = nullptr;
    PosterWallView *m_view = nullptr;
    PosterWallScene *m_scene = nullptr;
    WallCameraController *m_camera = nullptr;
    QTimer *m_saveTimer = nullptr;

    int m_focusId = -1;
    bool m_initialised = false;
};

} // namespace wall
