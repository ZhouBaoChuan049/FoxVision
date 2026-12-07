#include "ui/VignetteOverlay.h"

#include "ui/Theme.h"

#include <QPainter>
#include <QPixmap>
#include <QRadialGradient>
#include <QtMath>

namespace wall {

VignetteOverlay::VignetteOverlay(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAttribute(Qt::WA_TranslucentBackground, true);
    connect(&ThemeManager::instance(), &ThemeManager::changed, this, [this]() {
        m_cache = QPixmap();
        update();
    });
}

void VignetteOverlay::resizeEvent(QResizeEvent *event)
{
    m_cache = QPixmap();
    QWidget::resizeEvent(event);
}

void VignetteOverlay::rebuildCache()
{
    if (width() <= 0 || height() <= 0)
        return;

    const ThemePalette &pal = ThemeManager::instance().palette();
    const qreal dpr = devicePixelRatioF();

    QPixmap pm(QSize(int(width() * dpr), int(height() * dpr)));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QPointF center(width() / 2.0, height() / 2.0);
    const qreal radius = qSqrt(qreal(width()) * width() + qreal(height()) * height()) * 0.62;

    QColor deep = pal.backgroundDeep;

    QRadialGradient vig(center, radius);
    vig.setColorAt(0.00, QColor(deep.red(), deep.green(), deep.blue(), 0));
    vig.setColorAt(0.55, QColor(deep.red(), deep.green(), deep.blue(), pal.dark ? 24 : 10));
    vig.setColorAt(1.00, QColor(deep.red(), deep.green(), deep.blue(), pal.dark ? 158 : 70));
    p.fillRect(rect(), vig);

    QLinearGradient top(0, 0, 0, height() * 0.34);
    top.setColorAt(0.0, QColor(deep.red(), deep.green(), deep.blue(), pal.dark ? 140 : 34));
    top.setColorAt(1.0, QColor(deep.red(), deep.green(), deep.blue(), 0));
    p.fillRect(QRectF(0, 0, width(), height() * 0.34), top);

    QLinearGradient bottom(0, height() * 0.78, 0, height());
    bottom.setColorAt(0.0, QColor(deep.red(), deep.green(), deep.blue(), 0));
    bottom.setColorAt(1.0, QColor(deep.red(), deep.green(), deep.blue(), pal.dark ? 118 : 28));
    p.fillRect(QRectF(0, height() * 0.78, width(), height() * 0.22), bottom);

    p.end();
    m_cache = pm;
}

void VignetteOverlay::paintEvent(QPaintEvent *)
{
    if (m_cache.isNull() || m_cache.size() != size() * devicePixelRatioF())
        rebuildCache();
    if (m_cache.isNull())
        return;

    QPainter p(this);
    p.drawPixmap(0, 0, m_cache);
}

} // namespace wall
