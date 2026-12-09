#include "TitleBar.h"

#include <QAbstractButton>
#include <QPainter>
#include <QPainterPath>
#include <QVariantAnimation>
#include <QEasingCurve>
#include <QMouseEvent>
#include <QEnterEvent>
#include <QCursor>
#include <QtGlobal>

namespace {

// 视觉细节（Qt 逻辑像素）
constexpr int   kButtonRadius   = 8;     // 悬停背景圆角半径
constexpr int   kHoverInsetX    = 4;     // 悬停背景左右各收 4px（比点击区域小）
constexpr int   kHoverInsetY    = 2;     // 悬停背景上下各收 2px
constexpr int   kButtonDrop     = 4;     // 按钮隐藏态向上偏移量
constexpr int   kCornerRadius   = 8;     // 与主界面圆角一致
constexpr int   kBlurRadius     = 14;    // 毛玻璃采样模糊半径
constexpr qreal kIconOpacity    = 0.75;  // 深色背景下图标默认透明度
constexpr qreal kPenWidth       = 1.5;

// 毛玻璃通透度：模糊层以略低于 1 的透明度绘制，让底层清晰画布透出一部分；
// 中性色调层压到极轻，只保留白色控件所需的最低对比。
constexpr qreal kGlassLayerOpacity = 0.45; // 模糊层不透明度（越小越通透）
constexpr int   kGlassTintAlpha    = 8;    // 中性色调层 alpha（原 72）

constexpr int   kBackdropAnimMs = 180;   // 背景透明度动画时长
constexpr int   kControlsAnimMs = 200;   // 按钮组动画时长
constexpr int   kHoverAnimMs    = 150;   // 按钮悬停透明度过渡时长

// 分离式 box blur：滑动窗口把复杂度从 O(w*h*r) 降到 O(w*h)。
// 条带随顶部栏显隐反复刷新，所以这里不能每次做三重循环。
QImage boxBlur(const QImage &input, int radius)
{
    if (input.isNull() || radius <= 0)
        return input;

    QImage src = input.convertToFormat(QImage::Format_ARGB32);
    QImage tmp(src.size(), src.format());
    const int w = src.width();
    const int h = src.height();
    const int divisor = radius * 2 + 1;

    auto addPixel = [](qint64 &a, qint64 &r, qint64 &g, qint64 &b, QRgb p) {
        a += qAlpha(p);
        r += qRed(p);
        g += qGreen(p);
        b += qBlue(p);
    };

    // 横向
    for (int y = 0; y < h; ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(src.constScanLine(y));
        QRgb *out = reinterpret_cast<QRgb *>(tmp.scanLine(y));
        qint64 a = 0, r = 0, g = 0, b = 0;
        for (int k = -radius; k <= radius; ++k)
            addPixel(a, r, g, b, row[qBound(0, k, w - 1)]);
        for (int x = 0; x < w; ++x) {
            out[x] = qRgba(int(r / divisor), int(g / divisor),
                           int(b / divisor), int(a / divisor));
            QRgb remove = row[qBound(0, x - radius, w - 1)];
            QRgb append = row[qBound(0, x + radius + 1, w - 1)];
            a += qAlpha(append) - qAlpha(remove);
            r += qRed(append) - qRed(remove);
            g += qGreen(append) - qGreen(remove);
            b += qBlue(append) - qBlue(remove);
        }
    }

    // 纵向
    for (int x = 0; x < w; ++x) {
        qint64 a = 0, r = 0, g = 0, b = 0;
        for (int k = -radius; k <= radius; ++k) {
            const QRgb *row = reinterpret_cast<const QRgb *>(tmp.constScanLine(qBound(0, k, h - 1)));
            addPixel(a, r, g, b, row[x]);
        }
        for (int y = 0; y < h; ++y) {
            QRgb *out = reinterpret_cast<QRgb *>(src.scanLine(y));
            out[x] = qRgba(int(r / divisor), int(g / divisor),
                           int(b / divisor), int(a / divisor));
            const QRgb *removeRow = reinterpret_cast<const QRgb *>(tmp.constScanLine(qBound(0, y - radius, h - 1)));
            const QRgb *appendRow = reinterpret_cast<const QRgb *>(tmp.constScanLine(qBound(0, y + radius + 1, h - 1)));
            a += qAlpha(appendRow[x]) - qAlpha(removeRow[x]);
            r += qRed(appendRow[x]) - qRed(removeRow[x]);
            g += qGreen(appendRow[x]) - qGreen(removeRow[x]);
            b += qBlue(appendRow[x]) - qBlue(removeRow[x]);
        }
    }

    return src;
}

// 顶部栏控制按钮：自定义绘制，悬停时仅按钮内部略小的圆角背景发生变化
class WindowControlButton : public QAbstractButton
{
public:
    enum Kind { FullScreen, Minimize, Maximize, Close };

