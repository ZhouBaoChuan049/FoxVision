#include "LoginOverlay.h"

#include "LoginCodePage.h"
#include "LoginPasswordPage.h"
#include "LoginWidgets.h"
#include "ui/Theme.h"

#include <QAbstractButton>
#include <QEnterEvent>
#include <QFontMetrics>
#include <QImage>
#include <QPen>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QPropertyAnimation>
#include <QStackedWidget>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <QHBoxLayout>

namespace {

// 登录面板与遮罩的视觉常量
constexpr int kPanelMarginX   = 42;   // 表单列左右留白（只管表单，不约束关闭按钮）
constexpr int kPanelTopInset  = 16;
constexpr int kCloseButtonSize = 24;

// ★ 关闭按钮位置参数：到面板上边界 / 右边界的距离。
//   规格为 34 物理像素；目标桌面为 200% DPI 缩放，
//   Qt 逻辑像素 = 物理像素 / 2，故取 17 逻辑像素。
constexpr int kCloseInsetPhysicalPx = 34;
constexpr int kCloseInsetLogical    = kCloseInsetPhysicalPx / 2;  // 17

// 顶部占位高度：与旧的「关闭按钮行 + 20px 间距」等高，保证表单纵向起点不变。
constexpr int kFormTopSpace = kCloseButtonSize + 20;
constexpr int kBlurRadius     = 16;   // 左侧毛玻璃模糊半径
constexpr int kScrimAlpha     = 96;   // 暗色遮罩上限：压暗但不吞掉模糊内容
constexpr int kOpenPanelMs    = 380;  // 覆盖层入场（impeccable: 300~500ms）
constexpr int kClosePanelMs   = 260;  // 退场快于入场
constexpr int kOpenScrimMs    = 280;
constexpr int kCloseScrimMs   = 220;

const QColor kPanelColor (0x23, 0x21, 0x24);
const QColor kScrimColor (0x0B, 0x0A, 0x0E);
const QColor kSepLine    (0x52, 0x4F, 0x56);
const QColor kTextMuted  (0x8E, 0x8A, 0x93);

const QString kPasswordIcon = QStringLiteral(":/image/Register/password.png");

// 分离式 box blur：滑动窗口 O(w*h)，与顶部栏毛玻璃同一算法。
// 登录打开时只算一次，不在动画帧里重采样，避免卡顿。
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

    for (int y = 0; y < h; ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(src.constScanLine(y));
        QRgb *out = reinterpret_cast<QRgb *>(tmp.scanLine(y));
        qint64 a = 0, r = 0, g = 0, b = 0;
        for (int k = -radius; k <= radius; ++k)
            addPixel(a, r, g, b, row[qBound(0, k, w - 1)]);
        for (int x = 0; x < w; ++x) {
            out[x] = qRgba(int(r / divisor), int(g / divisor),
                           int(b / divisor), int(a / divisor));
            const QRgb remove = row[qBound(0, x - radius, w - 1)];
            const QRgb append = row[qBound(0, x + radius + 1, w - 1)];
            a += qAlpha(append) - qAlpha(remove);
            r += qRed(append) - qRed(remove);
            g += qGreen(append) - qGreen(remove);
            b += qBlue(append) - qBlue(remove);
        }
    }

    for (int x = 0; x < w; ++x) {
        qint64 a = 0, r = 0, g = 0, b = 0;
        for (int k = -radius; k <= radius; ++k) {
            const QRgb *row = reinterpret_cast<const QRgb *>(
                tmp.constScanLine(qBound(0, k, h - 1)));
            addPixel(a, r, g, b, row[x]);
        }
        for (int y = 0; y < h; ++y) {
            QRgb *out = reinterpret_cast<QRgb *>(src.scanLine(y));
            out[x] = qRgba(int(r / divisor), int(g / divisor),
                           int(b / divisor), int(a / divisor));
            const QRgb *removeRow = reinterpret_cast<const QRgb *>(
                tmp.constScanLine(qBound(0, y - radius, h - 1)));
            const QRgb *appendRow = reinterpret_cast<const QRgb *>(
                tmp.constScanLine(qBound(0, y + radius + 1, h - 1)));
            a += qAlpha(appendRow[x]) - qAlpha(removeRow[x]);
            r += qRed(appendRow[x]) - qRed(removeRow[x]);
            g += qGreen(appendRow[x]) - qGreen(removeRow[x]);
            b += qBlue(appendRow[x]) - qBlue(removeRow[x]);
        }
    }
    return src;
}

