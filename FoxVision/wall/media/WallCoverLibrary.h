#pragma once

#include <QCache>
#include <QPixmap>
#include <QSet>
#include <QStringList>

namespace wall {

// ---------------------------------------------------------------------------
// WallCoverLibrary
// Qt/C++ port of the folia-major useWallPosterArtwork *strategy* (logic only,
// not the TypeScript code):
//   * a small pool of cover resources, deliberately reused across many cards
//   * size steps [256, 512, 1024] with a hard 1200 device-pixel cap
//   * decoded-variant cache, in-flight de-duplication, failed-variant cache
//   * pickDisplay() degrades to a smaller already-decoded variant while the
//     requested step is unavailable, so a card never flashes blank
//   * prewarm() is an explicit upgrade for real demand, never triggered by hover
// The library owns decoding and caching; PosterCardItem only draws.
// ---------------------------------------------------------------------------
class WallCoverLibrary
{
public:
    static WallCoverLibrary &instance();

    int     coverCount() const { return m_paths.size(); }
    QString coverPath(int index) const;

    static int maxCoverSize() { return 1200; }
    static int resolveCoverSizeStep(int devicePixels);

    // Best currently available variant for a card of `devicePixels` long edge.
    QPixmap pickDisplay(int coverIndex, int devicePixels);

    // Explicit upgrade on real demand (e.g. an expanded card). Hover never
    // calls this, matching folia's "no prewarm on hover" rule.
    void prewarm(int coverIndex, int devicePixels);

    // Diagnostics used by the smoke tests.
    int decodedVariantCount() const { return m_decoded.count(); }
    int failedVariantCount() const { return m_failed.size(); }
    int cacheCostKb() const { return m_decoded.totalCost(); }

private:
    WallCoverLibrary();

    static quint64 variantKey(int coverIndex, int step);
    QPixmap decode(int coverIndex, int step);
    QPixmap bestDecodedBelow(int coverIndex, int step) const;

    QStringList m_paths;
    QCache<quint64, QPixmap> m_decoded;   // decodedVariants, bounded by memory
    QSet<quint64>            m_decoding;  // decodingVariants (in-flight de-dup)
    QSet<quint64>            m_failed;    // failedVariants
};

} // namespace wall