    WindowControlButton(Kind kind, QWidget *parent, TitleBarWidget *bar)
        : QAbstractButton(parent)
        , m_kind(kind)
        , m_bar(bar)
    {
        setFixedSize(TitleBarMetrics::ButtonWidth, TitleBarMetrics::ButtonHeight);
        setFocusPolicy(Qt::NoFocus);
        setCursor(Qt::ArrowCursor);
        setStyleSheet(QStringLiteral("background: transparent; border: none;"));

        m_hoverAnim = new QVariantAnimation(this);
        m_hoverAnim->setDuration(kHoverAnimMs);
        m_hoverAnim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_hoverAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            m_hoverProgress = value.toReal();
            update();
        });
    }

protected:
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    void enterEvent(QEnterEvent *event) override
#else
    void enterEvent(QEvent *event) override
#endif
    {
        QAbstractButton::enterEvent(event);
        animateHover(1.0);
    }

    void leaveEvent(QEvent *event) override
    {
        QAbstractButton::leaveEvent(event);
        animateHover(0.0);
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        const qreal controlsOpacity = m_bar->controlsOpacity();
        const qreal hover = m_hoverProgress;

        // 悬停背景：略小于点击区域，仅内部圆角矩形
        if (hover > 0.0 && controlsOpacity > 0.0) {
            painter.setPen(Qt::NoPen);
            QColor bg = (m_kind == Close) ? QColor(0xE5, 0x43, 0x40)
                                          : QColor(255, 255, 255, 26);
            bg.setAlphaF(bg.alphaF() * hover * controlsOpacity);
            painter.setBrush(bg);
            painter.drawRoundedRect(QRectF(kHoverInsetX, kHoverInsetY,
                                           width() - 2 * kHoverInsetX,
                                           height() - 2 * kHoverInsetY),
                                    kButtonRadius, kButtonRadius);
        }

        // 图标：白色，默认 75% 透明度，悬停平滑升到 100%
        const qreal iconAlpha = controlsOpacity * (kIconOpacity + (1.0 - kIconOpacity) * hover);
        QColor iconColor(255, 255, 255);
        iconColor.setAlphaF(iconAlpha);
        QPen pen(iconColor, kPenWidth);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);

        drawIcon(painter);
    }

