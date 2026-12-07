#include "ui/WallOverlayPanel.h"

#include "ui/Theme.h"

#include <QFontMetricsF>
#include <QGraphicsDropShadowEffect>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
#include <QVariantAnimation>

namespace wall {

namespace {
constexpr qreal kPanelRadius = 22.0;
constexpr int   kPadding     = 20;
} // namespace

WallOverlayPanel::WallOverlayPanel(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setMouseTracking(true);
    setCursor(Qt::ArrowCursor);

    auto *shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(44);
    shadow->setOffset(0, 14);
    shadow->setColor(QColor(0, 0, 0, 150));
    setGraphicsEffect(shadow);

    m_accent = ThemeManager::instance().palette().accent;
    m_nextAccent = m_accent;

    connect(&ThemeManager::instance(), &ThemeManager::changed, this, [this]() { update(); });
}

QSize WallOverlayPanel::sizeHint() const
{
    return QSize(660, 106);
}

QSize WallOverlayPanel::minimumSizeHint() const
{
    return QSize(460, 106);
}

QStringList WallOverlayPanel::chipLabels()
{
    return { QStringLiteral("全部"), QStringLiteral("收藏"), QStringLiteral("播放中") };
}

QVector<QRectF> WallOverlayPanel::chipRects() const
{
    const QFont f = ThemeManager::uiFont(11, QFont::DemiBold, 0.2);
    const QFontMetricsF fm(f);
    const QStringList labels = chipLabels();

    QVector<QRectF> rects;
    rects.reserve(labels.size());

    const qreal chipH = 27.0;
    const qreal gap   = 8.0;
    qreal total = 0.0;
    for (const QString &label : labels)
        total += fm.horizontalAdvance(label) + 24.0;
    total += gap * (labels.size() - 1);

    qreal x = width() - kPadding - total;
    const qreal y = height() - kPadding - chipH + 2.0;
    for (const QString &label : labels) {
        const qreal w = fm.horizontalAdvance(label) + 24.0;
        rects.push_back(QRectF(x, y, w, chipH));
        x += w + gap;
    }
    return rects;
}

void WallOverlayPanel::setFade(qreal v)
{
    m_fade = v;
    update();
}

void WallOverlayPanel::setHeadline(const QString &eyebrow, const QString &title,
                                   const QString &subtitle, const QColor &accent, bool animated)
{
    if (eyebrow == m_eyebrow && title == m_title && subtitle == m_subtitle && accent == m_accent)
        return;

    if (!animated || m_fade < 0.99) {
        m_eyebrow = eyebrow;
        m_title = title;
        m_subtitle = subtitle;
        m_accent = accent;
        m_fade = 1.0;
        update();
        return;
    }

    m_nextEyebrow = eyebrow;
    m_nextTitle = title;
    m_nextSubtitle = subtitle;
    m_nextAccent = accent;
    m_pendingSwap = true;

    if (m_fadeAnim) {
        m_fadeAnim->stop();
        m_fadeAnim->deleteLater();
        m_fadeAnim = nullptr;
    }

    auto *anim = new QVariantAnimation(this);
    m_fadeAnim = anim;
    anim->setStartValue(1.0);
    anim->setEndValue(0.0);
    anim->setDuration(110);
    anim->setEasingCurve(QEasingCurve::OutQuad);

    connect(anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        setFade(v.toReal());
    });

    connect(anim, &QVariantAnimation::finished, this, [this]() {
        if (m_pendingSwap) {
            m_eyebrow = m_nextEyebrow;
            m_title = m_nextTitle;
            m_subtitle = m_nextSubtitle;
            m_accent = m_nextAccent;
            m_pendingSwap = false;
        }
        auto *in = new QVariantAnimation(this);
        in->setStartValue(0.0);
        in->setEndValue(1.0);
        in->setDuration(190);
        in->setEasingCurve(QEasingCurve::OutCubic);
        connect(in, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            setFade(v.toReal());
        });
        connect(in, &QVariantAnimation::finished, in, &QObject::deleteLater);
        in->start();
    });

    anim->start();
}

void WallOverlayPanel::setStatsText(const QString &text)
{
    if (m_stats == text)
        return;
    m_stats = text;
    update();
}

void WallOverlayPanel::setLens(int lens)
{
    if (m_lens == lens)
        return;
    m_lens = lens;
    update();
}

