#include "scene/PosterCardItem.h"

#include "core/PosterDataModel.h"
#include "media/WallCoverLibrary.h"
#include "ui/Theme.h"

#include <QFontMetrics>
#include <QLinearGradient>
#include <QPainter>
#include <QPropertyAnimation>
#include <QStyleOptionGraphicsItem>
#include <QTransform>
#include <QtMath>

namespace wall {

namespace {

// Folia / Bravais：128 的格，8 的缝隙；悬停时四边各外扩一个 gap。
constexpr qreal kGap = 8.0;
constexpr qreal kHoverGrow = kGap * 2.0;
constexpr qreal kBoundMargin = kGap + 2.0;
constexpr qreal kPaperWhiteR = 0xF7, kPaperWhiteG = 0xF4, kPaperWhiteB = 0xEE;

// 左上角类型标签的固定规格（物理像素）。plate 按设备像素预渲染，
// 因此这里 1 单位 == 最终屏幕 1 物理像素，与 DPI 缩放无关。
constexpr qreal kBadgeWidth  = 64.0;
constexpr qreal kBadgeHeight = 42.0;
constexpr qreal kBadgeInset  = 22.0;

int g_paintCount = 0;
int g_plateBuildCount = 0;

// 返回把 alpha 替换后的颜色副本。
QColor withAlpha(QColor color, int alpha)
{
    color.setAlpha(alpha);
    return color;
}

// 返回纸白色（暖白 #F7F4EE）带指定透明度，用于卡片文字与描边。
QColor paperWhite(int alpha = 255)
{
    return QColor(int(kPaperWhiteR), int(kPaperWhiteG), int(kPaperWhiteB), alpha);
}

// 真实绘制的矢量五角星，不用 Unicode 字形冒充图标（impeccable craft floor）。
// 在 box 内以交替外/内半径连 10 个点构成五角星路径。
QPainterPath starPath(const QRectF &box)
{
    constexpr qreal kPi = 3.14159265358979323846;
    const qreal cx = box.center().x();
    const qreal cy = box.center().y();
    const qreal outer = box.width() * 0.34;
    const qreal inner = outer * 0.45;

    QPainterPath path;
    for (int i = 0; i < 10; ++i) {
        const qreal angle = -kPi / 2.0 + i * kPi / 5.0;
        const qreal radius = (i % 2 == 0) ? outer : inner;
        const QPointF point(cx + radius * qCos(angle), cy + radius * qSin(angle));
        if (i == 0)
            path.moveTo(point);
        else
            path.lineTo(point);
    }
    path.closeSubpath();
    return path;
}

} // namespace

// 构造：保存记录与模型指针，启用扩展样式选项、关闭自身 hover/鼠标接收
// （悬停交由 PosterWallView 按真实鼠标移动驱动，避免画布从指针下经过时误触），
// 设设备坐标缓存、初始位置为记录左上角、z=1，并连主题变更信号刷新。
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

// 包围盒：卡片本体矩形四周各外扩 kBoundMargin，容纳悬停外扩与描边。
QRectF PosterCardItem::boundingRect() const
{
    return cardRect().adjusted(-kBoundMargin, -kBoundMargin,
                               kBoundMargin, kBoundMargin);
}

// 命中形状：精确的卡片本体矩形（不含外扩留白）。
QPainterPath PosterCardItem::shape() const
{
    QPainterPath path;
    path.addRect(cardRect());
    return path;
}

// 注入外部已解码的封面帧：标记 m_coverExternal=true（不再被封面库覆盖/升级），
// 清掉静态贴片并刷新。
void PosterCardItem::setCover(const QPixmap &cover)
{
    // 外部注入的已解码视频帧优先，不再被封面库覆盖或升级。
    m_cover = cover;
    m_coverExternal = true;
    m_coverStep = 0;
    m_plate = QPixmap();
    m_plateFor = QSize();
    update();
}

// 清除外部封面，复位外部标记与阶梯，清掉贴片并刷新。
void PosterCardItem::clearCover()
{
    m_cover = QPixmap();
    m_coverExternal = false;
    m_coverStep = 0;
    m_plate = QPixmap();
    m_plateFor = QSize();
    update();
}

// 设置周期副本索引与偏移，并把图形项位置放到「基准左上角 + 周期偏移」。
void PosterCardItem::setTileIndex(int kx, int ky, const QPointF &offset)
{
    m_tileKx = kx;
    m_tileKy = ky;
    m_tileOffset = offset;
    setPos(m_record.rect.topLeft() + m_tileOffset);
}

// 从模型同步本 id 的最新记录：尺寸变化时先 prepareGeometryChange，
// 覆盖 m_record、让贴片失效，并保留周期偏移重设位置。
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
    // 记录内容变化后静态贴片必须重建（标题 / 类型标签 / 封面索引）。
    m_plate = QPixmap();
    m_plateFor = QSize();
    // 保留副本所在的周期偏移，避免模型刷新时把平铺副本拽回原周期。
    setPos(m_record.rect.topLeft() + m_tileOffset);
    update();
}