// 右侧深色面板：纯色 + 左边缘一条发丝分隔线，不做无意义渐变。
class LoginPanel : public QWidget
{
public:
    explicit LoginPanel(QWidget *parent) : QWidget(parent) {}

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), kPanelColor);
        p.setPen(QPen(QColor(0, 0, 0, 110), 1.0));
        p.drawLine(0, 0, 0, height());
    }
};

// 右上角关闭按钮：四条斜向圆头短线段 + 中心一个点（参考图标注的收拢式图样），
// 不是简单的 X；hover 出现淡色圆角方底。
class LoginCloseButton : public QAbstractButton
{
public:
    explicit LoginCloseButton(QWidget *parent)
        : QAbstractButton(parent)
    {
        setFixedSize(kCloseButtonSize, kCloseButtonSize);
        setFocusPolicy(Qt::TabFocus);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover, true);
        setToolTip(QStringLiteral("关闭"));
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        if (m_hovered || isDown()) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 255, 255, isDown() ? 34 : 20));
            p.drawRoundedRect(r.adjusted(1, 1, -1, -1), 5, 5);
        }

        const QPointF c = r.center();
        const QColor ink(0xE6, 0xE4, 0xE9, m_hovered ? 245 : 205);
        // 四条短线段：沿四角对角线朝中心，内端留空给中心点，外端不触边。
        constexpr qreal kInner  = 3.6;   // 线段内端距中心
        constexpr qreal kOuter  = 8.4;   // 线段外端距中心
        constexpr qreal kDiag   = 0.70710678; // 1/sqrt(2)，对角线单位向量分量
        p.setPen(QPen(ink, 2.2, Qt::SolidLine, Qt::RoundCap));
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sy = -1; sy <= 1; sy += 2) {
                const QPointF dir(sx * kDiag, sy * kDiag);
                p.drawLine(c + dir * kInner, c + dir * kOuter);
            }
        }
        // 中心一个点
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawEllipse(c, 1.35, 1.35);

        if (hasFocus()) {
            p.setPen(QPen(QColor(0xA9, 0x9B, 0xC9, 180), 1.3));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(r, 6, 6);
        }
    }
    void enterEvent(QEnterEvent *e) override { m_hovered = true; update(); QAbstractButton::enterEvent(e); }
    void leaveEvent(QEvent *e) override { m_hovered = false; update(); QAbstractButton::leaveEvent(e); }

private:
    bool m_hovered = false;
};

// 「其他登录方式」分隔：左右各一条细线，中间小字。
class LoginSeparator : public QWidget
{
public:
    explicit LoginSeparator(QWidget *parent) : QWidget(parent) { setFixedHeight(20); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setFont(wall::ThemeManager::uiFont(10));
        const int textW = QFontMetrics(p.font()).horizontalAdvance(
            QStringLiteral("其他登录方式")) + 16;
        const int lineW = qMax(0, (width() - textW) / 2);
        const qreal y = height() / 2.0;
        p.setPen(QPen(kSepLine, 1.0));
        p.drawLine(QPointF(0, y), QPointF(lineW - 8, y));
        p.drawLine(QPointF(width() - lineW + 8, y), QPointF(width(), y));
        p.setPen(kTextMuted);
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("其他登录方式"));
    }
};

} // namespace

LoginOverlay::LoginOverlay(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("LoginOverlay"));
    setAttribute(Qt::WA_TranslucentBackground, false);
    setFocusPolicy(Qt::StrongFocus);
    hide();
    buildUi();
}

