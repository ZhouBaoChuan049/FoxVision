#pragma once

#include "core/PosterRecord.h"

#include <QEasingCurve>
#include <QGraphicsObject>
#include <QPixmap>

class QPropertyAnimation;

namespace wall {

class PosterDataModel;

// Folia/Bravais 风格的轻量磁贴：没有封面时只画透明底和 7% 发丝线。
// 视频解码模块以后可通过 setCover() 注入某一帧；这里不生成彩色封面，
// 也不包含播放按钮、播放状态、详情面板或定时器。
class PosterCardItem : public QGraphicsObject
{
    Q_OBJECT
    Q_PROPERTY(qreal hoverProgress READ hoverProgress WRITE setHoverProgress)
    Q_PROPERTY(qreal selectionProgress READ selectionProgress WRITE setSelectionProgress)
    Q_PROPERTY(qreal expandProgress READ expandProgress WRITE setExpandProgress)
    Q_PROPERTY(qreal dimProgress READ dimProgress WRITE setDimProgress)

public:
    PosterCardItem(const PosterRecord &record, PosterDataModel *model,
                   QGraphicsItem *parent = nullptr);

    int recordId() const { return m_record.id; }
    QRectF cardRect() const { return QRectF(QPointF(0, 0), m_record.size()); }

    // 无限循环平铺：同一个逻辑卡片在每个周期副本中各有一个 item。
    // kx/ky 是周期索引，offset = (kx*period.w, ky*period.h)。
    void setTileIndex(int kx, int ky, const QPointF &offset);
    int tileKx() const { return m_tileKx; }
    int tileKy() const { return m_tileKy; }
    QPointF tileOffset() const { return m_tileOffset; }

    // 后续视频封面入口：传入已解码的帧即可，磁贴不负责解码和 IO。
    void setCover(const QPixmap &cover);
    void clearCover();
    bool hasCover() const { return !m_cover.isNull(); }

    // Smoke-test diagnostics (cheap counters, no production behaviour).
    static int paintCount();
    static int plateBuildCount();

    void setHovered(bool hovered, bool animated = true);
    void setExpanded(bool expanded, bool animated = true);
    void setSelected(bool selected, bool animated = true);
    void setDimmed(bool dimmed, bool animated = true);
    void syncFromModel();

    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget) override;

    qreal hoverProgress() const { return m_hover; }
    void setHoverProgress(qreal value);
    qreal selectionProgress() const { return m_selection; }
    void setSelectionProgress(qreal value);
    qreal expandProgress() const { return m_expand; }
    void setExpandProgress(qreal value);
    qreal dimProgress() const { return m_dim; }
    void setDimProgress(qreal value);

private:
    void animate(QPropertyAnimation *&animation, const char *property, qreal to,
                 int duration, QEasingCurve::Type curve);

    // Static card layers (artwork, scrim, badge, title, artist) are composited
    // once into m_plate at device resolution; paint() then only blits it.
    // This mirrors folia's composited poster layer instead of re-rendering
    // text and gradients on every camera frame (DeviceCoordinateCache is
    // invalidated by camera translation).
    QPixmap buildPlate(const QSize &target);
    void drawArtwork(QPainter *painter, const QRectF &box);
    void drawScrim(QPainter *painter, const QRectF &box);
    void drawTypeBadge(QPainter *painter, const QRectF &box);
    void drawTypography(QPainter *painter, const QRectF &box, qreal inset);
    void drawFavourite(QPainter *painter, const QRectF &card, qreal inset);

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
