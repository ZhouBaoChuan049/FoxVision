#pragma once

#include "core/PosterRecord.h"

#include <QEasingCurve>
#include <QGraphicsObject>
#include <QPixmap>

class QPropertyAnimation;

namespace wall {

class PosterDataModel;

// ============================================================================
// PosterCardItem —— 一张卡片图形项（QGraphicsObject，Folia/Bravais 风格）
//
// 没有封面时只画透明底和细发丝线；有封面时把「封面 + 底部渐变 + 类型标签 +
// 标题 + 作者」预合成到一张 RGB32 静态贴片 m_plate，paint() 每帧只贴一次图 +
// 发丝线边框 + 仅 hover 出现的矢量星标。这样相机平移不会触发每帧重绘文字/渐变。
// 视频解码模块以后可通过 setCover() 注入某一帧；本类不生成彩色封面、不含播放
// 按钮/播放态/详情面板/定时器。四个进度属性由 QPropertyAnimation 驱动。
// ============================================================================
class PosterCardItem : public QGraphicsObject
{
    Q_OBJECT
    Q_PROPERTY(qreal hoverProgress READ hoverProgress WRITE setHoverProgress)
    Q_PROPERTY(qreal selectionProgress READ selectionProgress WRITE setSelectionProgress)
    Q_PROPERTY(qreal expandProgress READ expandProgress WRITE setExpandProgress)
    Q_PROPERTY(qreal dimProgress READ dimProgress WRITE setDimProgress)

public:
    // 用一条记录与所属模型构造：设备坐标缓存、位置为记录左上角、z=1，
    // 关闭自身 hover 事件（由 PosterWallView 按真实鼠标移动驱动），连主题变更刷新。
    PosterCardItem(const PosterRecord &record, PosterDataModel *model,
                   QGraphicsItem *parent = nullptr);

    // 返回卡片逻辑 id；cardRect() 返回以 (0,0) 为原点、尺寸为记录 size 的局部矩形。
    int recordId() const { return m_record.id; }
    QRectF cardRect() const { return QRectF(QPointF(0, 0), m_record.size()); }

    // 无限循环平铺：同一个逻辑卡片在每个周期副本中各有一个 item。
    // kx/ky 是周期索引，offset = (kx*period.w, ky*period.h)；设置后同步 setPos。
    void setTileIndex(int kx, int ky, const QPointF &offset);
    int tileKx() const { return m_tileKx; }
    int tileKy() const { return m_tileKy; }
    QPointF tileOffset() const { return m_tileOffset; }

    // 后续视频封面入口：传入已解码的帧（优先于封面库，不再被覆盖或升级）。
    void setCover(const QPixmap &cover);
    // 清除外部注入封面，并让静态贴片失效重绘。
    void clearCover();
    bool hasCover() const { return !m_cover.isNull(); }

    // 冒烟诊断计数（廉价计数，无生产行为）：paint 调用次数 / 贴片合成次数。
    static int paintCount();
    static int plateBuildCount();

    // 四种状态切换，均用 QPropertyAnimation 平滑过渡（animated=false 时 0ms 立即到位）。
    void setHovered(bool hovered, bool animated = true);
    void setExpanded(bool expanded, bool animated = true);
    void setSelected(bool selected, bool animated = true);
    void setDimmed(bool dimmed, bool animated = true);
    // 从模型重新拉取本 id 的最新记录（尺寸变化先 prepareGeometryChange），
    // 让静态贴片失效并保留平铺副本的周期偏移。
    void syncFromModel();

    QRectF boundingRect() const override; // 外扩 kBoundMargin 容纳悬停缩放与描边
    QPainterPath shape() const override;  // 命中形状为卡片本体矩形
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget) override; // 逐帧贴图 + 边框 + hover 星标

    // 四个 Q_PROPERTY 的读写器：WRITE 由动画逐帧调用并触发 update()。
    qreal hoverProgress() const { return m_hover; }
    void setHoverProgress(qreal value);
    qreal selectionProgress() const { return m_selection; }
    void setSelectionProgress(qreal value);
    qreal expandProgress() const { return m_expand; }
    void setExpandProgress(qreal value);
    qreal dimProgress() const { return m_dim; }
    void setDimProgress(qreal value);

private:
    // 惰性创建/复用一个 QPropertyAnimation 并启动到目标值 to（指定时长与缓动）。
    void animate(QPropertyAnimation *&animation, const char *property, qreal to,
                 int duration, QEasingCurve::Type curve);

    // 把封面/渐变/标签/文字按设备像素合成到一张 RGB32 贴片 m_plate，
    // 只在阶梯或目标尺寸变化时调用一次，避免相机平移时逐帧重绘文本与渐变。
    QPixmap buildPlate(const QSize &target);
    void drawArtwork(QPainter *painter, const QRectF &box);        // 封面等比居中裁剪
    void drawScrim(QPainter *painter, const QRectF &box);         // 底部渐深遮罩
    void drawTypeBadge(QPainter *painter, const QRectF &box);     // 左上 64x42 类型标签
    void drawTypography(QPainter *painter, const QRectF &box, qreal inset); // 标题与作者
    void drawFavourite(QPainter *painter, const QRectF &card, qreal inset); // 仅 hover 星标

    PosterRecord m_record;
    PosterDataModel *m_model = nullptr;
    QPixmap m_cover;
    QPixmap m_plate;
    QSize   m_plateFor;
    int  m_coverStep = 0;          // size step currently held in m_cover
    bool m_coverExternal = false;  // setCover() injected a decoded video frame

    int m_tileKx = 0;
    int m_tileKy = 0;
    QPointF m_tileOffset;

    bool m_hovered = false;
    bool m_expanded = false;
    qreal m_hover = 0.0;
    qreal m_selection = 0.0;
    qreal m_expand = 0.0;
    qreal m_dim = 0.0;

    QPropertyAnimation *m_hoverAnim = nullptr;
    QPropertyAnimation *m_selectionAnim = nullptr;
    QPropertyAnimation *m_expandAnim = nullptr;
    QPropertyAnimation *m_dimAnim = nullptr;
};

} // namespace wall