void LoginOverlay::buildUi()
{
    m_panel = new LoginPanel(this);

    auto *root = new QVBoxLayout(m_panel);
    root->setContentsMargins(kPanelMarginX, kPanelTopInset, kPanelMarginX, 24);
    root->setSpacing(0);

    // 关闭按钮不进入表单列布局（它不受 kPanelMarginX 约束），
    // 而是在面板上按 34 物理像素的边距绝对定位到真正的右上角。
    // 这里保留等高占位，保证表单纵向起点与之前一致。
    root->addSpacing(kFormTopSpace);
    m_closeButton = new LoginCloseButton(m_panel);
    m_closeButton->show();   // 不受布局管理的子控件需显式可见
    m_closeButton->raise();

    m_stack = new QStackedWidget(m_panel);
    m_codePage = new LoginCodePage(m_stack);
    m_passwordPage = new LoginPasswordPage(m_stack);
    m_stack->addWidget(m_codePage);
    m_stack->addWidget(m_passwordPage);
    root->addWidget(m_stack, 1);

    // 底部：其他登录方式 + 密码登录图标入口（Tooltip）
    root->addSpacing(8);
    root->addWidget(new LoginSeparator(m_panel));
    root->addSpacing(16);

    m_altButton = new LoginIconButton(kPasswordIcon, m_panel);
    root->addWidget(m_altButton, 0, Qt::AlignHCenter);

    connect(m_closeButton, &QAbstractButton::clicked, this, &LoginOverlay::closePanel);
    connect(m_altButton, &QAbstractButton::clicked, this, [this]() {
        if (m_altIsBack)
            showCodeMode();
        else
            showPasswordMode();
    });
    connect(m_passwordPage, &LoginPasswordPage::backRequested,
            this, &LoginOverlay::showCodeMode);

    // 后端接口预留：信号对信号转发，主窗口可按需连接真实实现
    connect(m_codePage, &LoginCodePage::codeRequested,
            this, &LoginOverlay::emailCodeRequested);
    connect(m_codePage, &LoginCodePage::codeSubmitted,
            this, &LoginOverlay::emailCodeSubmitted);
    connect(m_passwordPage, &LoginPasswordPage::passwordSubmitted,
            this, &LoginOverlay::passwordSubmitted);

    m_scrimAnim = new QVariantAnimation(this);
    m_scrimAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_scrimAnim, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &v) { m_scrimOpacity = v.toReal(); update(); });

    m_panelAnim = new QPropertyAnimation(m_panel, "pos", this);
    m_panelAnim->setEasingCurve(QEasingCurve::OutCubic);
    // 关闭动画真正结束后才隐藏覆盖层并恢复主界面；中途反向打开（stop）不会触发 finished。
    connect(m_panelAnim, &QPropertyAnimation::finished, this, [this]() {
        if (m_open || m_panel->x() < width() - 2)
            return;
        hide();
        m_blurred = QPixmap();
        m_capturedFor = QSize();
        emit closed();
    });

    updateAltEntry();
}

int LoginOverlay::panelWidth() const
{
    // 参考图右侧面板约占窗口 36%，并给出上下限保证窄窗/宽窗下都可读。
    return qBound(360, qRound(width() * 0.36), 480);
}

void LoginOverlay::syncGeometry(const QSize &contentSize)
{
    setGeometry(0, 0, contentSize.width(), contentSize.height());
    const int pw = panelWidth();
    const bool animating = m_panelAnim && m_panelAnim->state() == QAbstractAnimation::Running;
    if (animating) {
        // 动画进行中只改面板高度并修正动画终点，不覆盖正在过渡的横坐标；
        // 这样窗口在滑动期间缩放，动画结束后面板仍精确贴右。
        m_panel->resize(pw, height());
        const QPoint target(m_open ? width() - pw : width(), 0);
        if (m_panelAnim->endValue().toPoint() != target)
            m_panelAnim->setEndValue(target);
        layoutCloseButton();
        return;
    }
    m_panel->setGeometry(m_open ? width() - pw : width(), 0, pw, height());
    layoutCloseButton();
}

// ★ 关闭按钮位置计算：距面板上边界、右边界均为 kCloseInsetLogical（= 34 物理像素）。
void LoginOverlay::layoutCloseButton()
{
    if (!m_closeButton || !m_panel)
        return;
    m_closeButton->move(m_panel->width() - kCloseInsetLogical - kCloseButtonSize,
                        kCloseInsetLogical);
    m_closeButton->raise();
}

void LoginOverlay::captureBackdrop()
{
    QWidget *host = parentWidget();
    if (!host)
        return;

    // grab() 会同步触发 Resize / LayoutRequest；主窗口事件过滤会检查 isCapturing()
    // 并跳过顶部栏毛玻璃采样，避免重入递归。
    m_capturing = true;
    const QPixmap snapshot = host->grab();
    m_capturing = false;

    if (snapshot.isNull())
        return;
    m_blurred = QPixmap::fromImage(
        boxBlur(snapshot.toImage().convertToFormat(QImage::Format_ARGB32), kBlurRadius));
    m_capturedFor = size();
}

