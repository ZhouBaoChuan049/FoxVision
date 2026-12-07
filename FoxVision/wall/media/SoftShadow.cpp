#include "media/SoftShadow.h"

#include <QHash>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

#include <vector>

namespace wall {

namespace {

// Separable box blur on a single alpha channel (3 passes ≈ gaussian).
void boxBlurAlpha(std::vector<float> &src, int w, int h, int radius)
{
    if (radius <= 0)
        return;

    std::vector<float> tmp(src.size(), 0.0f);
    const float norm = 1.0f / float(radius * 2 + 1);

    for (int pass = 0; pass < 3; ++pass) {
        // horizontal
        for (int y = 0; y < h; ++y) {
            const int row = y * w;
            float sum = 0.0f;
            for (int i = -radius; i <= radius; ++i)
                sum += src[row + qBound(0, i, w - 1)];
            for (int x = 0; x < w; ++x) {
                tmp[row + x] = sum * norm;
                const int add = qBound(0, x + radius + 1, w - 1);
                const int sub = qBound(0, x - radius, w - 1);
                sum += src[row + add] - src[row + sub];
            }
        }
        // vertical
        for (int x = 0; x < w; ++x) {
            float sum = 0.0f;
            for (int i = -radius; i <= radius; ++i)
                sum += tmp[qBound(0, i, h - 1) * w + x];
            for (int y = 0; y < h; ++y) {
                src[y * w + x] = sum * norm;
                const int add = qBound(0, y + radius + 1, h - 1);
                const int sub = qBound(0, y - radius, h - 1);
                sum += tmp[add * w + x] - tmp[sub * w + x];
            }
        }
    }
}

struct Key
{
    int w, h, radius, blur;
    bool operator==(const Key &o) const
    {
        return w == o.w && h == o.h && radius == o.radius && blur == o.blur;
    }
};

size_t qHash(const Key &k, size_t seed = 0)
{
    return ::qHash(k.w, seed) ^ (::qHash(k.h, seed) << 1) ^ (::qHash(k.radius, seed) << 2)
           ^ (::qHash(k.blur, seed) << 3);
}

} // namespace

QPixmap SoftShadow::image(const QSizeF &core, qreal radius, int blur)
{
    static QHash<Key, QPixmap> cache;

    const int cw = qMax(1, qRound(core.width()));
    const int ch = qMax(1, qRound(core.height()));
    const int rad = qMax(0, qRound(radius));
    const int bl  = qBound(2, blur, 48);

    const Key key{ cw, ch, rad, bl };
    const auto it = cache.constFind(key);
    if (it != cache.constEnd())
        return it.value();

    const int margin = marginFor(bl);
    const int W = cw + margin * 2;
    const int H = ch + margin * 2;

    QImage mask(W, H, QImage::Format_Alpha8);
    mask.fill(Qt::transparent);
    {
        QPainter p(&mask);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        p.drawRoundedRect(QRectF(margin, margin, cw, ch), rad, rad);
    }

    std::vector<float> alpha(size_t(W) * size_t(H), 0.0f);
    for (int y = 0; y < H; ++y) {
        const uchar *line = mask.constScanLine(y);
        for (int x = 0; x < W; ++x)
            alpha[size_t(y) * W + x] = line[x];
    }

    boxBlurAlpha(alpha, W, H, qMax(1, bl / 2));

    QImage out(W, H, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    for (int y = 0; y < H; ++y) {
        auto *line = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < W; ++x) {
            const int a = qBound(0, int(alpha[size_t(y) * W + x]), 255);
            line[x] = qRgba(0, 0, 0, a);
        }
    }

    const QPixmap pm = QPixmap::fromImage(out);
    cache.insert(key, pm);
    return pm;
}

} // namespace wall