// 惰性创建并启动一个 QPropertyAnimation：首次调用时新建绑定 property 的动画，
// 之后复用；每次 stop 后重设时长/缓动/终点并 start，不会并发动画打架。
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

// 四个 Q_PROPERTY 的 WRITE：由动画逐帧写入对应进度并触发重绘；
// setExpandProgress 还按展开态调整 z 值使展开卡片浮在上层。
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

// 悬停态切换：140ms OutCubic 驱动 hoverProgress 0↔1（只驱动外扩与星标，绝不升级封面）。
void PosterCardItem::setHovered(bool hovered, bool animated)
{
    if (m_hovered == hovered)
        return;
    m_hovered = hovered;
    // Hover 只驱动状态反馈（外扩、收藏星标），绝不触发封面尺寸升级。
    animate(m_hoverAnim, "hoverProgress", hovered ? 1.0 : 0.0,
            animated ? 140 : 0, QEasingCurve::OutCubic);
}

// 展开态切换：180ms OutCubic 驱动 expandProgress；只在真正展开时调封面库 prewarm，
// 而 hover 不预热（对应 folia prewarmWallPosterArtwork 规则）。
void PosterCardItem::setExpanded(bool expanded, bool animated)
{
    if (m_expanded == expanded && qFuzzyCompare(m_expand, expanded ? 1.0 : 0.0))
        return;
    m_expanded = expanded;
    setZValue(expanded ? 2.0 : 1.0);
    // folia prewarmWallPosterArtwork()：只在真正展开时预热，而不是 hover。
    if (expanded)
        WallCoverLibrary::instance().prewarm(m_record.coverIndex,
                                             qCeil(qMax(cardRect().width(),
                                                         cardRect().height())));
    animate(m_expandAnim, "expandProgress", expanded ? 1.0 : 0.0,
            animated ? 180 : 0, QEasingCurve::OutCubic);
}

// 选中态切换：160ms OutCubic 驱动 selectionProgress 0↔1，加亮发丝线。
void PosterCardItem::setSelected(bool selected, bool animated)
{
    animate(m_selectionAnim, "selectionProgress", selected ? 1.0 : 0.0,
            animated ? 160 : 0, QEasingCurve::OutCubic);
}

// 压暗态切换：180ms OutCubic 驱动 dimProgress 0↔1，paint 时降低整体不透明度。
void PosterCardItem::setDimmed(bool dimmed, bool animated)
{
    animate(m_dimAnim, "dimProgress", dimmed ? 1.0 : 0.0,
            animated ? 180 : 0, QEasingCurve::OutCubic);
}

// 冒烟诊断：返回 paint / buildPlate 累计调用次数。
int PosterCardItem::paintCount() { return g_paintCount; }
int PosterCardItem::plateBuildCount() { return g_plateBuildCount; }

// 把静态层合成到一张 RGB32 不透明贴片：先填深底，有封面时依次绘封面、
// 底部渐变遮罩、左上角类型标签、标题与作者。RGB32 让逐帧贴图走快速 blit 分支。
QPixmap PosterCardItem::buildPlate(const QSize &target)
{
    ++g_plateBuildCount;
    // RGB32（无 alpha）让逐帧贴图走光栅引擎的快速 blit 分支，而不是
    // 全屏 alpha 混合；卡片是矩形且封面铺满，本来就该完全不透明。
    QImage image(target, QImage::Format_RGB32);
    image.fill(QColor(0x07, 0x07, 0x07).rgb());

    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    const QRectF box(QPointF(0, 0), QSizeF(target));

    if (!m_cover.isNull()) {
        // background-size: cover 裁剪 + 高质量缩放只在合成时做一次。
        drawArtwork(&painter, box);
        drawScrim(&painter, box);
        const qreal inset = qBound(10.0, box.width() * 0.045, 26.0);
        drawTypeBadge(&painter, box);
        drawTypography(&painter, box, inset);
    }
    painter.end();
    return QPixmap::fromImage(image);
}

