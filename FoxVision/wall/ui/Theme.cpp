#include "ui/Theme.h"

#include <QFontDatabase>

namespace wall {

namespace {

ThemePalette makeDark()
{
    ThemePalette p;
    p.dark = true;

    // Folia 的中性纸色，不用金色/彩色强调。
    p.background     = QColor(0x07, 0x07, 0x07);
    p.backgroundDeep = QColor(0x05, 0x05, 0x05);
    p.surface        = QColor(0x17, 0x16, 0x14, 226);
    p.surfaceRaised  = QColor(0x1C, 0x1A, 0x18, 255);
    p.surfaceHover   = QColor(0x24, 0x22, 0x1F, 255);
    p.border         = QColor(0xF7, 0xF4, 0xEE, 18);
    p.borderStrong   = QColor(0xF7, 0xF4, 0xEE, 38);

    p.textPrimary    = QColor(0xF7, 0xF4, 0xEE);
    p.textSecondary  = QColor(0xF7, 0xF4, 0xEE, 160);
    p.textMuted      = QColor(0xF7, 0xF4, 0xEE, 104);

    p.accent         = QColor(0xF7, 0xF4, 0xEE);
    p.accentSoft     = QColor(0xF7, 0xF4, 0xEE, 32);
    p.accentText     = QColor(0x07, 0x07, 0x07);

    p.shadow         = QColor(0, 0, 0, 210);
    p.gridDot        = QColor(0xF7, 0xF4, 0xEE, 12);
    p.scrim          = QColor(0x07, 0x07, 0x07, 236);
    return p;
}

ThemePalette makeLight()
{
    ThemePalette p;
    p.dark = false;

    p.background     = QColor(0xFA, 0xFA, 0xF9);
    p.backgroundDeep = QColor(0xF0, 0xEF, 0xEB);
    p.surface        = QColor(0xFF, 0xFF, 0xFF, 232);
    p.surfaceRaised  = QColor(0xFF, 0xFF, 0xFF, 255);
    p.surfaceHover   = QColor(0xF5, 0xF4, 0xF0, 255);
    p.border         = QColor(0x1C, 0x19, 0x17, 18);
    p.borderStrong   = QColor(0x1C, 0x19, 0x17, 38);

    p.textPrimary    = QColor(0x1C, 0x19, 0x17);
    p.textSecondary  = QColor(0x1C, 0x19, 0x17, 158);
    p.textMuted      = QColor(0x1C, 0x19, 0x17, 104);

    p.accent         = QColor(0x1C, 0x19, 0x17);
    p.accentSoft     = QColor(0x1C, 0x19, 0x17, 32);
    p.accentText     = QColor(0xFA, 0xFA, 0xF9);

    p.shadow         = QColor(24, 20, 12, 96);
    p.gridDot        = QColor(0x1C, 0x19, 0x17, 16);
    p.scrim          = QColor(0x10, 0x11, 0x14, 214);
    return p;
}

QFont makeFont(const QStringList &families, int pixelSize, int weight, qreal spacing, bool mono)
{
    QFont f;
    f.setFamilies(families);
    f.setPixelSize(pixelSize);
    f.setWeight(static_cast<QFont::Weight>(weight));
    if (!qFuzzyIsNull(spacing))
        f.setLetterSpacing(QFont::AbsoluteSpacing, spacing);
    f.setStyleStrategy(QFont::PreferAntialias);
    Q_UNUSED(mono);
    return f;
}

} // namespace

ThemeManager::ThemeManager(QObject *parent)
    : QObject(parent)
{
    applyPalette();
}

ThemeManager &ThemeManager::instance()
{
    static ThemeManager s_instance;
    return s_instance;
}

void ThemeManager::setDark(bool dark)
{
    if (m_palette.dark == dark)
        return;
    m_palette = dark ? makeDark() : makeLight();
    emit changed();
}

void ThemeManager::toggle()
{
    setDark(!m_palette.dark);
}

void ThemeManager::applyPalette()
{
    m_palette = makeDark();
}

QFont ThemeManager::uiFont(int pixelSize, int weight, qreal letterSpacing)
{
    static const QStringList families = {
        QStringLiteral("Segoe UI Variable Text"),
        QStringLiteral("Segoe UI"),
        QStringLiteral("Microsoft YaHei UI"),
        QStringLiteral("PingFang SC"),
        QStringLiteral("Noto Sans CJK SC"),
        QStringLiteral("Inter"),
        QStringLiteral("DejaVu Sans")
    };
    return makeFont(families, pixelSize, weight, letterSpacing, false);
}

QFont ThemeManager::monoFont(int pixelSize, int weight, qreal letterSpacing)
{
    static const QStringList families = {
        QStringLiteral("Cascadia Mono"),
        QStringLiteral("Consolas"),
        QStringLiteral("JetBrains Mono"),
        QStringLiteral("DejaVu Sans Mono")
    };
    QFont f = makeFont(families, pixelSize, weight, letterSpacing, true);
    f.setStyleHint(QFont::Monospace);
    return f;
}

} // namespace wall