void LoginOverlay::animateScrim(qreal target, int durationMs)
{
    m_scrimAnim->stop();
    m_scrimAnim->setDuration(durationMs);
    m_scrimAnim->setStartValue(m_scrimOpacity);
    m_scrimAnim->setEndValue(target);
    m_scrimAnim->start();
    if (qFuzzyCompare(m_scrimOpacity, target))
        update();
}

void LoginOverlay::animatePanel(int targetX, int durationMs, bool hideOnFinish)
{
    m_panelAnim->stop();
    m_panelAnim->setDuration(durationMs);
    m_panelAnim->setEasingCurve(hideOnFinish ? QEasingCurve::InCubic : QEasingCurve::OutCubic);
    m_panelAnim->setStartValue(m_panel->pos());
    m_panelAnim->setEndValue(QPoint(targetX, 0));
    m_panelAnim->start();
}

void LoginOverlay::open()
{
    if (m_open)      // 已打开：忽略重复触发
        return;
    m_open = true;

    showCodeMode();               // 每次打开回到默认邮箱验证码登录
    captureBackdrop();            // 必须在 show() 之前抓，否则会把覆盖层自身抓进快照
    show();
    raise();
    m_codePage->resetState();     // 显示后再聚焦邮箱输入框，便于直接输入

    animateScrim(1.0, kOpenScrimMs);
    animatePanel(width() - panelWidth(), kOpenPanelMs, false);
    emit opened();
}

void LoginOverlay::closePanel()
{
    if (!m_open)      // 已关闭：忽略重复触发
        return;
    m_open = false;

    animateScrim(0.0, kCloseScrimMs);
    animatePanel(width(), kClosePanelMs, true);
}

void LoginOverlay::showCodeMode()
{
    m_stack->setCurrentWidget(m_codePage);
    m_codePage->resetState();
    m_altIsBack = false;
    updateAltEntry();
}

void LoginOverlay::showPasswordMode()
{
    m_stack->setCurrentWidget(m_passwordPage);
    m_passwordPage->resetState();
    m_altIsBack = true;
    updateAltEntry();
}

void LoginOverlay::updateAltEntry()
{
    if (!m_altButton)
        return;
    // 图标复用 QRC 中的密码登录资源；在密码页它承担「返回邮箱验证码登录」入口。
    m_altButton->setIconPath(kPasswordIcon);
    m_altButton->setToolTip(m_altIsBack ? QStringLiteral("返回邮箱验证码登录")
                                        : QStringLiteral("密码登录"));
}

void LoginOverlay::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    if (m_scrimOpacity <= 0.001)
        return;

    p.setOpacity(m_scrimOpacity);
    if (!m_blurred.isNull()) {
        // 快照与当前尺寸不一致（窗口缩放）时等比铺满并居中裁剪，不拉伸变形。
        const QPixmap scaled = m_blurred.scaled(size(), Qt::KeepAspectRatioByExpanding,
                                                Qt::SmoothTransformation);
        QRectF src(QPointF(0, 0), scaled.size());
        const qreal sourceAspect = qreal(scaled.width()) / qreal(scaled.height());
        const qreal targetAspect = qreal(width()) / qreal(height());
        if (sourceAspect > targetAspect) {
            const qreal w = scaled.height() * targetAspect;
            src.moveLeft((scaled.width() - w) / 2.0);
            src.setWidth(w);
        } else {
            const qreal h = scaled.width() / targetAspect;
            src.moveTop((scaled.height() - h) / 2.0);
            src.setHeight(h);
        }
        p.drawPixmap(rect(), scaled, src);
    }
    QColor scrim = kScrimColor;
    scrim.setAlpha(kScrimAlpha);
    p.fillRect(rect(), scrim);
    p.setOpacity(1.0);
}

void LoginOverlay::mousePressEvent(QMouseEvent *event)
{
    // 点击左侧毛玻璃区域（面板之外）等同于关闭，符合覆盖层交互惯例。
    if (m_open && !m_panel->geometry().contains(event->position().toPoint()))
        closePanel();
    QWidget::mousePressEvent(event);
}

void LoginOverlay::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        closePanel();
        return;
    }
    QWidget::keyPressEvent(event);
}