// 绘制封面：计算等比居中裁剪的 source 矩形（background-size: cover 语义），
// 不拉伸变形，再高质量缩放到 box。
void PosterCardItem::drawArtwork(QPainter *painter, const QRectF &box)
{
    if (m_cover.isNull())
        return;

    // 等比居中裁剪，不拉伸变形。
    QRectF source(QPointF(0, 0), QSizeF(m_cover.width(), m_cover.height()));
    const qreal sourceAspect = source.width() / qMax<qreal>(1.0, source.height());
    const qreal boxAspect = box.width() / qMax<qreal>(1.0, box.height());
    if (sourceAspect > boxAspect) {
        const qreal w = source.height() * boxAspect;
        source.moveLeft((source.width() - w) / 2.0);
        source.setWidth(w);
    } else {
        const qreal h = source.width() / boxAspect;
        source.moveTop((source.height() - h) / 2.0);
        source.setHeight(h);
    }
    painter->drawPixmap(box, m_cover, source);
}

// 底部渐深遮罩：从卡片 42% 高度处 alpha=0 渐变到底部 alpha=190，
// 保证标题/作者在任何封面图上都满足对比度要求（>=4.5:1）。
void PosterCardItem::drawScrim(QPainter *painter, const QRectF &card)
{
    // 底部渐深遮罩，保证标题 / 作者在任何图片上都有足够对比度。
    QLinearGradient gradient(0.0, card.top() + card.height() * 0.42,
                             0.0, card.bottom());
    gradient.setColorAt(0.0, QColor(0, 0, 0, 0));
    gradient.setColorAt(1.0, QColor(0, 0, 0, 190));
    painter->fillRect(card, gradient);
}

// 绘制左上角类型标签（"歌曲"/"视频"）：64x42 物理像素、距上/左各 22、直角无圆角，
// 半透明深底 + 发丝描边 + 纸白居中文字。kind 为空时跳过。
void PosterCardItem::drawTypeBadge(QPainter *painter, const QRectF &box)
{
    if (m_record.kind.isEmpty())
        return;

    // 64x42 物理像素，距卡片上边缘 / 左边缘各 22 物理像素，直角无圆角。
    const QRectF badge(box.left() + kBadgeInset, box.top() + kBadgeInset,
                       kBadgeWidth, kBadgeHeight);
    const QFont font = ThemeManager::uiFont(qRound(kBadgeHeight * 0.48), QFont::DemiBold);

    painter->save();
    painter->setPen(QPen(paperWhite(34), 1.0));
    painter->setBrush(QColor(0x0A, 0x0A, 0x0C, 165));
    painter->drawRect(badge);
    painter->setFont(font);
    painter->setPen(paperWhite(240));
    painter->drawText(badge, Qt::AlignCenter, m_record.kind);
    painter->restore();
}

// 绘制底部标题与作者：字号按卡片高度自适应，过长用 elidedText 省略号裁切；
// 作者在下、标题在上，左对齐于 inset 处。两者都空时直接返回。
void PosterCardItem::drawTypography(QPainter *painter, const QRectF &card, qreal inset)
{
    if (m_record.title.isEmpty() && m_record.artist.isEmpty())
        return;

    const qreal titleSize = qBound(14.0, card.height() * 0.072, 38.0);
    const qreal artistSize = qMax(9.0, titleSize * 0.60);
    const QFont titleFont = ThemeManager::uiFont(qRound(titleSize), QFont::Bold);
    const QFont artistFont = ThemeManager::uiFont(qRound(artistSize), QFont::Normal);
    const QFontMetrics titleFm(titleFont);
    const QFontMetrics artistFm(artistFont);
    const qreal textWidth = qMax(1.0, card.width() - 2.0 * inset);

    const QString title = titleFm.elidedText(m_record.title, Qt::ElideRight, textWidth);
    const QString artist = artistFm.elidedText(m_record.artist, Qt::ElideRight, textWidth);

    const qreal artistY = card.bottom() - inset;
    const qreal titleY = artistY - artistFm.height() - titleSize * 0.16;

    painter->save();
    painter->setFont(artistFont);
    painter->setPen(paperWhite(205));
    painter->drawText(QRectF(card.left() + inset, artistY - artistFm.height(),
                             textWidth, artistFm.height() + 2.0),
                      Qt::AlignLeft | Qt::AlignBottom, artist);
    painter->setFont(titleFont);
    painter->setPen(paperWhite());
    painter->drawText(QRectF(card.left() + inset, titleY - titleFm.height(),
                             textWidth, titleFm.height() + 2.0),
                      Qt::AlignLeft | Qt::AlignBottom, title);
    painter->restore();
}