void WallOverlayPanel::paintEvent(QPaintEvent *)
{
    const ThemePalette &pal = ThemeManager::instance().palette();

    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);

    const QRectF r = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);

    QLinearGradient fill(r.topLeft(), r.bottomLeft());
    QColor top = pal.surface;
    QColor bottom = pal.surface;
    if (pal.dark) {
        top.setAlpha(238);
        bottom.setAlpha(214);
    }
    fill.setColorAt(0.0, top);
    fill.setColorAt(1.0, bottom);

    QPainterPath path;
    path.addRoundedRect(r, kPanelRadius, kPanelRadius);
    p.fillPath(path, fill);

    // Top inner highlight — gives the panel a subtle glass edge.
    QLinearGradient sheen(r.topLeft(), QPointF(r.left(), r.top() + r.height() * 0.45));
    sheen.setColorAt(0.0, QColor(255, 255, 255, pal.dark ? 26 : 210));
    sheen.setColorAt(1.0, QColor(255, 255, 255, 0));
    p.save();
    p.setClipPath(path);
    p.fillRect(QRectF(r.left(), r.top(), r.width(), r.height() * 0.45), sheen);
    p.restore();

    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(pal.borderStrong, 1.0));
    p.drawPath(path);

    p.setOpacity(qBound(0.0, 0.35 + 0.65 * m_fade, 1.0));

    // Accent bar.
    QLinearGradient bar(QPointF(24, r.top() + 26), QPointF(24, r.bottom() - 26));
    bar.setColorAt(0.0, m_accent);
    bar.setColorAt(1.0, QColor(m_accent.red(), m_accent.green(), m_accent.blue(), 40));
    p.setPen(Qt::NoPen);
    p.setBrush(bar);
    p.drawRoundedRect(QRectF(24, r.top() + 26, 3, 46), 1.5, 1.5);

    const qreal textLeft = 40.0;
    const QVector<QRectF> chips = chipRects();
    const qreal textRight = (chips.isEmpty() ? width() - kPadding : chips.first().left() - 18.0);
    const qreal textWidth = qMax(80.0, textRight - textLeft);

    // Eyebrow.
    QFont eyebrowFont = ThemeManager::monoFont(9, QFont::DemiBold, 1.6);
    p.setFont(eyebrowFont);
    p.setPen(QColor(m_accent.red(), m_accent.green(), m_accent.blue(), 235));
    p.drawText(QRectF(textLeft, r.top() + 18, textWidth, 14),
               Qt::AlignLeft | Qt::AlignVCenter,
               m_eyebrow.toUpper());

    // Stats, top right.
    if (!m_stats.isEmpty()) {
        p.setFont(ThemeManager::monoFont(9, QFont::Normal, 0.6));
        p.setPen(pal.textMuted);
        p.drawText(QRectF(r.right() - 220 - kPadding, r.top() + 18, 220, 14),
                   Qt::AlignRight | Qt::AlignVCenter, m_stats);
    }

    // Title.
    const QFont titleFont = ThemeManager::uiFont(22, QFont::DemiBold, 0.2);
    p.setFont(titleFont);
    p.setPen(pal.textPrimary);
    const QFontMetricsF tfm(titleFont);
    p.drawText(QRectF(textLeft, r.top() + 34, textWidth, tfm.height()),
               Qt::AlignLeft | Qt::AlignVCenter,
               tfm.elidedText(m_title, Qt::ElideRight, textWidth));

    // Subtitle.
    const QFont subFont = ThemeManager::uiFont(11, QFont::Normal, 0.2);
    p.setFont(subFont);
    p.setPen(pal.textSecondary);
    const QFontMetricsF sfm(subFont);
    p.drawText(QRectF(textLeft, r.top() + 60, textWidth, sfm.height() + 2),
               Qt::AlignLeft | Qt::AlignVCenter,
               sfm.elidedText(m_subtitle, Qt::ElideRight, textWidth));

    // Lens chips.
    const QStringList labels = chipLabels();
    const QFont chipFont = ThemeManager::uiFont(11, QFont::DemiBold, 0.2);
    p.setFont(chipFont);
    for (int i = 0; i < chips.size() && i < labels.size(); ++i) {
        const QRectF cr = chips.at(i);
        const bool active = (i == m_lens);
        const bool hovered = (i == m_hoverChip);

        QColor bg = active ? QColor(m_accent.red(), m_accent.green(), m_accent.blue(), 236)
                           : QColor(255, 255, 255, pal.dark ? (hovered ? 26 : 12) : (hovered ? 160 : 90));
        if (!pal.dark && !active)
            bg = QColor(0, 0, 0, hovered ? 26 : 14);

        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawRoundedRect(cr, cr.height() / 2.0, cr.height() / 2.0);

        if (!active) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(pal.border, 1.0));
            p.drawRoundedRect(cr, cr.height() / 2.0, cr.height() / 2.0);
        }

        p.setPen(active ? pal.accentText : pal.textSecondary);
        p.drawText(cr, Qt::AlignCenter, labels.at(i));
    }

    p.setOpacity(1.0);
}

void WallOverlayPanel::mouseMoveEvent(QMouseEvent *event)
{
    const QVector<QRectF> chips = chipRects();
    int hovered = -1;
    for (int i = 0; i < chips.size(); ++i) {
        if (chips.at(i).contains(event->position())) {
            hovered = i;
            break;
        }
    }
    if (hovered != m_hoverChip) {
        m_hoverChip = hovered;
        setCursor(hovered >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
    QWidget::mouseMoveEvent(event);
}

void WallOverlayPanel::mousePressEvent(QMouseEvent *event)
{
    const QVector<QRectF> chips = chipRects();
    for (int i = 0; i < chips.size(); ++i) {
        if (chips.at(i).contains(event->position())) {
            setLens(i);
            emit lensChanged(i);
            event->accept();
            return;
        }
    }
    QWidget::mousePressEvent(event);
}

void WallOverlayPanel::leaveEvent(QEvent *event)
{
    if (m_hoverChip != -1) {
        m_hoverChip = -1;
        update();
    }
    QWidget::leaveEvent(event);
}

} // namespace wall
