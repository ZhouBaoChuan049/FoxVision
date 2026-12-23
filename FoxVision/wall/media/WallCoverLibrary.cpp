#include "media/WallCoverLibrary.h"

#include <QImage>
#include <QImageReader>
#include <QSize>
#include <QtGlobal>

namespace wall {

namespace {

// folia useWallPosterArtwork: COVER_SIZE_STEPS / COVER_MAX_SIZE.
constexpr int kSizeSteps[] = { 256, 512, 1024 };
constexpr int kCoverMaxSize = 1200;
// ~48 MB of decoded variants; QCache evicts least-recently-used ones.
constexpr int kCacheBudgetKb = 48 * 1024;

} // namespace

WallCoverLibrary::WallCoverLibrary()
{
    // Test artwork lives in the Qt resource system under short ASCII aliases.
    // The 8000x3556 / 37 MB source is represented by a 1400px scaled JPEG so
    // the executable and the decoder stay small; real video frames will be
    // injected later through PosterCardItem::setCover().
    m_paths = {
        QStringLiteral(":/image/test/cover01.jpg"),
        QStringLiteral(":/image/test/cover02.jpg"),
        QStringLiteral(":/image/test/cover03.jpg"),
        QStringLiteral(":/image/test/cover04.jpg"),
        QStringLiteral(":/image/test/cover05.jpg"),
        QStringLiteral(":/image/test/cover06.jpg"),
        QStringLiteral(":/image/test/cover07.jpg"),
        QStringLiteral(":/image/test/cover08.jpg"),
        QStringLiteral(":/image/test/cover09.png")
    };
    m_decoded.setMaxCost(kCacheBudgetKb);
}

WallCoverLibrary &WallCoverLibrary::instance()
{
    static WallCoverLibrary s_instance;
    return s_instance;
}

QString WallCoverLibrary::coverPath(int index) const
{
    if (index < 0 || index >= m_paths.size())
        return QString();
    return m_paths.at(index);
}

int WallCoverLibrary::resolveCoverSizeStep(int devicePixels)
{
    // resolveCoverSizeStep(): the first step that covers the requested size;
    // anything beyond the ladder is clamped to the hard maximum.
    const int want = qBound(1, devicePixels, kCoverMaxSize);
    for (int step : kSizeSteps) {
        if (step >= want)
            return step;
    }
    return kCoverMaxSize;
}

quint64 WallCoverLibrary::variantKey(int coverIndex, int step)
{
    return (quint64(quint32(coverIndex)) << 32) | quint64(quint32(step));
}

QPixmap WallCoverLibrary::decode(int coverIndex, int step)
{
    const quint64 key = variantKey(coverIndex, step);
    if (m_failed.contains(key) || m_decoding.contains(key))
        return QPixmap();
    if (QPixmap *ready = m_decoded.object(key))
        return *ready;

    // decodingVariants: never decode the same variant twice (also guards
    // against re-entrant paint while a decode is in progress).
    m_decoding.insert(key);

    const QString path = coverPath(coverIndex);
    QImage image;
    if (!path.isEmpty()) {
        QImageReader reader(path);
        reader.setAutoTransform(true);
        const QSize original = reader.size();
        if (original.isValid() && original.width() > 0 && original.height() > 0) {
            // Scale during decode, not after: the equivalent of folia asking
            // the artwork service for a specific cover size.
            reader.setScaledSize(original.scaled(QSize(step, step),
                                                 Qt::KeepAspectRatio));
            image = reader.read();
        }
        if (image.isNull()) {
            // Some formats do not report a size up front; fall back to a full
            // decode followed by a smooth downscale.
            QImageReader plain(path);
            plain.setAutoTransform(true);
            image = plain.read();
            if (!image.isNull())
                image = image.scaled(QSize(step, step), Qt::KeepAspectRatio,
                                     Qt::SmoothTransformation);
        }
    }

    m_decoding.remove(key);

    if (image.isNull()) {
        // failedVariants: a broken resource must not be retried every frame.
        m_failed.insert(key);
        return QPixmap();
    }

    auto *pixmap = new QPixmap(QPixmap::fromImage(image));
    const int costKb = qMax(1, int(image.sizeInBytes() / 1024));
    m_decoded.insert(key, pixmap, costKb);
    return *pixmap;
}

QPixmap WallCoverLibrary::bestDecodedBelow(int coverIndex, int step) const
{
    // folia pickDisplay(): while the requested step is not decoded, show the
    // largest already-decoded smaller variant instead of an empty card.
    for (int i = int(sizeof(kSizeSteps) / sizeof(kSizeSteps[0])) - 1; i >= 0; --i) {
        const int smaller = kSizeSteps[i];
        if (smaller >= step)
            continue;
        if (QPixmap *ready = m_decoded.object(variantKey(coverIndex, smaller)))
            return *ready;
    }
    return QPixmap();
}

QPixmap WallCoverLibrary::pickDisplay(int coverIndex, int devicePixels)
{
    if (coverIndex < 0 || coverIndex >= m_paths.size())
        return QPixmap();

    const int step = resolveCoverSizeStep(devicePixels);
    const quint64 key = variantKey(coverIndex, step);
    if (QPixmap *ready = m_decoded.object(key))
        return *ready;

    // Qt resources are local, so one synchronous decode per (cover, step) is
    // cheaper and far more predictable than an async pipeline here. The
    // caches above still give the same "never blank, never repeat" behaviour.
    const QPixmap made = decode(coverIndex, step);
    if (!made.isNull())
        return made;

    return bestDecodedBelow(coverIndex, step);
}

void WallCoverLibrary::prewarm(int coverIndex, int devicePixels)
{
    if (coverIndex < 0 || coverIndex >= m_paths.size())
        return;
    decode(coverIndex, resolveCoverSizeStep(devicePixels));
}

} // namespace wall
