#pragma once

#include <QColor>
#include <QRectF>
#include <QString>

namespace wall {

// ---------------------------------------------------------------------------
// PosterRecord
// Plain value object describing one poster card. Lives in world coordinates;
// the camera never mutates it except through explicit user edits.
// ---------------------------------------------------------------------------
enum class CardShape {
    Square = 0,   // 1 : 1
    Portrait = 1, // 1 : 1.42
    Tall = 2,     // 1 : 1.85
    Wide = 3      // 2.9 : 1 (cover on the left, meta on the right)
};

struct PosterRecord
{
    int      id         = -1;
    QString  title;
    QString  artist;
    QString  album;
    QString  category;      // ALBUM / SINGLE / EP / LIVE
    QString  kind;          // "歌曲" / "视频" — persistent type badge on the card
    QString  code;          // N° / catalogue label, e.g. "A-014"
    int      coverIndex = -1; // index into WallCoverLibrary; artwork may be reused
    int      durationSec = 0;
    int      year        = 2026;
    int      trackCount  = 1;
    bool     favourite   = false;

    CardShape shape  = CardShape::Square;
    QRectF    rect;             // world-space geometry (top-left + size)
    quint32   seed   = 0;       // drives the procedural cover art
    QColor    accent;           // per-card accent used for glow / chips

    QSizeF size() const { return rect.size(); }
    bool   isWide() const { return shape == CardShape::Wide; }

    QString durationText() const
    {
        const int m = durationSec / 60;
        const int s = durationSec % 60;
        return QStringLiteral("%1:%2").arg(m).arg(s, 2, 10, QLatin1Char('0'));
    }
};

} // namespace wall
