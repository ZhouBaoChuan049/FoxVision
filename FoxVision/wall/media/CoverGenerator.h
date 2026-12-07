#pragma once

#include <QColor>
#include <QImage>

namespace wall {

// ---------------------------------------------------------------------------
// CoverGenerator
// Deterministic, dependency-free artwork generator. Every card gets a unique
// but reproducible cover so the demo needs no binary image assets at all.
// Runs on worker threads: it only touches QImage and QPainter.
// ---------------------------------------------------------------------------
class CoverGenerator
{
public:
    // Accent colour extracted from the same seed (used for chips / glow so the
    // card chrome matches its artwork).
    static QColor accentFor(quint32 seed);

    // Renders a `w` x `h` cover. Thread-safe.
    static QImage render(quint32 seed, int w, int h);
};

} // namespace wall
