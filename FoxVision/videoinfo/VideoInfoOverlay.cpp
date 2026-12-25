#include "videoinfo/VideoInfoOverlay.h"

#include "videoinfo/VideoInfoWidgets.h"
#include "media/WallCoverLibrary.h"

#include <QEnterEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPropertyAnimation>
#include <QResizeEvent>
#include <QTimer>
#include <QVariantAnimation>
#include <QtMath>

namespace wall {
namespace {

constexpr int   kBlurRadius      = 20;   // 背景毛玻璃半径，比登录遮罩更柔
constexpr int   kScrimAlpha      = 156;  // 暗色遮罩：参考图背景压得很暗，文字才有对比度
constexpr int   kOpenBackdropMs  = 340;
constexpr int   kCloseBackdropMs = 240;
constexpr int   kOpenCardMs      = 520;  // 卡片脱离：稍长，让放大看得清
constexpr int   kCloseCardMs     = 300;
constexpr int   kOpenRevealMs    = 380;
constexpr int   kCloseRevealMs   = 200;
constexpr int   kRevealDelayMs   = 110;  // 信息区略晚于卡片，形成一次 authored moment
constexpr int   kBackFadeMs      = 170;
constexpr int   kHoverZone       = 170;  // 左上角触发区（逻辑像素）
constexpr int   kBackInset       = 34;   // 返回按钮距上/左边界

const QColor kScrim(0x09, 0x0A, 0x0D);

// 分离式 box blur：与顶部栏/登录遮罩同一策略的水平+垂直滑动窗口，
// 独立实现以便详情界面单独调节半径与合成顺序。
QImage boxBlur(const QImage &input, int radius)
{
    if (input.isNull() || radius <= 0)
        return input;
    QImage src = input.convertToFormat(QImage::Format_ARGB32);
    const int w = src.width();
    const int h = src.height();
    const int n = radius * 2 + 1;
    QImage tmp(w, h, src.format());

    auto accumulate = [](qint64 &a, qint64 &r, qint64 &g, qint64 &b, QRgb p) {
        a += qAlpha(p); r += qRed(p); g += qGreen(p); b += qBlue(p);
    };

    for (int y = 0; y < h; ++y) {
        const QRgb *in = reinterpret_cast<const QRgb *>(src.constScanLine(y));
        QRgb *out = reinterpret_cast<QRgb *>(tmp.scanLine(y));
        qint64 a = 0, r = 0, g = 0, b = 0;
        for (int k = -radius; k <= radius; ++k)
            accumulate(a, r, g, b, in[qBound(0, k, w - 1)]);
        for (int x = 0; x < w; ++x) {
            out[x] = qRgba(int(r / n), int(g / n), int(b / n), int(a / n));
            accumulate(a, r, g, b, in[qBound(0, x + radius + 1, w - 1)]);
            const QRgb gone = in[qBound(0, x - radius, w - 1)];
            a -= qAlpha(gone); r -= qRed(gone); g -= qGreen(gone); b -= qBlue(gone);
        }
    }
    for (int x = 0; x < w; ++x) {
        qint64 a = 0, r = 0, g = 0, b = 0;
        for (int k = -radius; k <= radius; ++k)
            accumulate(a, r, g, b,
                       reinterpret_cast<const QRgb *>(
                           tmp.constScanLine(qBound(0, k, h - 1)))[x]);
        for (int y = 0; y < h; ++y) {
            QRgb *out = reinterpret_cast<QRgb *>(src.scanLine(y));
            out[x] = qRgba(int(r / n), int(g / n), int(b / n), int(a / n));
            const QRgb add = reinterpret_cast<const QRgb *>(
                tmp.constScanLine(qBound(0, y + radius + 1, h - 1)))[x];
            const QRgb gone = reinterpret_cast<const QRgb *>(
                tmp.constScanLine(qBound(0, y - radius, h - 1)))[x];
            accumulate(a, r, g, b, add);
            a -= qAlpha(gone); r -= qRed(gone); g -= qGreen(gone); b -= qBlue(gone);
        }
    }
    return src;
}

QRectF centeredSource(const QSizeF &source, const QSizeF &target)
{
    QRectF src(QPointF(0, 0), source);
    if (source.isEmpty() || target.isEmpty())
        return src;
    const qreal sa = source.width() / source.height();
    const qreal ta = target.width() / target.height();
    if (sa > ta) {
        const qreal w = source.height() * ta;
        src.moveLeft((source.width() - w) / 2.0);
        src.setWidth(w);
    } else {
        const qreal h = source.width() / ta;
        src.moveTop((source.height() - h) / 2.0);
        src.setHeight(h);
    }
    return src;
}

} // namespace

VideoInfoOverlay::VideoInfoOverlay(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("VideoInfoOverlay"));
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    hide();
    buildUi();
}

