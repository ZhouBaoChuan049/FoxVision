#pragma once

#include "scene/PosterCardItem.h"

#include <QElapsedTimer>
#include <QGraphicsView>
#include <QPointer>
#include <QPoint>
#include <QVector>

namespace wall {

class PosterWallScene;
class WallCameraController;

// 无限画布视口。相机、惯性和指针状态机都在这里；卡片悬停只在真实
// 鼠标移动时更新，避免画布从指针底下经过时误触发动画（对应 BravaisTile
// 的 pointerStayed 规则）。
//
// 分层职责：本类是「输入层」，负责把鼠标/滚轮事件翻译成相机动作与
// 交互状态；QGraphicsView 的变换矩阵由 WallCameraController 独占写入；
// 卡片图元由 PosterWallScene 按相机可见矩形裁剪生成。
class PosterWallView : public QGraphicsView
{
    Q_OBJECT

public:
    // 构造：配置无边框/无滚动条/无锚点/全视口重绘等视口参数，
    // 开启鼠标跟踪与不透明绘制，并创建持有本视图的 WallCameraController。
    explicit PosterWallView(QWidget *parent = nullptr);

    // 返回本视图独占的相机对象（父对象为 view，随 view 一起析构）。
    WallCameraController *camera() const { return m_camera; }

    // 绑定世界层：setScene()、清 hover、并让场景接上本视图的相机。
    void setWallScene(PosterWallScene *scene);

    // 返回已绑定的世界层（可能为空）。
    PosterWallScene *wallScene() const { return m_wallScene; }

    // 打开/关闭编辑模式：编辑态下拖动卡片会真正移动它，并把标志同步给场景
    // （场景据此绘制吸附参考网格）。
    void setEditMode(bool edit);

    // 读取编辑模式标志。
    bool isEditMode() const { return m_editMode; }

    // 编辑态拖卡片时是否吸附到网格。
    void setSnapEnabled(bool enabled) { m_snapEnabled = enabled; }

    // 读取吸附开关。
    bool isSnapEnabled() const { return m_snapEnabled; }

    // 设置吸附网格步长（下限 2，避免除零或过密）。
    void setSnapGrid(qreal grid) { m_snapGrid = qMax(2.0, grid); }

    // 读取吸附网格步长。
    qreal snapGrid() const { return m_snapGrid; }

signals:
    // 在空白区域完成一次点击（未命中卡片），用于取消选择等。
    void blankClicked();

    // 单击命中卡片，携带逻辑 id 与场景坐标（轻量通知）。
    void cardClicked(int id, const QPointF &scenePos);
    // 点击卡片进入详情界面：附带卡片当前在视口里的屏幕矩形，
    // 供覆盖层把这张卡从画布中「脱离」出来做放大动画。
    void cardActivated(int id, const QRectF &viewportRect);

    // 编辑态下卡片被拖到新位置后发出，供外部持久化坐标。
    void cardMoved(int id);

    // 进入/结束「拖动卡片」状态时发出 true/false，供外部暂停抓图等开销动作。
    void draggingChanged(bool dragging);

protected:
    // 左键/中键按下：记录起始点、启动速度采样时钟、停惯性，
    // 再按「中键或空白处 → 平移 / 编辑态命中卡片 → 拖卡 / 否则 → 待定点击」分派状态。
    void mousePressEvent(QMouseEvent *event) override;

    // 空闲态只更新 hover；交互态按状态机处理：待定点击超阈值转平移、
    // 平移调用 panByPixels 并采样、拖卡调用 snapPoint 后 setPos。
    void mouseMoveEvent(QMouseEvent *event) override;

    // 松键收尾：待定点击命中则发 cardClicked/cardActivated（否则 blankClicked）；
    // 平移则按采样算释放速度交给相机滑行；拖卡则发 cardMoved 并恢复 Z 值。
    void mouseReleaseEvent(QMouseEvent *event) override;

    // 滚轮：Ctrl+滚轮按 1.18^steps 以光标为锚缩放；普通滚轮平移
    // （优先 pixelDelta，否则 angleDelta*0.85）；Shift 把纵向转为横向。
    void wheelEvent(QWheelEvent *event) override;

    // 视口尺寸变化：清 hover、强制场景全量同步一次、并发 viewChanged 通知相机。
    void resizeEvent(QResizeEvent *event) override;

    // 指针离开视口：清除悬停态再交给基类。
    void leaveEvent(QEvent *event) override;

private:
    // 指针交互状态机：
    //   None 空闲（只做 hover）；PendingCard 已按下卡片但尚未超过拖动阈值；
    //   Panning 正在平移画布；DraggingCard 编辑态正在拖某张卡片。
    enum class Interaction { None, PendingCard, Panning, DraggingCard };

    // 命中测试：把视口坐标映射到场景，遍历该点下图元，
    // 取第一个 PosterCardItem 且 shape() 真正包含该局部点的项（避免圆角外误命中）。
    PosterCardItem *cardAt(const QPoint &viewportPos) const;

    // 仅在 hover 目标变化时切换旧/新卡片的 setHovered，并同步手型光标。
    void updateHoveredCard(const QPoint &viewportPos);

    // 清除悬停态；空闲时把光标恢复为张开的手型。
    void clearHoveredCard();

    // 记录一个 (时间戳, 视口坐标) 速度样本：最多 8 个，且丢弃超过 160ms 的旧样本。
    void addSample(const QPoint &pos);

    // 从样本估算释放速度（像素/秒量级）：取至少 14ms 前的最早样本与最后一点的
    // 位移，按 900/dt 归一化；样本不足返回零向量。
    QPointF releaseVelocity() const;

    // 结束交互：复位状态机、清空临时指针与样本、恢复光标，
    // 若本次是拖卡则补发 draggingChanged(false)。
    void finishInteraction();

    WallCameraController *m_camera = nullptr;   // 本视图独占的相机（QObject 子对象）
    PosterWallScene *m_wallScene = nullptr;     // 已绑定的世界层（不持有所有权）

    Interaction m_mode = Interaction::None;     // 当前指针交互状态
    QPointer<PosterCardItem> m_hoverItem;       // 当前悬停卡片（QPointer 防场景回收后悬空）
    QPointer<PosterCardItem> m_pendingItem;     // 已按下、等待判定是否成为点击的卡片
    QPointer<PosterCardItem> m_dragItem;        // 编辑态正在拖动的目标卡片
    QPointF m_dragOffset;                       // 按下点与卡片 pos 的偏移，保证拖动不跳位
    QPointF m_dragStartPos;                     // 拖动开始时的卡片位置，用于判断是否真的移动过

    QPoint m_pressPos;                          // 本次按下位置（判定拖动阈值）
    QPoint m_lastPos;                           // 上一次移动位置（求增量 delta）
    bool m_movedEnough = false;                 // 是否已超过 QApplication::startDragDistance()

    QVector<QPair<qint64, QPoint>> m_samples;   // 惯性速度采样环形队列（最近 ≤8 个 / 160ms）
    QElapsedTimer m_dragClock;                  // 采样时钟，按下时 restart()

    bool m_editMode = false;                    // 编辑模式（拖卡 + 网格）
    bool m_snapEnabled = true;                  // 编辑态拖卡是否吸附
    qreal m_snapGrid = 136.0; // Folia pitch = 128 cell + 8 gap
};

} // namespace wall
