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
// 扁平调色板值类型：集中定义 wall 所需的全部颜色。
// 卡片、场景与覆盖层组件统一从这里取色，切换主题只需一次 changed 信号。
struct ThemePalette
{
    bool   dark          = true;    // 是否为暗色主题

    QColor background;             // 无限画布的最远底色
    QColor backgroundDeep;         // 暗角 / 外围压暗
    QColor surface;                // 浮层面板底色
    QColor surfaceRaised;          // 宽卡主体底色
    QColor surfaceHover;           // 悬浮态表面色
    QColor border;                 // 1px 发丝线边框
    QColor borderStrong;           // 强调边框（hover/选中）

    QColor textPrimary;            // 主文字
    QColor textSecondary;          // 次级文字
    QColor textMuted;              // 弱化文字

    QColor accent;                 // 强调色（Folia 中为中性纸白，不用彩色）
    QColor accentSoft;             // 柔和强调底色
    QColor accentText;             // 叠在 accent 填充上的文字色

    QColor shadow;                 // 阴影色
    QColor gridDot;                // 参考网格点色
    QColor scrim;                  // 卡片文字下方的渐变遮罩
};

// ---------------------------------------------------------------------------
// ThemeManager  (singleton)
// ---------------------------------------------------------------------------
// 主题单例服务：持有当前 ThemePalette，切换明暗时发出 changed 信号，
// 并提供统一的 UI / 等宽字体工厂，保证全 wall 字体族一致。
class ThemeManager : public QObject
{
    Q_OBJECT

public:
    // 全局唯一实例（函数内静态对象）。
    static ThemeManager &instance();

    // 只读访问当前调色板；切换主题会整体替换它。
    const ThemePalette &palette() const { return m_palette; }

    // 当前是否为暗色主题（等价于 palette().dark）。
    bool isDark() const { return m_palette.dark; }

    // 显式设置暗/亮主题；若与当前相同则无动作，否则替换调色板并发 changed。
    void setDark(bool dark);

    // 反转当前明暗主题（setDark(!isDark())）。
    void toggle();

    // Typography helpers. Sizes are in device independent pixels.
    // 字体工厂：字号单位为设备无关像素；weight 为 QFont::Weight；
    // letterSpacing 为绝对字距（像素，0 表示默认）。
    static QFont uiFont(int pixelSize, int weight = QFont::Normal, qreal letterSpacing = 0.0);
    static QFont monoFont(int pixelSize, int weight = QFont::DemiBold, qreal letterSpacing = 0.0);

signals:
    // 主题切换后广播，连接方（如 PosterWallPage::applyTheme）据此重绘。
    void changed();

private:
    // 私有构造：调用 applyPalette() 以默认暗色主题初始化。
    explicit ThemeManager(QObject *parent = nullptr);

    // 把 m_palette 置为默认暗色主题（makeDark()）。
    void applyPalette();

    ThemePalette m_palette;   // 当前生效的调色板
};

} // namespace wall
