#pragma once

#include <QHash>
#include <QPointF>
#include <QString>

namespace wall {

// ---------------------------------------------------------------------------
// WallEditStore
// Persists user-edited card positions as a small JSON file in the per-user
// application data directory. Kept separate from the model so the model stays
// free of I/O concerns.
// ---------------------------------------------------------------------------
class WallEditStore
{
public:
    static QString filePath();

    static QHash<int, QPointF> load();
    static bool save(const QHash<int, QPointF> &positions);
    static void clear();
};

} // namespace wall
