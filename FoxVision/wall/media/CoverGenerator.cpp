#include "media/CoverGenerator.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QtMath>

#include <random>

namespace wall {

namespace {

struct Palette
{
    QColor top;
    QColor bottom;
    QColor accent;
    QColor light;
};

const Palette kPalettes[] = {
    { QColor(0x1B, 0x1E, 0x36), QColor(0x4A, 0x3F, 0x6B), QColor(0xA9, 0xA0, 0xE8), QColor(0xD7, 0xD2, 0xFF) },
    { QColor(0x10, 0x20, 0x1F), QColor(0x2F, 0x6F, 0x63), QColor(0x7F, 0xD7, 0xC4), QColor(0xD2, 0xFF, 0xF4) },
    { QColor(0x2A, 0x14, 0x20), QColor(0x7A, 0x33, 0x50), QColor(0xF0, 0xA0, 0xB8), QColor(0xFF, 0xDC, 0xE6) },
    { QColor(0x2B, 0x1B, 0x10), QColor(0x8A, 0x5A, 0x34), QColor(0xE8, 0xB2, 0x6D), QColor(0xFF, 0xE9, 0xC9) },
    { QColor(0x0E, 0x1B, 0x2A), QColor(0x2E, 0x5F, 0x8A), QColor(0x8F, 0xC2, 0xE8), QColor(0xDC, 0xF1, 0xFF) },
    { QColor(0x1D, 0x1A, 0x14), QColor(0x5C, 0x53, 0x40), QColor(0xD8, 0xC7, 0x9A), QColor(0xF6, 0xEE, 0xD9) },
    { QColor(0x22, 0x12, 0x26), QColor(0x5A, 0x2F, 0x6B), QColor(0xC7, 0x9A, 0xE8), QColor(0xEE, 0xDA, 0xFF) },
    { QColor(0x0C, 0x1A, 0x16), QColor(0x35, 0x60, 0x4C), QColor(0x9B, 0xD8, 0xAE), QColor(0xDC, 0xFF, 0xE7) },
    { QColor(0x25, 0x10, 0x14), QColor(0x6E, 0x2A, 0x2A), QColor(0xE8, 0x9A, 0x8C), QColor(0xFF, 0xD9, 0xCF) },
    { QColor(0x14, 0x16, 0x1F), QColor(0x3C, 0x42, 0x56), QColor(0xB9, 0xC2, 0xD8), QColor(0xE7, 0xEC, 0xF7) },
    { QColor(0x1A, 0x16, 0x26), QColor(0x3E, 0x35, 0x57), QColor(0xB7, 0xA6, 0xE0), QColor(0xE6, 0xDE, 0xFF) },
    { QColor(0x10, 0x16, 0x14), QColor(0x2C, 0x3A, 0x33), QColor(0xA8, 0xC7, 0xB0), QColor(0xDD, 0xEF, 0xE2) },
};

constexpr int kPaletteCount = int(sizeof(kPalettes) / sizeof(kPalettes[0]));

Palette paletteFor(quint32 seed)
{
    return kPalettes[(seed >> 4) % kPaletteCount];
}

void drawSoftLight(QPainter &p, const QRectF &rect, const QPointF &center, qreal radius,
                   const QColor &color, int alpha)
{
    QRadialGradient g(center, radius);
    QColor inner = color;
    inner.setAlpha(alpha);
    QColor mid = color;
    mid.setAlpha(alpha / 3);
    QColor outer = color;
    outer.setAlpha(0);
    g.setColorAt(0.0, inner);
    g.setColorAt(0.55, mid);
    g.setColorAt(1.0, outer);
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawRect(rect);
}

// --- motifs ----------------------------------------------------------------
void motifRings(QPainter &p, const QRectF &r, std::mt19937 &rng, const QColor &c)
{
    std::uniform_real_distribution<double> u(0.0, 1.0);
    const QPointF center(r.left() + r.width() * (0.3 + u(rng) * 0.4),
                         r.top() + r.height() * (0.3 + u(rng) * 0.4));
    const int rings = 4 + int(u(rng) * 5);
    const qreal base = r.width() * (0.06 + u(rng) * 0.05);
    for (int i = 0; i < rings; ++i) {
        QColor col = c;
        col.setAlpha(120 - i * (90 / qMax(1, rings)));
        QPen pen(col);
        pen.setWidthF(qMax(1.0, r.width() * 0.006));
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        const qreal rad = base * (i + 1) * 1.35;
        p.drawEllipse(center, rad, rad);
    }
}

void motifBands(QPainter &p, const QRectF &r, std::mt19937 &rng, const QColor &c)
{
    std::uniform_real_distribution<double> u(0.0, 1.0);
    const qreal angle = -25.0 - u(rng) * 40.0;
    p.save();
    p.translate(r.center());
    p.rotate(angle);
    const int bands = 6 + int(u(rng) * 6);
    const qreal span = r.width() * 2.2;
    const qreal step = span / bands;
    for (int i = 0; i < bands; ++i) {
        QColor col = c;
        col.setAlpha(i % 2 == 0 ? 34 : 12);
        p.fillRect(QRectF(-span / 2 + i * step, -span / 2, step * (i % 3 == 0 ? 0.7 : 0.35), span), col);
    }
    p.restore();
}

void motifSun(QPainter &p, const QRectF &r, std::mt19937 &rng, const QColor &c)
{
    std::uniform_real_distribution<double> u(0.0, 1.0);
    const qreal horizon = r.top() + r.height() * (0.58 + u(rng) * 0.12);
    const QPointF sun(r.left() + r.width() * (0.25 + u(rng) * 0.5), horizon - r.height() * 0.16);
    const qreal rad = r.width() * (0.16 + u(rng) * 0.08);

    QRadialGradient g(sun, rad * 1.9);
    QColor c0 = c; c0.setAlpha(190);
    QColor c1 = c; c1.setAlpha(0);
    g.setColorAt(0.0, c0);
    g.setColorAt(1.0, c1);
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawEllipse(sun, rad * 1.9, rad * 1.9);

    QColor disc = c;
    disc.setAlpha(230);
    p.setBrush(disc);
    p.drawEllipse(sun, rad, rad);

    QColor line = c;
    line.setAlpha(70);
    QPen pen(line);
    pen.setWidthF(qMax(1.0, r.width() * 0.004));
    p.setPen(pen);
    p.drawLine(QPointF(r.left(), horizon), QPointF(r.right(), horizon));
    line.setAlpha(34);
    pen.setColor(line);
    p.setPen(pen);
    p.drawLine(QPointF(r.left(), horizon + r.height() * 0.055),
               QPointF(r.right(), horizon + r.height() * 0.055));
}

void motifDots(QPainter &p, const QRectF &r, std::mt19937 &rng, const QColor &c)
{
    std::uniform_real_distribution<double> u(0.0, 1.0);
    const int cols = 9 + int(u(rng) * 8);
    const qreal pad = r.width() * 0.12;
    const qreal cell = (r.width() - pad * 2) / (cols - 1);
    const qreal maxR = cell * 0.34;
    for (int y = 0; y < cols; ++y) {
        for (int x = 0; x < cols; ++x) {
            const qreal t = (x + y) / qreal(cols * 2);
            QColor col = c;
            col.setAlpha(int(20 + 90 * (1.0 - t)));
            p.setBrush(col);
            p.setPen(Qt::NoPen);
            const qreal rad = maxR * (0.25 + 0.75 * qAbs(qSin((x * 1.7 + y * 0.9) * 0.6)));
            p.drawEllipse(QPointF(pad + x * cell, pad + y * cell), rad, rad);
        }
    }
}

void motifArcs(QPainter &p, const QRectF &r, std::mt19937 &rng, const QColor &c)
{
    std::uniform_real_distribution<double> u(0.0, 1.0);
    const QPointF corner = u(rng) > 0.5 ? r.bottomLeft() : r.topRight();
    const int arcs = 5 + int(u(rng) * 5);
    p.setBrush(Qt::NoBrush);
    for (int i = 0; i < arcs; ++i) {
        QColor col = c;
        col.setAlpha(110 - i * (80 / qMax(1, arcs)));
        QPen pen(col);
        pen.setWidthF(qMax(1.0, r.width() * 0.005));
        p.setPen(pen);
        const qreal rad = r.width() * 0.10 + i * r.width() * 0.085;
        p.drawEllipse(corner, rad, rad);
    }
}

void motifMountains(QPainter &p, const QRectF &r, std::mt19937 &rng, const QColor &c)
{
    std::uniform_real_distribution<double> u(0.0, 1.0);
    const qreal baseY = r.top() + r.height() * (0.70 + u(rng) * 0.12);
    QPainterPath path;
    path.moveTo(r.left(), baseY);
    path.lineTo(r.left(), baseY);
    const int peaks = 3 + int(u(rng) * 3);
    qreal x = r.left();
    const qreal stepX = r.width() / peaks;
    path.lineTo(r.left(), baseY);
    for (int i = 0; i < peaks; ++i) {
        const qreal peakY = baseY - r.height() * (0.12 + u(rng) * 0.26);
        path.lineTo(x + stepX * 0.5, peakY);
        x += stepX;
        path.lineTo(x, baseY);
    }
    path.lineTo(r.right(), r.bottom());
    path.lineTo(r.left(), r.bottom());
    path.closeSubpath();

    QLinearGradient g(r.topLeft(), r.bottomLeft());
    QColor c0 = c; c0.setAlpha(120);
    QColor c1 = c; c1.setAlpha(30);
    g.setColorAt(0.0, c0);
    g.setColorAt(1.0, c1);
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawPath(path);
}

void motifBars(QPainter &p, const QRectF &r, std::mt19937 &rng, const QColor &c)
{
    std::uniform_real_distribution<double> u(0.0, 1.0);
    const int bars = 12 + int(u(rng) * 10);
    const qreal usable = r.width() * 0.72;
    const qreal x0 = r.left() + (r.width() - usable) / 2;
    const qreal bw = usable / bars * 0.55;
    const qreal baseY = r.top() + r.height() * 0.80;
    for (int i = 0; i < bars; ++i) {
        const qreal hgt = r.height() * (0.06 + 0.40 * u(rng) * u(rng));
        QColor col = c;
        col.setAlpha(int(40 + 90 * u(rng)));
        p.setPen(Qt::NoPen);
        p.setBrush(col);
        p.drawRoundedRect(QRectF(x0 + i * (usable / bars), baseY - hgt, bw, hgt), bw * 0.5, bw * 0.5);
    }
}

void drawGrain(QImage &img, std::mt19937 &rng, int amount)
{
    std::uniform_int_distribution<int> pick(0, img.width() * img.height() - 1);
    std::uniform_int_distribution<int> alpha(6, 16);
    std::uniform_int_distribution<int> tone(0, 1);

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    for (int i = 0; i < amount; ++i) {
        const int pos = pick(rng);
        const int x = pos % img.width();
        const int y = pos / img.width();
        const QColor c = tone(rng) ? QColor(255, 255, 255, alpha(rng))
                                   : QColor(0, 0, 0, alpha(rng));
        p.setPen(c);
        p.drawPoint(x, y);
    }
}

} // namespace

QColor CoverGenerator::accentFor(quint32 seed)
{
    return paletteFor(seed).accent;
}

QImage CoverGenerator::render(quint32 seed, int w, int h)
{
    if (w <= 0 || h <= 0)
        return QImage();

    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> u(0.0, 1.0);

    const Palette pal = paletteFor(seed);
    const QRectF rect(0, 0, w, h);

    QImage img(w, h, QImage::Format_ARGB32_Premultiplied);
    img.fill(pal.bottom);

    QPainter p(&img);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);

