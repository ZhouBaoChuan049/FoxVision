#pragma once

#include <QWidget>

class QTimer;
class QVariantAnimation;

namespace wall {

class PosterDataModel;
class PosterWallScene;
class PosterWallView;
class WallCameraController;

// 只保留无限画布：view + scene + model + camera。
// 没有中央信息条、工具条、暗角、提示文字或统计标签。
//
// 这是 wall/ 对外的唯一门面（组合根）：主窗口 FoxVision 只与本类打交道，
// 由本类装配数据/相机/场景/视图四件套，并独占驱动通道合拢动画。
// 工具栏是主窗口的独立 Overlay，通过本类的 channelClosure / closureChanged
// 与画布在同一进度上同步收拢。
class PosterWallPage : public QWidget
{
    Q_OBJECT

public:
    // 构造：生成 kCardCount 条演示数据、载入已保存的编辑坐标、buildUi()
    // 装配四件套，并把 ThemeManager::changed 接到 applyTheme()。
    explicit PosterWallPage(QWidget *parent = nullptr);

    // 析构（默认；子对象由 QObject 父链管理）。
    ~PosterWallPage() override;

    // 只读访问相机：主窗口用它把「真实平移」接到工具栏漂移上，
    // 不改变相机由 PosterWallView 唯一持有的架构。
    WallCameraController *camera() const { return m_camera; }
    // 只读访问场景：主窗口把工具栏通道位置转发给场景，让卡片避开它。
    PosterWallScene *wallScene() const { return m_scene; }
    // 只读访问模型：详情界面按 id 取卡片记录，不改动模型状态。
    PosterDataModel *model() const { return m_model; }

    // 工具栏通道闭合进度（0=展开 / 1=完全闭合），直接读布局引擎的唯一真源。
    qreal channelClosure() const;

signals:
    // 点击卡片进入视频信息界面，主窗口连接此信号打开覆盖层；
    // contentRect 是卡片换算到 contentWidget 坐标后的屏幕矩形，用于放大脱离动画。
    void cardActivated(int id, const QRectF &contentRect);

    // 合拢动画逐帧发出：布局引擎已写入新进度，外层据此同步工具栏渐隐等。
    void closureChanged(qreal closure);

    // 动画结束：外层据此决定「书库」书签的滑入 / 滑出时机。
    void closureFinished(bool collapsed);

public slots:
    // 把相机平滑复位到初始中心与默认缩放，并清除展开态（快捷键 R）。
    void resetView();

    // 切换编辑模式（允许拖动卡片并按网格吸附），退出时保存布局（快捷键 E）。
    void toggleEditMode();

    // 切换明暗主题（快捷键 T），触发 ThemeManager 广播并刷新场景/视口。
    void toggleTheme();

    // 启动 / 反转通道合拢动画（唯一的动画发生器）。
    // collapsed=true 收拢到 1，false 展开到 0；由主窗口顶部隐藏按钮触发。
    void animateChannelClosure(bool collapsed);

protected:
    // 让 view 铺满本页；初始 zoom/center 不在 resize 中定，留到 showEvent。
    void resizeEvent(QResizeEvent *event) override;

    // 首次真正显示且视口有效时，一次性设定默认 zoom 与对齐通道的初始中心。
    void showEvent(QShowEvent *event) override;

    // 用主题背景色填满本页（视口本身由场景 drawBackground 绘制）。
    void paintEvent(QPaintEvent *event) override;

    // 快捷键：Esc 清展开态、E 编辑、T 主题、R 复位、+/- 缩放。
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    // 单击卡片：编辑态忽略；普通态清掉历史「就地放大」展开态
    // （进入详情由 view 同帧发出的 cardActivated 负责）。
    void onCardClicked(int id, const QPointF &scenePos);

    // 点击空白：清除展开态。
    void onBlankClicked();

    // 卡片被拖动过：延迟 650ms 合并保存编辑坐标。
    void onCardMoved(int id);

    // 编辑模式开关变化：转发给 view，退出编辑时立即保存一次布局。
    void onEditToggled(bool active);

    // 立即把模型中的世界坐标写入 WallEditStore（JSON 持久化）。
    void saveLayoutNow();

private:
    // 组合根装配：创建 view/scene 并互相绑定、把相机周期与场景平铺周期设为
    // 布局引擎的 bravaisFieldSize()、建立 650ms 延迟保存定时器、
    // 连接 view 的四个交互信号（含把 cardActivated 视口矩形换算到 contentWidget 坐标）。
    void buildUi();

    // 主题变化时请求场景、视口与本页重绘。
    void applyTheme();

    // 统一设置展开态：同时写场景 setExpandedId 与模型 setSelectedId（-1 表示清除）。
    void setExpandedCard(int id);

    // 启动 650ms 单次定时器合并高频的编辑坐标保存请求。
    void scheduleSave();

    // 把闭合进度一次性写到布局引擎、场景与相机，保证三者同帧一致。
    void applyClosure(qreal closure);

    // 默认缩放：固定 0.76（巨大海报墙设计稿要求卡片尺寸不随窗口缩放）。
    static qreal defaultZoomForWidth(int width);

    PosterDataModel *m_model = nullptr;             // 数据总仓
    PosterWallView *m_view = nullptr;               // 视口/输入层（独占相机）
    PosterWallScene *m_scene = nullptr;             // 世界层/裁剪与图元
    WallCameraController *m_camera = nullptr;       // 相机只读别名（= m_view->camera()）
    QTimer *m_saveTimer = nullptr;                  // 650ms 延迟保存定时器
    QVariantAnimation *m_closureAnim = nullptr;     // 唯一的通道合拢动画对象

    int m_focusId = -1;                             // 当前展开/聚焦卡片 id，-1 表示无
    bool m_initialised = false;                     // showEvent 初始相机定位是否已完成
};

} // namespace wall