void VideoInfoOverlay::buildUi()
{
    m_coverCard = new VideoCoverCard(this);
    m_panel = new VideoInfoPanel(this);
    m_backButton = new VideoBackButton(this);

    m_backdropAnim = new QVariantAnimation(this);
    m_backdropAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_backdropAnim, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &v) { m_backdropOpacity = v.toReal(); update(); });

    m_revealAnim = new QVariantAnimation(this);
    m_revealAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_revealAnim, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &v) { m_panel->setReveal(v.toReal()); });

    m_tiltAnim = new QVariantAnimation(this);
    m_tiltAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_tiltAnim, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &v) { m_coverCard->setTilt(v.toReal()); });

    m_backFadeAnim = new QVariantAnimation(this);
    m_backFadeAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_backFadeAnim, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &v) {
                m_backFade = v.toReal();
                m_backButton->setFade(m_backFade);
            });

    m_cardAnim = new QPropertyAnimation(m_coverCard, "geometry", this);
    m_cardAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_cardAnim, &QPropertyAnimation::finished, this, [this]() {
        // 只有完整退场动画结束才真正隐藏；中途反向打开（stop）不发 finished。
        if (m_open || !isVisible())
            return;
        hide();
        m_backdrop = QPixmap();
        m_backdropFor = QSize();
        emit closed();
    });

    connect(m_backButton, &QAbstractButton::clicked, this, &VideoInfoOverlay::closePanel);
    connect(m_coverCard, &VideoCoverCard::playRequested, this, [this]() {
        emit playRequested(m_data.code);
    });
    connect(m_coverCard, &VideoCoverCard::queueRequested, this, [this]() {
        emit queueRequested(m_data.code);
    });
}

QRectF VideoInfoOverlay::coverCardRect() const
{
    if (!m_coverCard)
        return QRectF();
    // 卡片内部还有一圈留白给旋转与阴影，过场应从真正的视觉卡片外框起，
    // 而不是含留白的 widget 矩形，否则起点会偏大一圈。
    const QRectF box = m_coverCard->visualCardBox();
    return box.translated(m_coverCard->geometry().topLeft());
}

qreal VideoInfoOverlay::coverCardTilt() const
{
    return m_coverCard ? m_coverCard->tilt() : 0.0;
}

QPixmap VideoInfoOverlay::currentCover() const
{
    return m_coverCard ? m_coverCard->coverPixmap() : QPixmap();
}

QRectF VideoInfoOverlay::coverTargetRect() const
{
    const qreal W = width();
    const qreal H = height();
    // 用户标注：整个卡片区域应该是正方形。widget 本身取正方形，
    // 内部再留一圈 padding 给倾斜旋转与软阴影（VideoCoverCard::cardBox()）。
    const qreal side = qRound(qBound(320.0, qMin(W * 0.38, H * 0.72), 500.0));
    // 坐标取整，避免 toRect() 后宽高差 1 像素（正方形判定与旋转换算都依赖它）。
    return QRectF(qRound(W * 0.07), qRound((H - side) / 2.0), side, side);
}

QRectF VideoInfoOverlay::panelTargetRect() const
{
    const qreal W = width();
    const qreal H = height();
    const QRectF card = coverTargetRect();
    const qreal x = card.right() + W * 0.062;
    const qreal h = qBound(400.0, H * 0.80, 720.0);
    return QRectF(x, (H - h) / 2.0, W - x - W * 0.055, h);
}

void VideoInfoOverlay::syncGeometry(const QSize &contentSize)
{
    setGeometry(0, 0, contentSize.width(), contentSize.height());
    const bool animating = m_cardAnim && m_cardAnim->state() == QAbstractAnimation::Running;
    if (animating) {
        // 动画期间只修正终点，避免覆盖正在过渡的几何。
        const QRect target = coverTargetRect().toRect();
        if (m_cardAnim->endValue().toRect() != target)
            m_cardAnim->setEndValue(target);
        m_panel->setGeometry(panelTargetRect().toRect());
        m_backButton->move(kBackInset, kBackInset);
        return;
    }
    m_coverCard->setGeometry(coverTargetRect().toRect());
    m_panel->setGeometry(panelTargetRect().toRect());
    m_backButton->move(kBackInset, kBackInset);
    m_backButton->raise();
}

