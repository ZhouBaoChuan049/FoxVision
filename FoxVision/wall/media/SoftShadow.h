#pragma once

#include <QPixmap>
#include <QSizeF>

namespace wall {

// ---------------------------------------------------------------------------
// SoftShadow
// Pre-renders blurred rounded-rect shadows once per card size and reuses them.
// Blurring at paint time would cost milliseconds per card; a cached pixmap is
// a single blit.
// ---------------------------------------------------------------------------
class SoftShadow
{
public:
    // `core` is the rounded rect that casts the shadow, `blur` the soft radius.
    // The returned pixmap is `core` + 4*blur on each axis, with the core rect
    // starting at QPointF(2*blur, 2*blur) inside it.
    static QPixmap image(const QSizeF &core, qreal radius, int blur);
    static int     marginFor(int blur) { return blur * 2; }
};

} // namespace wall