// 绘制右上角收藏星标：仅 hover 时按 m_hover 淡入（长期不占位）；
// 圆角深底 + 矢量五角星，favourite 为真时实心填充，否则空心描边。
void PosterCardItem::drawFavourite(QPainter *painter, const QRectF &card, qreal inset)
{
    if (m_hover <= 0.01)
        return;

    const qreal chip = qBound(22.0, card.height() * 0.085, 40.0);
    const QRectF box(card.right() - inset - chip, card.top() + inset, chip, chip);

    painter->save();
    // 收藏星标只在鼠标靠近该卡片时淡入，长期不占位。
    painter->setOpacity(painter->opacity() * m_hover);
    painter->setPen(QPen(paperWhite(40), 1.0));
    painter->setBrush(QColor(0x0A, 0x0A, 0x0C, 170));
    painter->drawRoundedRect(box, chip * 0.22, chip * 0.22);

    const QPainterPath star = starPath(box);
    painter->setPen(QPen(paperWhite(235), qMax(1.0, chip * 0.055),
                         Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->setBrush(m_record.favourite ? QBrush(paperWhite(220)) : QBrush(Qt::NoBrush));
    painter->drawPath(star);
    painter->restore();
}

// 逐帧绘制（热路径）：
//   1. 取相机缩放（不含 hover 外扩）算目标封面阶梯，必要时向封面库取一次；
//   2. 静态层 m_plate 只在阶梯/尺寸变化时合成一次，逐帧只 1:1 贴图；
//   3. 关掉 SmoothPixmapTransform、不设 clipRect 以走光栅快速分支；
//   4. 绘发丝线边框（按 hover/selection/expand 调透明度）与 hover 星标。
void PosterCardItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *)
{
    const QRectF card = cardRect();
    if (card.isEmpty())
        return;
    ++g_paintCount;

    // 在任何 hover 缩放之前取变换：设备像素只反映相机缩放，hover 不会拉大图。
    // 对应 folia useWallPosterArtwork(coverUrl, max(rect.w, rect.h) * pixelScale)。
    const QTransform &world = painter->worldTransform();
    const qreal scale = qMax(qAbs(world.m11()), qAbs(world.m22()));
    const qreal dpr = painter->device() ? painter->device()->devicePixelRatioF() : 1.0;
    const qreal effectiveScale = qMax(0.01, scale) * dpr;
    const int devicePixels = qCeil(qMax(card.width(), card.height()) * effectiveScale);
    const int step = WallCoverLibrary::resolveCoverSizeStep(devicePixels);

    // 目标阶梯未就绪（或需要升级）时才向封面库取一次；命中缓存几乎零成本。
    if (!m_coverExternal && (m_cover.isNull() || step > m_coverStep)) {
        m_cover = WallCoverLibrary::instance().pickDisplay(m_record.coverIndex, devicePixels);
        m_coverStep = m_cover.isNull() ? 0 : step;
        m_plate = QPixmap();
        m_plateFor = QSize();
    }

    // 静态层只在阶梯或目标设备尺寸变化时合成一次，不进入逐帧热路径。
    const QSize target(qMax(1, qCeil(card.width() * effectiveScale)),
                       qMax(1, qCeil(card.height() * effectiveScale)));
    if (!m_cover.isNull() && (m_plate.isNull() || m_plateFor != target)) {
        m_plate = buildPlate(target);
        m_plateFor = target;
    }

    const ThemePalette &palette = ThemeManager::instance().palette();
    const bool hasArtwork = !m_plate.isNull();

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    // 合成贴片已按目标设备像素预渲染，逐帧只是近 1:1 贴图；关掉逐帧的
    // 高质量插值，避免相机平移时每张卡片都做一次平滑缩放。
    painter->setRenderHint(QPainter::SmoothPixmapTransform, false);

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

    if (hasArtwork) {
        // plate 按设备像素预渲染，经相机变换后正好 1:1 落到屏幕上；
        // 不设 clipRect 以免光栅引擎走带裁剪的慢速变换分支。
        painter->drawPixmap(card, m_plate,
                            QRectF(QPointF(0, 0), QSizeF(m_plate.size())));
    }

    // 空画框 / 发丝线：无封面时完全透明，有封面时压淡避免双线感。
    const qreal state = qMax(m_selection, m_expand);
    const qreal base = hasArtwork ? 12.0 : 26.0;
    const int alpha = qBound(0, qRound(base + 34.0 * m_hover + 94.0 * state), 150);
    QColor line = withAlpha(palette.textPrimary, alpha);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(line, state > 0.01 ? 1.4 : 1.0));
    painter->drawRect(card.adjusted(0.5, 0.5, -0.5, -0.5));

    // 只有 hover 才出现的收藏星标留在动态层；静态文字已进入合成贴片。
    if (hasArtwork)
        drawFavourite(painter, card, qBound(10.0, card.width() * 0.045, 26.0));

    painter->restore();
}

} // namespace wall
