#pragma once

#include <QGraphicsScene>
#include <QHash>
#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QSizeF>

class QTimer;

namespace wall {

class PosterCardItem;
class PosterDataModel;
class WallCameraController;

// 世界层：持有模型、视口裁剪产生的磁贴实例，以及编辑模式的参考网格。
// 背景是屏幕固定的柔焦底图，不画渐变、光斑或装饰点阵。
class PosterWallScene : public QGraphicsScene
{
    Q_OBJECT

public:
    enum class Lens { All = 0, Favourites = 1, Playing = 2 };

    explicit PosterWallScene(PosterDataModel *model, QObject *parent = nullptr);

    void setCamera(WallCameraController *camera);

    // 与相机共用同一个平铺周期：按 (id, kx, ky) 无限复制卡片，
    // 使相机回卷前后画面完全一致。
    void setTiling(const QSizeF &period, const QPointF &origin);

    // 屏幕固定的毛玻璃底图：等比铺满视口，不随画布平移/缩放漂移。
    void setBackdrop(const QPixmap &pixmap);


    PosterCardItem *itemForId(int id) const;
    int liveItemCount() const { return m_items.size(); }

    void setEditMode(bool edit);

    // 只在新可见范围接近已裁剪边缘时才重建磁贴；force 用于 resize / 布局重置。
    void syncVisibleItems(bool force = false);
    void rebuild();

    void setExpandedId(int id);
    int expandedId() const { return m_expandedId; }

    void setLens(Lens lens);

    QRectF worldBounds() const;

signals:
    void liveItemsChanged(int count);
    void cardActivated(int id, const QPointF &scenePos);

private slots:
    void onViewChanged();
    void onCameraWrapped();
    void onLibraryReset();
    void onGeometryChanged(int id);
    void onSelectionChanged(int previousId, int currentId);
    void onPlayingChanged(int previousId, int currentId);

protected:
    void drawBackground(QPainter *painter, const QRectF &rect) override;
    void drawForeground(QPainter *painter, const QRectF &rect) override;

private:
    PosterCardItem *createItem(int id, int kx, int ky);
    void updateTilingSceneRect();
    void applyLensTo(PosterCardItem *item);
    bool matchesLens(int id) const;
    bool needsRecull(const QRectF &visible) const;

    PosterDataModel *m_model = nullptr;
    WallCameraController *m_camera = nullptr;
    // 复合键编码 (id, kx, ky)，见 makeItemKey；逻辑 id 不再是唯一键。
    QHash<quint64, PosterCardItem *> m_items;
    QSizeF  m_period;
    QPointF m_periodOrigin;
    QTimer *m_syncTimer = nullptr;

    QRectF m_cullVisibleRect;
    bool m_cullValid = false;

    int m_expandedId = -1;
    bool m_editMode = false;
    Lens m_lens = Lens::All;

    QPixmap m_backdrop;
    QPixmap m_backdropScaled;
    QSize m_backdropScaledFor;
};

} // namespace wall
