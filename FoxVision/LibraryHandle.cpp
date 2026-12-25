#include "LibraryHandle.h"

#include <QEnterEvent>
#include <QFont>
#include <QFontMetrics>
#include <QGraphicsOpacityEffect>
#include <QPainter>
#include <QPainterPath>
#include <QVariantAnimation>

namespace {
// 半透明深色底：静态约 0.59 不透明，hover 提亮到约 0.80。
// 浅色文字在合成后的深底上对比度远高于 4.5:1。
const QColor kBase(0x16, 0x18, 0x1C);
constexpr int kBaseAlpha = 150;
constexpr int kHoverAlphaBoost = 55;
const QColor kText(0xF0, 0xF2, 0xF5);
const QColor kHairline(0xE6, 0xEA, 0xF0);
const QColor kFocusRing(0x9A, 0xA2, 0xAE);
} // namespace

LibraryHandle::LibraryHandle(QWidget *parent)
    : QAbstractButton(parent)
{
    setObjectName(QStringLiteral("libraryHandle"));
    setAttribute(Qt::WA_TranslucentBackground);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    setFixedSize(LibraryHandleMetrics::Width, LibraryHandleMetrics::Height);
    // 文字虽由 paintEvent 竖排自绘，仍写入按钮的 text()：便于可访问性、
    // 键盘/辅助技术读取，也让冒烟能直接断言标签内容。
    setText(QStringLiteral("书库"));
    setToolTip(QStringLiteral("书库"));

    // 整体透明度用于滑入渐显，与自身半透明底色叠加但不冲突。
    m_opacity = new QGraphicsOpacityEffect(this);
    m_opacity->setOpacity(0.0);
    setGraphicsEffect(m_opacity);
    hide();
}

void LibraryHandle::syncGeometry(const QSize &contentSize)
{
    m_contentSize = contentSize;
    applyRevealGeometry();
}

void LibraryHandle::applyRevealGeometry()
{
    const int w = width();
    const int h = height();
    // 滑出时整枚书签藏在左边界之外；reveal=1 时贴在 LeftEdge 上。
    const int x = qRound(LibraryHandleMetrics::LeftEdge
                         - (1.0 - m_reveal) * (w + LibraryHandleMetrics::LeftEdge));
    const int y = qMax(0, qRound((m_contentSize.height() - h) / 2.0));
    const QRect target(x, y, w, h);
    if (geometry() != target)
        setGeometry(target);
    if (m_opacity)
        m_opacity->setOpacity(m_reveal);
}

void LibraryHandle::setReveal(qreal value)
{
    m_reveal = qBound(0.0, value, 1.0);
    applyRevealGeometry();
    update();
}

void LibraryHandle::animateReveal(qreal to, int durationMs, QEasingCurve::Type curve)
{
    if (m_anim) {
        m_anim->stop();
        m_anim->deleteLater();
        m_anim = nullptr;
    }
    if (qAbs(to - m_reveal) < 1e-4) {
        setReveal(to);
        if (to <= 0.0) {
            m_shown = false;
            hide();
        }
        return;
    }

    auto *anim = new QVariantAnimation(this);
    m_anim = anim;
    anim->setStartValue(m_reveal);
    anim->setEndValue(to);
    anim->setDuration(durationMs);
    anim->setEasingCurve(curve);
    connect(anim, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &v) { setReveal(v.toReal()); });
    connect(anim, &QVariantAnimation::finished, this, [this, to, anim]() {
        setReveal(to);
        if (m_anim == anim) {
            m_anim->deleteLater();
            m_anim = nullptr;
        }
        if (to <= 0.0) {
            m_shown = false;
            hide();
        }
    });
    anim->start();
}

void LibraryHandle::slideIn()
{
    m_shown = true;
    show();
    raise();
    // Folia PanelHandle：出现 240ms easeOut；退出更快。
    animateReveal(1.0, 240, QEasingCurve::OutCubic);
}

void LibraryHandle::slideOut()
{
    animateReveal(0.0, 180, QEasingCurve::InCubic);
}

void LibraryHandle::animateHover(qreal to)
{
    if (m_hoverAnim) {
        m_hoverAnim->stop();
        m_hoverAnim->deleteLater();
        m_hoverAnim = nullptr;
    }
    auto *anim = new QVariantAnimation(this);
    m_hoverAnim = anim;
    anim->setStartValue(m_hover);
    anim->setEndValue(to);
    anim->setDuration(160);       // Folia 反馈 160ms ease-out
    anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_hover = v.toReal();
        update();
    });
    connect(anim, &QVariantAnimation::finished, this, [this, anim]() {
        if (m_hoverAnim == anim) {
            m_hoverAnim->deleteLater();
            m_hoverAnim = nullptr;
        }
    });
    anim->start();
}

void LibraryHandle::enterEvent(QEnterEvent *event)
{
    QAbstractButton::enterEvent(event);
    animateHover(1.0);
}

void LibraryHandle::leaveEvent(QEvent *event)
{
    QAbstractButton::leaveEvent(event);
    animateHover(0.0);
}

void LibraryHandle::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF box = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath path;
    path.addRoundedRect(box, LibraryHandleMetrics::Radius, LibraryHandleMetrics::Radius);

    // 按下时略微压暗，给出即时触感反馈（不做位移动画，避免跳动）。
    const qreal press = isDown() ? 0.18 : 0.0;
    QColor fill = kBase;
    fill.setAlpha(qRound(kBaseAlpha + kHoverAlphaBoost * m_hover - 26 * press));
    painter.fillPath(path, fill);

    painter.setPen(QPen(QColor(kHairline.red(), kHairline.green(), kHairline.blue(),
                               qRound(24 + 46 * m_hover)),
                        1.0));
    painter.drawPath(path);

    if (hasFocus()) {
        painter.setPen(QPen(QColor(kFocusRing.red(), kFocusRing.green(), kFocusRing.blue(), 170),
                            1.2));
        painter.drawRoundedRect(box.adjusted(2.0, 2.0, -2.0, -2.0),
                                LibraryHandleMetrics::Radius - 2.0,
                                LibraryHandleMetrics::Radius - 2.0);
    }

    // 「书库」竖排：中文竖排本就是正立逐字排列，不是把英文单词逐字符拆开。
    QFont f = font();
    f.setPixelSize(13);
    f.setBold(true);
    painter.setFont(f);
    painter.setPen(QColor(kText.red(), kText.green(), kText.blue(),
                          qRound(212 + 40 * m_hover)));
    const QFontMetrics fm(f);
    const QString text = QStringLiteral("书库");
    const qreal lineH = fm.height() + 2.0;
    qreal top = (height() - lineH * text.size()) / 2.0;
    for (int i = 0; i < text.size(); ++i) {
        painter.drawText(QRectF(0.0, top, width(), lineH),
                         Qt::AlignHCenter | Qt::AlignVCenter,
                         QString(text.at(i)));
        top += lineH;
    }
}