void VideoInfoOverlay::captureBackdrop()
{
    QWidget *host = parentWidget();
    if (!host)
        return;

    // grab() 会同步触发 Resize / LayoutRequest；主窗口事件过滤会读
    // isCapturing() 并跳过顶部栏毛玻璃采样，避免重入递归。
    m_capturing = true;
    const QPixmap snapshot = host->grab();
    m_capturing = false;
    if (snapshot.isNull())
        return;

    QImage image = boxBlur(snapshot.toImage().convertToFormat(QImage::Format_ARGB32),
                           kBlurRadius);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    // 参考图背景是一整面倾斜、失焦的卡片墙：在模糊快照上叠几张
    // 半透明倾斜封面，一次合成，动画帧里不再重绘。
    auto &lib = WallCoverLibrary::instance();
    const int count = lib.coverCount();
    const qreal W = image.width();
    const qreal H = image.height();
    const qreal tileW = qMax(120.0, W * 0.19);
    const qreal tileH = tileW * 1.18;
    const qreal angles[] = { -13.0, 9.0, -7.0, 14.0, -11.0, 6.0 };
    const QPointF anchors[] = {
        QPointF(-0.02, -0.10), QPointF(0.31, -0.16), QPointF(0.72, -0.08),
        QPointF(0.08, 0.58), QPointF(0.46, 0.72), QPointF(0.84, 0.62)
    };
    for (int i = 0; i < 6 && count > 0; ++i) {
        const int index = (m_data.coverIndex + i * 3 + 2) % count;
        QPixmap tile = lib.pickDisplay(index, qRound(tileH * 2.0));
        if (tile.isNull())
            continue;
        const QPointF c(anchors[i].x() * W, anchors[i].y() * H);
        p.save();
        p.setOpacity(0.075);
        p.translate(c);
        p.rotate(angles[i]);
        p.translate(-c);
        const QRectF box(c.x(), c.y(), tileW, tileH);
        p.drawPixmap(box, tile,
                     centeredSource(QSizeF(tile.size()), box.size()));
        p.setOpacity(1.0);
        p.setPen(QPen(QColor(255, 255, 255, 16), 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawRect(box.adjusted(0.5, 0.5, -0.5, -0.5));
        p.restore();
    }

    QColor scrim = kScrim;
    scrim.setAlpha(kScrimAlpha);
    p.fillRect(image.rect(), scrim);
    p.end();

    m_backdrop = QPixmap::fromImage(image);
    m_backdropFor = size();
}

void VideoInfoOverlay::layoutContent(bool animateOpen, const QRectF &originRect)
{
    const QRect cardTarget = coverTargetRect().toRect();
    const QRect panelTarget = panelTargetRect().toRect();
    m_panel->setGeometry(panelTarget);
    m_backButton->move(kBackInset, kBackInset);
    m_backButton->raise();

    m_cardAnim->stop();
    m_tiltAnim->stop();
    if (animateOpen) {
        const QRect start = originRect.isValid() && originRect.width() > 4
                          ? originRect.toRect() : QRect(cardTarget.center(), QSize(40, 40));
        m_coverCard->setGeometry(start);
        m_coverCard->setTilt(0.0);
        m_cardAnim->setDuration(kOpenCardMs);
        m_cardAnim->setEasingCurve(QEasingCurve::OutCubic);
        m_cardAnim->setStartValue(start);
        m_cardAnim->setEndValue(cardTarget);
        m_cardAnim->start();

        m_tiltAnim->setDuration(kOpenCardMs);
        m_tiltAnim->setEasingCurve(QEasingCurve::OutCubic);
        m_tiltAnim->setStartValue(0.0);
        m_tiltAnim->setEndValue(-6.0);
        m_tiltAnim->start();
    } else {
        m_coverCard->setGeometry(cardTarget);
        m_coverCard->setTilt(-6.0);
    }
}

void VideoInfoOverlay::openFor(const VideoInfoData &data, const QPixmap &cover,
                              const QRectF &originRect)
{
    if (m_open)
        return;
    m_open = true;
    m_data = data;

    m_coverCard->setContent(data, cover);
    m_panel->setContent(data);
    m_panel->setReveal(0.0);
    m_backButton->setFade(0.0);
    m_backFade = 0.0;
    m_backdropOpacity = 0.0;

    // 快照必须在 show() 之前抓，否则会把覆盖层自身拍进去。
    captureBackdrop();
    syncGeometry(parentWidget() ? parentWidget()->size() : size());
    show();
    raise();
    setFocus();

    m_backdropAnim->stop();
    m_backdropAnim->setDuration(kOpenBackdropMs);
    m_backdropAnim->setEasingCurve(QEasingCurve::OutCubic);
    m_backdropAnim->setStartValue(0.0);
    m_backdropAnim->setEndValue(1.0);
    m_backdropAnim->start();

    layoutContent(true, originRect);

    m_revealAnim->stop();
    m_revealAnim->setDuration(kOpenRevealMs);
    m_revealAnim->setEasingCurve(QEasingCurve::OutCubic);
    m_revealAnim->setStartValue(0.0);
    m_revealAnim->setEndValue(1.0);
    QTimer::singleShot(kRevealDelayMs, this, [this]() {
        if (m_open)
            m_revealAnim->start();
    });

    emit opened();
}

void VideoInfoOverlay::closePanel()
{
    if (!m_open)
        return;
    m_open = false;

    animateBackButton(0.0);
    m_revealAnim->stop();
    m_revealAnim->setDuration(kCloseRevealMs);
    m_revealAnim->setEasingCurve(QEasingCurve::InCubic);
    m_revealAnim->setStartValue(m_panel->reveal());
    m_revealAnim->setEndValue(0.0);
    m_revealAnim->start();

    m_backdropAnim->stop();
    m_backdropAnim->setDuration(kCloseBackdropMs);
    m_backdropAnim->setEasingCurve(QEasingCurve::InCubic);
    m_backdropAnim->setStartValue(m_backdropOpacity);
    m_backdropAnim->setEndValue(0.0);
    m_backdropAnim->start();

    // 卡片退回被点击时的位置附近：用当前几何反向缩到目标中心的缩小矩形。
    const QRect target = coverTargetRect().toRect();
    const QRect shrink(QPoint(target.center().x() - qRound(target.width() * 0.16),
                              target.center().y() - qRound(target.height() * 0.16)),
                       QSize(qRound(target.width() * 0.32),
                             qRound(target.height() * 0.32)));
    m_cardAnim->stop();
    m_cardAnim->setDuration(kCloseCardMs);
    m_cardAnim->setEasingCurve(QEasingCurve::InCubic);
    m_cardAnim->setStartValue(m_coverCard->geometry());
    m_cardAnim->setEndValue(shrink);
    m_cardAnim->start();

    m_tiltAnim->stop();
    m_tiltAnim->setDuration(kCloseCardMs);
    m_tiltAnim->setEasingCurve(QEasingCurve::InCubic);
    m_tiltAnim->setStartValue(m_coverCard->tilt());
    m_tiltAnim->setEndValue(0.0);
    m_tiltAnim->start();

    // 几何动画最长，finished 里统一 hide() + emit closed()（不另设定时器，
    // 避免重复发信号；stop() 不会触发 finished，反向打开不受影响）。
}

void VideoInfoOverlay::animateBackButton(qreal target)
{
    m_backFadeAnim->stop();
    m_backFadeAnim->setDuration(kBackFadeMs);
    m_backFadeAnim->setStartValue(m_backFade);
    m_backFadeAnim->setEndValue(target);
    m_backFadeAnim->start();
}

void VideoInfoOverlay::paintEvent(QPaintEvent *)
{
    if (m_backdropOpacity <= 0.001 || m_backdrop.isNull())
        return;
    QPainter p(this);
    p.setOpacity(m_backdropOpacity);
    const QPixmap scaled = m_backdrop.scaled(size(), Qt::KeepAspectRatioByExpanding,
                                            Qt::SmoothTransformation);
    p.drawPixmap(rect(), scaled,
                 centeredSource(QSizeF(scaled.size()), QSizeF(size())));
}

void VideoInfoOverlay::mouseMoveEvent(QMouseEvent *event)
{
    // 左上角触发区：鼠标靠近才浮现圆形退出按钮（参考图红圈标注）。
    const QPointF pos = event->position();
    const bool near = pos.x() <= kHoverZone && pos.y() <= kHoverZone;
    const qreal want = (m_open && near) ? 1.0 : 0.0;
    if (!qFuzzyCompare(m_backFade, want))
        animateBackButton(want);
    m_backButton->setHovered(near && m_backButton->geometry().contains(pos.toPoint()));
    // 必须显式 accept：QWidget::mouseMoveEvent 默认 ignore，事件会沿父链
    // 传播到 contentWidget / 主窗口，误触发主窗口拖拽导致整个窗口跳位。
    event->accept();
}

void VideoInfoOverlay::mousePressEvent(QMouseEvent *event)
{
    // 覆盖层是模态的：背景不响应点击，只有真实按钮与 Esc 能退出，
    // 避免误点模糊画布时意外关闭详情。同时 accept 阻断向父窗口传播。
    event->accept();
}

void VideoInfoOverlay::mouseReleaseEvent(QMouseEvent *event)
{
    // 同样阻断释放事件向父链传播，保证按下/移动/释放三者语义一致。
    event->accept();
}

void VideoInfoOverlay::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        closePanel();
        return;
    }
    QWidget::keyPressEvent(event);
}

void VideoInfoOverlay::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    syncGeometry(size());
}

} // namespace wall
