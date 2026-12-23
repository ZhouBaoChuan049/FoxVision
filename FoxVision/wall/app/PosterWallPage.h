#pragma once

#include <QWidget>

class QTimer;

namespace wall {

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

    // 只读访问相机：主窗口用它把「真实平移」接到工具栏漂移上，
    // 不改变相机由 PosterWallView 唯一持有的架构。
    WallCameraController *camera() const { return m_camera; }
    // 只读访问场景：主窗口把工具栏通道位置转发给场景，让卡片避开它。
    PosterWallScene *wallScene() const { return m_scene; }
    // 只读访问模型：详情界面按 id 取卡片记录，不改动模型状态。
    PosterDataModel *model() const { return m_model; }

signals:
    // 点击卡片进入视频信息界面，主窗口连接此信号打开覆盖层。
    void cardActivated(int id, const QRectF &contentRect);

public slots:
    void resetView();
    void toggleEditMode();
    void toggleTheme();

protected:
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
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