    // Base duotone gradient at a slight angle.
    const qreal ang = u(rng) * 3.14159265358979323846;
    const QPointF dir(qCos(ang) * w, qSin(ang) * h);
    QLinearGradient base(rect.center() - dir / 2.0, rect.center() + dir / 2.0);
    base.setColorAt(0.0, pal.top);
    base.setColorAt(1.0, pal.bottom);
    p.fillRect(rect, base);

    // Soft light leaks.
    const int blobs = 2 + int(u(rng) * 3);
    for (int i = 0; i < blobs; ++i) {
        const QPointF c(rect.left() + w * (-0.1 + 1.2 * u(rng)),
                        rect.top() + h * (-0.1 + 1.2 * u(rng)));
        const qreal rad = w * (0.25 + 0.45 * u(rng));
        QColor tint = (i % 3 == 0) ? pal.accent : pal.light;
        drawSoftLight(p, rect, c, rad, tint, 26 + int(46 * u(rng)));
    }

    // Geometric motif.
    const int motif = int(u(rng) * 7.0);
    switch (motif) {
    case 0: motifRings(p, rect, rng, pal.light); break;
    case 1: motifBands(p, rect, rng, pal.light); break;
    case 2: motifSun(p, rect, rng, pal.light); break;
    case 3: motifDots(p, rect, rng, pal.light); break;
    case 4: motifArcs(p, rect, rng, pal.light); break;
    case 5: motifMountains(p, rect, rng, pal.light); break;
    default: motifBars(p, rect, rng, pal.light); break;
    }

    // Bottom vignette so typography stays readable once the card paints its scrim.
    QLinearGradient vig(rect.topLeft(), rect.bottomLeft());
    vig.setColorAt(0.0, QColor(0, 0, 0, 0));
    vig.setColorAt(0.55, QColor(0, 0, 0, 12));
    vig.setColorAt(1.0, QColor(0, 0, 0, 90));
    p.fillRect(rect, vig);

    // Corner falloff.
    QRadialGradient corner(rect.center(), qMax(w, h) * 0.75);
    corner.setColorAt(0.55, QColor(0, 0, 0, 0));
    corner.setColorAt(1.0, QColor(0, 0, 0, 70));
    p.fillRect(rect, corner);

    p.end();

    drawGrain(img, rng, qMax(400, w * h / 220));
    return img;
}

} // namespace wall