private:
    void animateHover(qreal target)
    {
        m_hoverAnim->stop();
        m_hoverAnim->setStartValue(m_hoverProgress);
        m_hoverAnim->setEndValue(target);
        m_hoverAnim->start();
    }

    void drawIcon(QPainter &painter)
    {
        const QPointF c(width() / 2.0, height() / 2.0);
        switch (m_kind) {
        case Close: {
            const qreal s = 5.0;
            painter.drawLine(c + QPointF(-s, -s), c + QPointF(s, s));
            painter.drawLine(c + QPointF(-s, s), c + QPointF(s, -s));
            break;
        }
        case Minimize: {
            const qreal s = 5.5;
            painter.drawLine(c + QPointF(-s, 0), c + QPointF(s, 0));
            break;
        }
        case Maximize: {
            const qreal s = 5.5;
            if (m_bar->maximizedState()) {
                // 还原：前面方框（左上，实心）+ 后面方框（右下，描边）
                const qreal off = 3.0;
                const qreal d = 2 * s - off;
                painter.drawRect(QRectF(c.x() - s + off, c.y() - s + off, d, d));
                painter.setBrush(painter.pen().color());
                painter.drawRect(QRectF(c.x() - s, c.y() - s, d, d));
                painter.setBrush(Qt::NoBrush);
            } else {
                painter.drawRect(QRectF(c.x() - s, c.y() - s, 2 * s, 2 * s));
            }
            break;
        }
        case FullScreen: {
            const qreal half = 6.0;
            const qreal arm  = 4.0;
            if (m_bar->fullScreenState()) {
                // 退出全屏：四角内收
                painter.drawLine(c + QPointF(-half + arm, -half), c + QPointF(-half + arm, -half + arm));
                painter.drawLine(c + QPointF(-half, -half + arm), c + QPointF(-half + arm, -half + arm));
                painter.drawLine(c + QPointF(half - arm, -half), c + QPointF(half - arm, -half + arm));
                painter.drawLine(c + QPointF(half - arm, -half + arm), c + QPointF(half, -half + arm));
                painter.drawLine(c + QPointF(-half + arm, half - arm), c + QPointF(-half + arm, half));
                painter.drawLine(c + QPointF(-half, half - arm), c + QPointF(-half + arm, half - arm));
                painter.drawLine(c + QPointF(half - arm, half - arm), c + QPointF(half, half - arm));
                painter.drawLine(c + QPointF(half - arm, half - arm), c + QPointF(half - arm, half));
            } else {
                // 进入全屏：四角外扩
                painter.drawLine(c + QPointF(-half, -half + arm), c + QPointF(-half, -half));
                painter.drawLine(c + QPointF(-half, -half), c + QPointF(-half + arm, -half));
                painter.drawLine(c + QPointF(half - arm, -half), c + QPointF(half, -half));
                painter.drawLine(c + QPointF(half, -half), c + QPointF(half, -half + arm));
                painter.drawLine(c + QPointF(-half, half - arm), c + QPointF(-half, half));
                painter.drawLine(c + QPointF(-half, half), c + QPointF(-half + arm, half));
                painter.drawLine(c + QPointF(half - arm, half), c + QPointF(half, half));
                painter.drawLine(c + QPointF(half, half), c + QPointF(half, half - arm));
            }
            break;
        }
        }
    }

    Kind m_kind;
    TitleBarWidget *m_bar;
    QVariantAnimation *m_hoverAnim = nullptr;
    qreal m_hoverProgress = 0.0;
};

} // namespace

TitleBarWidget::TitleBarWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("TitleBarWidget"));
    setAttribute(Qt::WA_NoSystemBackground);
    // 隐藏态对鼠标透明，触发区域继续由主窗口接管
    setMouseTransparent(true);
    installEventFilter(this);
    setupButtons();
    setupAnimations();
}

void TitleBarWidget::setupButtons()
{
    m_controlsContainer = new QWidget(this);
    m_controlsContainer->setAttribute(Qt::WA_NoSystemBackground);
    m_controlsContainer->setStyleSheet(QStringLiteral("background: transparent;"));

    const int bw = TitleBarMetrics::ButtonWidth;
    const int bh = TitleBarMetrics::ButtonHeight;

    // 从左到右依次为：进入全屏、最小化、最大化、关闭（即从右到左：关闭、最大化、最小化、进入全屏）
    auto *fullScreen = new WindowControlButton(WindowControlButton::FullScreen, m_controlsContainer, this);
    auto *minimize   = new WindowControlButton(WindowControlButton::Minimize,   m_controlsContainer, this);
    auto *maximize   = new WindowControlButton(WindowControlButton::Maximize,   m_controlsContainer, this);
    auto *close      = new WindowControlButton(WindowControlButton::Close,      m_controlsContainer, this);

    fullScreen->setGeometry(0,      0, bw, bh);
    minimize->setGeometry(bw,      0, bw, bh);
    maximize->setGeometry(2 * bw,  0, bw, bh);
    close->setGeometry(3 * bw,     0, bw, bh);

    // 按钮上的鼠标移动用于保持显示；点击交由按钮自身处理，不拦截
    fullScreen->installEventFilter(this);
    minimize->installEventFilter(this);
    maximize->installEventFilter(this);
    close->installEventFilter(this);

    // 保存需要随窗口状态切换图标的按钮
    m_fullScreenButton = fullScreen;
    m_maximizeButton = maximize;

    // 按钮点击 → 顶部栏信号（槽函数在主窗口实现）
    connect(fullScreen, &QAbstractButton::clicked, this, &TitleBarWidget::fullScreenRequested);
    connect(minimize,   &QAbstractButton::clicked, this, &TitleBarWidget::minimizeRequested);
    connect(maximize,   &QAbstractButton::clicked, this, &TitleBarWidget::maximizeRequested);
    connect(close,      &QAbstractButton::clicked, this, &TitleBarWidget::closeRequested);

    m_controlsContainer->setFixedSize(4 * bw, bh);
}

