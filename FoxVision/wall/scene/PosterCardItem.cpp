#include "scene/PosterCardItem.h"

#include "core/PosterDataModel.h"
#include "ui/Theme.h"

#include <QPainter>
#include <QPropertyAnimation>
#include <QStyleOptionGraphicsItem>
#include <QtMath>

namespace wall {

namespace {

// Folia / Bravais：128 的格，8 的缝隙；悬停时四边各外扩一个 gap。
constexpr qreal kGap = 8.0;
constexpr qreal kHoverGrow = kGap * 2.0;
constexpr qreal kBoundMargin = kGap + 2.0;

QColor withAlpha(QColor color, int alpha)
{
    color.setAlpha(alpha);
    return color;
}

} // namespace

PosterCardItem::PosterCardItem(const PosterRecord &record, PosterDataModel *model,
                               QGraphicsItem *parent)
    : QGraphicsObject(parent)
    , m_record(record)
    , m_model(model)
{
    setFlag(QGraphicsItem::ItemUsesExtendedStyleOption, true);
    // 悬停由 PosterWallView 根据真实鼠标移动来驱动；画布在指针底下移动时不误触。
    setAcceptHoverEvents(false);
    setAcceptedMouseButtons(Qt::NoButton);
    setCacheMode(QGraphicsItem::DeviceCoordinateCache);
    setPos(record.rect.topLeft());
    setZValue(1.0);

    connect(&ThemeManager::instance(), &ThemeManager::changed, this, [this]() {
        update();
    });
}

QRectF PosterCardItem::boundingRect() const
{
    return cardRect().adjusted(-kBoundMargin, -kBoundMargin,
                               kBoundMargin, kBoundMargin);
}

QPainterPath PosterCardItem::shape() const
{
    QPainterPath path;
    path.addRect(cardRect());
    return path;
}

void PosterCardItem::setCover(const QPixmap &cover)
{
    m_cover = cover;
    update();
}

void PosterCardItem::clearCover()
{
    m_cover = QPixmap();
    update();
}

void PosterCardItem::setTileIndex(int kx, int ky, const QPointF &offset)
{
    m_tileKx = kx;
    m_tileKy = ky;
    m_tileOffset = offset;
    setPos(m_record.rect.topLeft() + m_tileOffset);
}

void PosterCardItem::syncFromModel()
{
    if (!m_model)
        return;

    const PosterRecord *record = m_model->find(m_record.id);
    if (!record)
        return;

    if (record->rect.size() != m_record.size())
        prepareGeometryChange();
    m_record = *record;
    // 保留副本所在的周期偏移，避免模型刷新时把平铺副本拽回原周期。
    setPos(m_record.rect.topLeft() + m_tileOffset);
    update();
}

void PosterCardItem::animate(QPropertyAnimation *&animation, const char *property,
                             qreal to, int duration, QEasingCurve::Type curve)
{
    if (!animation) {
        animation = new QPropertyAnimation(this, property, this);
        animation->setEasingCurve(curve);
    }
    animation->stop();
    animation->setDuration(duration);
    animation->setEasingCurve(curve);
    animation->setEndValue(to);
    animation->start();
}

void PosterCardItem::setHoverProgress(qreal value)
{
    m_hover = value;
    update();
}

void PosterCardItem::setSelectionProgress(qreal value)
{
    m_selection = value;
    update();
}

void PosterCardItem::setExpandProgress(qreal value)
{
    m_expand = value;
    setZValue(m_expanded ? 2.0 : 1.0);
    update();
}

void PosterCardItem::setDimProgress(qreal value)
{
    m_dim = value;
    update();
}

void PosterCardItem::setHovered(bool hovered, bool animated)
{
    if (m_hovered == hovered)
        return;
    m_hovered = hovered;
    animate(m_hoverAnim, "hoverProgress", hovered ? 1.0 : 0.0,
            animated ? 140 : 0, QEasingCurve::OutCubic);
}

void PosterCardItem::setExpanded(bool expanded, bool animated)
{
    if (m_expanded == expanded && qFuzzyCompare(m_expand, expanded ? 1.0 : 0.0))
        return;
    m_expanded = expanded;
    setZValue(expanded ? 2.0 : 1.0);
    animate(m_expandAnim, "expandProgress", expanded ? 1.0 : 0.0,
            animated ? 180 : 0, QEasingCurve::OutCubic);
}

void PosterCardItem::setSelected(bool selected, bool animated)
{
    animate(m_selectionAnim, "selectionProgress", selected ? 1.0 : 0.0,
            animated ? 160 : 0, QEasingCurve::OutCubic);
}

void PosterCardItem::setDimmed(bool dimmed, bool animated)
{
    animate(m_dimAnim, "dimProgress", dimmed ? 1.0 : 0.0,
            animated ? 180 : 0, QEasingCurve::OutCubic);
}

void PosterCardItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *)
{
    const QRectF card = cardRect();
    if (card.isEmpty())
        return;

    const ThemePalette &palette = ThemeManager::instance().palette();

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);

    if (m_dim > 0.001)
        painter->setOpacity(painter->opacity() * (1.0 - 0.72 * m_dim));

    // BravaisTile：内容层悬停时外扩 gap，外框尺寸不变。
    const qreal sx = 1.0 + kHoverGrow / card.width() * m_hover;
    const qreal sy = 1.0 + kHoverGrow / card.height() * m_hover;
    if (!qFuzzyCompare(sx, 1.0) || !qFuzzyCompare(sy, 1.0)) {
        painter->translate(card.center());
        painter->scale(sx, sy);
        painter->translate(-card.center());
    }

    if (!m_cover.isNull()) {
        // 预留的视频封面入口：等比居中裁剪，不拉伸变形。
        QRectF source(QPointF(0, 0), QSizeF(m_cover.width(), m_cover.height()));
        const qreal sourceAspect = source.width() / qMax<qreal>(1.0, source.height());
        const qreal cardAspect = card.width() / qMax<qreal>(1.0, card.height());
        if (sourceAspect > cardAspect) {
            const qreal w = source.height() * cardAspect;
            source.moveLeft((source.width() - w) / 2.0);
            source.setWidth(w);
        } else {
            const qreal h = source.width() / cardAspect;
            source.moveTop((source.height() - h) / 2.0);
            source.setHeight(h);
        }
        painter->setClipRect(card);
        painter->drawPixmap(card, m_cover, source);
        painter->setClipping(false);
    }

    // 空画框：完全透明，只保留主题文字色的发丝线。
    // 背景换成柔焦底图后把基础透明度从 7% 提到 10%，仍然克制但能看清网格。
    const qreal state = qMax(m_selection, m_expand);
    const int alpha = qBound(0, qRound(26.0 + 34.0 * m_hover + 94.0 * state), 150);
    QColor line = withAlpha(palette.textPrimary, alpha);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(line, state > 0.01 ? 1.4 : 1.0));
    painter->drawRect(card.adjusted(0.5, 0.5, -0.5, -0.5));

    painter->restore();
}

} // namespace wall
