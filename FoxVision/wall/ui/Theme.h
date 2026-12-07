#pragma once

#include <QColor>
#include <QFont>
#include <QObject>

namespace wall {

// ---------------------------------------------------------------------------
// ThemePalette
// A flat value type describing every colour the wall needs. Cards, the scene
// and the overlay widgets all read from here so that switching themes is a
// single signal away.
// ---------------------------------------------------------------------------
struct ThemePalette
{
    bool   dark          = true;

    QColor background;             // far background of the infinite wall
    QColor backgroundDeep;         // vignette / outer darkness
    QColor surface;                // floating panels
    QColor surfaceRaised;          // card body for wide cards
    QColor surfaceHover;
    QColor border;                 // 1px hairlines
    QColor borderStrong;

    QColor textPrimary;
    QColor textSecondary;
    QColor textMuted;

    QColor accent;
    QColor accentSoft;
    QColor accentText;             // text drawn on top of accent fills

    QColor shadow;
    QColor gridDot;
    QColor scrim;                  // gradient under card typography
};

// ---------------------------------------------------------------------------
// ThemeManager  (singleton)
// ---------------------------------------------------------------------------
class ThemeManager : public QObject
{
    Q_OBJECT

public:
    static ThemeManager &instance();

    const ThemePalette &palette() const { return m_palette; }
    bool isDark() const { return m_palette.dark; }

    void setDark(bool dark);
    void toggle();

    // Typography helpers. Sizes are in device independent pixels.
    static QFont uiFont(int pixelSize, int weight = QFont::Normal, qreal letterSpacing = 0.0);
    static QFont monoFont(int pixelSize, int weight = QFont::DemiBold, qreal letterSpacing = 0.0);

signals:
    void changed();

private:
    explicit ThemeManager(QObject *parent = nullptr);
    void applyPalette();

    ThemePalette m_palette;
};

} // namespace wall