void TitleBarWidget::setupAnimations()
{
    // 背景透明度独立动画
    m_backdropAnim = new QVariantAnimation(this);
    m_backdropAnim->setDuration(kBackdropAnimMs);
    m_backdropAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_backdropAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        m_backdropOpacity = value.toReal();
        update();
    });

    // 按钮组：透明度 + 3~4px 垂直位移，统一驱动
    m_controlsAnim = new QVariantAnimation(this);
    m_controlsAnim->setDuration(kControlsAnimMs);
    m_controlsAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_controlsAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        m_controlsOpacity = value.toReal();
        if (m_controlsContainer) {
            const int y = qRound(-kButtonDrop * (1.0 - m_controlsOpacity));
            m_controlsContainer->move(m_controlsContainer->x(), y);
            m_controlsContainer->update();
        }
    });
    connect(m_controlsAnim, &QVariantAnimation::finished, this, [this]() {
        if (!m_revealed && m_controlsOpacity <= 0.0) {
            // 完全隐藏后整条对鼠标透明，避免遮挡主界面顶部交互
            setMouseTransparent(true);
        }
    });
}

void TitleBarWidget::setBackdropSource(const QPixmap &scaled, const QSize &contentSize)
{
    m_scaledBackdrop = scaled;
    m_contentSize = contentSize;
    refreshBackdrop();
}

void TitleBarWidget::syncGeometry(const QSize &contentSize)
{
    m_contentSize = contentSize;
    setGeometry(0, 0, contentSize.width(), TitleBarMetrics::BarHeight);

    if (m_controlsContainer) {
        const int w = 4 * TitleBarMetrics::ButtonWidth;
        const int x = contentSize.width() - w - TitleBarMetrics::RightMargin;
        const int y = qRound(-kButtonDrop * (1.0 - m_controlsOpacity));
        m_controlsContainer->move(x, y);
    }
    refreshBackdrop();
}

void TitleBarWidget::refreshBackdrop()
{
    if (m_scaledBackdrop.isNull() || m_contentSize.isEmpty()) {
        m_backdrop = QPixmap();
        update();
        return;
    }

    // 输入就是 PosterWallPage 顶部区域的实时抓图，不再从静态 background.png
    // 推算裁剪偏移。抓图可能带设备像素比，转成普通图像后统一按逻辑尺寸绘制。
    QImage strip = m_scaledBackdrop.toImage().convertToFormat(QImage::Format_ARGB32);
    m_backdrop = QPixmap::fromImage(boxBlur(strip, kBlurRadius));
    m_backdrop.setDevicePixelRatio(1.0);
    update();
}

void TitleBarWidget::setFullScreen(bool on)
{
    if (m_fullScreen == on) {
        return;
    }
    m_fullScreen = on;
    if (m_fullScreenButton) {
        m_fullScreenButton->update();
    }
}

void TitleBarWidget::setMaximized(bool on)
{
    if (m_maximized == on) {
        return;
    }
    m_maximized = on;
    if (m_maximizeButton) {
        m_maximizeButton->update();
    }
}

void TitleBarWidget::reveal()
{
    // 50ms 轮询会持续调用这里；已处于显示状态时绝不能重启动画，
    // 否则透明度和位移会一直被压在起始进度附近。
    if (m_revealed) {
        setMouseTransparent(false);
        return;
    }

    m_revealed = true;
    setMouseTransparent(false);

    if (!isVisible()) {
        show();
    }
    raise();

    // 从当前进度继续，中途反向也平滑
    m_backdropAnim->stop();
    m_backdropAnim->setStartValue(m_backdropOpacity);
    m_backdropAnim->setEndValue(1.0);
    m_backdropAnim->start();

    m_controlsAnim->stop();
    m_controlsAnim->setStartValue(m_controlsOpacity);
    m_controlsAnim->setEndValue(1.0);
    m_controlsAnim->start();
}

void TitleBarWidget::conceal()
{
    if (!m_revealed) {
        return;
    }
    m_revealed = false;

    m_backdropAnim->stop();
    m_backdropAnim->setStartValue(m_backdropOpacity);
    m_backdropAnim->setEndValue(0.0);
    m_backdropAnim->start();

    m_controlsAnim->stop();
    m_controlsAnim->setStartValue(m_controlsOpacity);
    m_controlsAnim->setEndValue(0.0);
    m_controlsAnim->start();
}

void TitleBarWidget::setMouseTransparent(bool transparent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents, transparent);
}

void TitleBarWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.setOpacity(m_backdropOpacity);

    // 顶部两角圆角，与主界面保持一致（底部直角，融入主界面）
    const qreal r = kCornerRadius;
    QPainterPath path;
    path.moveTo(0, height());
    path.lineTo(0, r);
    path.arcTo(QRectF(0, 0, 2 * r, 2 * r), 180, -90);
    path.lineTo(width() - r, 0);
    path.arcTo(QRectF(width() - 2 * r, 0, 2 * r, 2 * r), 90, -90);
    path.lineTo(width(), height());
    path.closeSubpath();
    painter.setClipPath(path);

    // 实时背景模糊：采样并模糊后的海报墙顶部条带。
    // 以 kGlassLayerOpacity 绘制，让底层清晰内容透出一部分，玻璃感更通透。
    if (!m_backdrop.isNull()) {
        painter.setOpacity(m_backdropOpacity * kGlassLayerOpacity);
        painter.drawPixmap(rect(), m_backdrop, m_backdrop.rect());
        painter.setOpacity(m_backdropOpacity);
    }
    // 极轻中性色调层：仅保证白色控件最低可读性，不再压暗背景。
    painter.fillRect(rect(), QColor(12, 13, 16, kGlassTintAlpha));
    painter.setClipping(false);

    // 极细底部分隔线增强层次（同步减淡）
    painter.setPen(QPen(QColor(255, 255, 255, 12), 1));
    painter.drawLine(QPointF(0, height() - 0.5), QPointF(width(), height() - 0.5));
}

bool TitleBarWidget::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == this) {
        // 顶部栏背景区域：拖动窗口 + 上报鼠标位置
        switch (event->type()) {
        case QEvent::MouseButtonPress: {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            if (mouseEvent->button() == Qt::LeftButton) {
                emit dragRequested(mouseEvent->globalPosition().toPoint(), true);
                return true;
            }
            break;
        }
        case QEvent::MouseMove: {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            const QPoint globalPos = mouseEvent->globalPosition().toPoint();
            if (mouseEvent->buttons() & Qt::LeftButton) {
                emit dragRequested(globalPos, false);
            } else {
                emit pointerMoved(globalPos);
            }
            return true;
        }
        case QEvent::Enter:
        case QEvent::Leave:
            emit pointerMoved(QCursor::pos());
            break;
        default:
            break;
        }
    } else {
        // 按钮 / 按钮容器：鼠标移动用于保持显示，点击不拦截
        if (event->type() == QEvent::MouseMove) {
            emit pointerMoved(static_cast<QMouseEvent *>(event)->globalPosition().toPoint());
        }
    }
    return QWidget::eventFilter(watched, event);
}
