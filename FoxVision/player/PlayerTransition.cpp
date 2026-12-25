#include "player/PlayerTransition.h"

#include "ui/Theme.h"

#include <QEasingCurve>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPropertyAnimation>
#include <QResizeEvent>
#include <QtMath>

namespace {

// 单一 progress 时间线上的阶段边界（总和 <= 1）。
// 0→kBlackoutEnd：变黑（有过程，把下层界面压暗到全黑）；
// kBlackoutEnd→kBrightEnd：变亮，封面全屏居中淡入（不做卡片放大/倾角归零）；
// kBrightEnd→kDimEnd：有层次压暗到暗场 + Tips/Loading 淡入；
// kFadeOutStart→1：暗场画面整体渐隐到全黑，随后交给目标页面。
constexpr qreal kBlackoutEnd  = 0.17;
constexpr qreal kBrightEnd    = 0.48;
constexpr qreal kDimEnd       = 0.84;
constexpr qreal kFadeOutStart = 0.88;

// 原过场总时长 ≈ 1300 + 2×1100 + 420 = 3920ms，缩短到原来的 70% ≈ 2744ms。
constexpr int kTotalMs    = 2744;
constexpr int kSweepLoops = 2;     // Loading 白色扫光块转两下
constexpr int kTipsPx     = 16;    // 左下 Tips 字号

const QString kDefaultTips = QStringLiteral("Tip: 画面正在准备，请稍候");

inline qreal clamp01(qreal v) { return qBound(0.0, v, 1.0); }

// 把全局进度映射到 [a,b] 子区间，并套一条自然减速曲线（OutCubic）。
qreal segment(qreal p, qreal a, qreal b)
{
    if (b <= a || p <= a)
        return 0.0;
    if (p >= b)
        return 1.0;
    const qreal t = (p - a) / (b - a);
    return 1.0 - qPow(1.0 - t, 3.0);
}

} // namespace

// ===========================================================================
// PlayerTransition
// ===========================================================================

PlayerTransition::PlayerTransition(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("PlayerTransition"));
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAutoFillBackground(false);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    m_tips = defaultTipsText();
    hide();

    // 唯一驱动：Linear 让 progress 匀速推进，各段自然减速由 segment() 控制。
    m_progressAnim = new QPropertyAnimation(this, "progress", this);
    m_progressAnim->setEasingCurve(QEasingCurve::Linear);
    connect(m_progressAnim, &QPropertyAnimation::finished, this, [this]() {
        if (m_stage != Stage::Failed)
            finish();
    });
}

int PlayerTransition::totalDurationMs() const { return kTotalMs; }

QString PlayerTransition::defaultTipsText()
{
    return kDefaultTips;
}

void PlayerTransition::setTipsText(const QString &text)
{
    m_tips = text.isEmpty() ? defaultTipsText() : text;
    update();
}

void PlayerTransition::setStage(Stage stage)
{
    if (m_stage == stage)
        return;
    m_stage = stage;
}

void PlayerTransition::setProgress(qreal value)
{
    const qreal v = clamp01(value);
    if (qFuzzyCompare(m_progress, v))
        return;
    m_progress = v;
    if (m_stage == Stage::Blackout && v >= kBlackoutEnd - 0.0001)
        setStage(Stage::Brightening);
    if (v >= kBrightEnd - 0.0001 && m_stage != Stage::Failed)
        setStage(Stage::Darkening);
    update();
}

void PlayerTransition::finish()
{
    if (m_stage == Stage::Idle || m_stage == Stage::Finished)
        return;
    m_progressAnim->stop();
    setProgress(1.0);
    setStage(Stage::Finished);
    hide();
    if (m_mode == Mode::Enter)
        emit playbackReady();
    else
        emit returnRequested();
}

// ---------------------------------------------------------------------------
// 阶段诊断量：全部由 progress 推导，天然单调、不依赖额外动画，冒烟采样稳定。
// ---------------------------------------------------------------------------
qreal PlayerTransition::blackoutLevel() const
{
    return segment(m_progress, 0.0, kBlackoutEnd);
}

qreal PlayerTransition::brightness() const
{
    return segment(m_progress, kBlackoutEnd, kBrightEnd);
}

qreal PlayerTransition::dimLevel() const
{
    return segment(m_progress, kBrightEnd, kDimEnd);
}

qreal PlayerTransition::fadeOutLevel() const
{
    return segment(m_progress, kFadeOutStart, 1.0);
}

qreal PlayerTransition::tipsOpacity() const
{
    return segment(m_progress, kBrightEnd + 0.04, 0.62)
         * (1.0 - fadeOutLevel());
}

qreal PlayerTransition::loadingOpacity() const
{
    return segment(m_progress, kBrightEnd + 0.02, 0.60)
         * (1.0 - fadeOutLevel());
}

qreal PlayerTransition::sweepPhase() const
{
    // 在暗场段 [kBrightEnd,1] 内循环 kSweepLoops 次，转满两下正好到片尾。
    const qreal t = clamp01((m_progress - kBrightEnd) / (1.0 - kBrightEnd));
    const qreal raw = t * kSweepLoops;
    return raw - qFloor(raw);
}

QRectF PlayerTransition::coverRect() const
{
    return QRectF(0, 0, width(), height());
}

int PlayerTransition::sweepLoops() const { return kSweepLoops; }
int PlayerTransition::tipsPixelSize() const { return kTipsPx; }

void PlayerTransition::syncGeometry(const QSize &contentSize)
{
    setGeometry(0, 0, contentSize.width(), contentSize.height());
    if (m_dimmedFor != size() && !m_cover.isNull())
        buildDimmedCover();
}

void PlayerTransition::start(const QPixmap &cover, Mode mode)
{
    m_cover = cover;
    m_mode = mode;
    m_error.clear();
    m_progress = 0.0;

    m_progressAnim->stop();
    syncGeometry(parentWidget() ? parentWidget()->size() : size());
    buildDimmedCover();

    show();
    raise();
    setFocus();
    setStage(Stage::Blackout);

    m_progressAnim->setDuration(kTotalMs);
    m_progressAnim->setStartValue(0.0);
    m_progressAnim->setEndValue(1.0);
    m_progressAnim->start();
}

void PlayerTransition::cancel()
{
    if (m_stage == Stage::Idle || m_stage == Stage::Finished)
        return;
    m_progressAnim->stop();
    hide();
    setStage(Stage::Idle);
    // 不在这里 emit：主窗口的 Esc / 返回路径统一调 ClosePlayerPage()，
    // 避免 cancel() -> returnRequested() -> ClosePlayerPage() 的回路。
}

void PlayerTransition::notifyVideoReady()
{
    // 仅 Enter 方向可由外部首帧就绪提前结束；Exit 方向必须走完对称过场。
    if (m_mode != Mode::Enter || m_stage == Stage::Idle
        || m_stage == Stage::Finished || m_stage == Stage::Failed)
        return;
    finish();
}

void PlayerTransition::notifyVideoFailed(const QString &message)
{
    if (m_stage == Stage::Idle || m_stage == Stage::Finished)
        return;
    m_progressAnim->stop();
    m_error = message.isEmpty() ? QStringLiteral("视频加载失败，请稍后重试") : message;
    setStage(Stage::Failed);
    setProgress(1.0);
    update();
}

QRectF PlayerTransition::centeredSource(const QSizeF &source, const QSizeF &target) const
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

void PlayerTransition::buildDimmedCover()
{
    m_dimmed = QPixmap();
    m_dimmedFor = QSize();
    if (m_cover.isNull() || size().isEmpty())
        return;

    // 以内容区尺寸为目标，把封面按居中裁剪预合成一次。
    // 压暗不用「叠一层纯黑遮罩」：对每个像素做与亮度相关的非线性压缩，
    // 高光压得更多、暗部保留细节，同时轻微向蓝紫冷调偏移，保留构图与色彩关系。
    const QSize target = size();
    QImage image(target, QImage::Format_RGB32);
    const QImage src = m_cover.toImage().convertToFormat(QImage::Format_RGB32);
    const QRectF srcRect = centeredSource(QSizeF(src.size()), QSizeF(target));
    const QImage fitted = src.copy(srcRect.toRect()).scaled(
        target, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    const QImage base = fitted.copy(
        centeredSource(QSizeF(fitted.size()), QSizeF(target)).toRect());

    const qreal cx = target.width() / 2.0;
    const qreal cy = target.height() / 2.0;
    const qreal maxR = qSqrt(cx * cx + cy * cy);
    for (int y = 0; y < target.height(); ++y) {
        const QRgb *in = reinterpret_cast<const QRgb *>(base.constScanLine(y));
        QRgb *out = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < target.width(); ++x) {
            const QRgb p = in[x];
            qreal r = qRed(p), g = qGreen(p), b = qBlue(p);
            const qreal luma = (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255.0;
            const qreal curve = 0.34 + 0.30 * (1.0 - luma);
            const qreal dx = (x - cx) / maxR, dy = (y - cy) / maxR;
            const qreal vignette = 1.0 - 0.16 * (dx * dx + dy * dy);
            const qreal k = curve * vignette;
            r = r * k;
            g = g * k;
            b = qMin(255.0, b * k + 9.0 * (1.0 - luma));
            out[x] = qRgb(int(qBound(0.0, r, 255.0)),
                          int(qBound(0.0, g, 255.0)),
                          int(qBound(0.0, b, 255.0)));
        }
    }
    m_dimmed = QPixmap::fromImage(image);
    m_dimmedFor = target;
}

void PlayerTransition::paintCover(QPainter &p, qreal opacity)
{
    if (m_cover.isNull() || opacity <= 0.001)
        return;
    const QRectF full(0, 0, width(), height());
    const QRectF src = centeredSource(QSizeF(m_cover.size()), full.size());
    p.setOpacity(opacity);
    p.drawPixmap(full, m_cover, src);
    p.setOpacity(1.0);
}

void PlayerTransition::paintDarkField(QPainter &p, qreal dim)
{
    if (dim <= 0.001 || m_dimmed.isNull())
        return;
    // 用「有层次压暗后的封面」与亮封面交叉淡化，而不是叠纯黑遮罩。
    const QRectF full(0, 0, width(), height());
    p.setOpacity(dim);
    p.drawPixmap(full, m_dimmed,
                 centeredSource(QSizeF(m_dimmed.size()), full.size()));
    p.setOpacity(1.0);

    // 极轻的底部冷调渐变，给 Tips / Loading 一个可读的落点。
    QLinearGradient grad(0, height() * 0.72, 0, height());
    grad.setColorAt(0.0, QColor(6, 8, 14, 0));
    grad.setColorAt(1.0, QColor(6, 8, 14, qRound(70 * dim)));
    p.fillRect(full, grad);
}

void PlayerTransition::paintTips(QPainter &p, qreal opacity)
{
    if (opacity <= 0.001)
        return;
    p.save();
    p.setOpacity(opacity);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QFont font = wall::ThemeManager::uiFont(kTipsPx);
    p.setFont(font);
    const QFontMetrics fm(font);
    // 参考视频左下角是纯「Tip: ...」浅灰小字，不加图标、不加容器。
    const qreal baseline = height() - 34;
    const qreal left = 40;
    p.setPen(QColor(214, 219, 230, 232));
    const QRectF textRect(left, baseline - fm.height(),
                          width() * 0.62, fm.height() + 4);
    p.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter,
               fm.elidedText(m_tips, Qt::ElideRight, int(textRect.width())));
    p.restore();
}

void PlayerTransition::paintLoading(QPainter &p, qreal opacity)
{
    if (opacity <= 0.001)
        return;
    p.save();
    const qreal breathe = 0.86 + 0.14 * qSin(sweepPhase() * 2.0 * M_PI);
    p.setOpacity(opacity * breathe);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QFont font = wall::ThemeManager::uiFont(14, QFont::DemiBold);
    p.setFont(font);
    const QFontMetrics fm(font);
    const QString label = QStringLiteral("Loading...");
    const int tw = fm.horizontalAdvance(label);
    const int th = fm.height() + 6;
    const QRectF box(width() - 34 - tw - 10, height() - 30 - th, tw + 10, th);

    // 常态：文字压得很暗，几乎融进暗场；靠白色块扫过才显现。
    p.setPen(QColor(150, 155, 168, 96));
    p.drawText(box, Qt::AlignLeft | Qt::AlignVCenter, label);

    // Phigros 风格：白色实心块宽度接近整段文字，周期从左扫到右；
    // 只有被块覆盖的部分文字反色为深色，块外仍是暗色文字。
    const qreal phase = sweepPhase();
    const qreal blockW = box.width() * 0.94;
    const qreal travel = box.width() + blockW;
    const qreal bx = box.left() - blockW + phase * travel;
    const QRectF block(bx, box.top(), blockW, box.height());
    p.save();
    p.setClipRect(block.adjusted(0, -1, 0, 1));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(240, 242, 248));
    p.drawRect(block);
    p.setPen(QColor(0x1A, 0x1C, 0x24));
    p.drawText(box, Qt::AlignLeft | Qt::AlignVCenter, label);
    p.restore();

    if (phase > 0.93) {
        p.setPen(QPen(QColor(226, 229, 236, 160), 1.2));
        p.drawLine(QPointF(box.right() + 1, box.top() + 2),
                   QPointF(box.right() + 1, box.bottom() - 2));
    }
    p.restore();
}

void PlayerTransition::paintError(QPainter &p)
{
    const QFont titleFont = wall::ThemeManager::uiFont(17, QFont::DemiBold);
    const QFont hintFont = wall::ThemeManager::uiFont(13);
    QFontMetrics tfm(titleFont);
    const int w = qBound(320, tfm.horizontalAdvance(m_error) + 80, 520);
    const int h = 116;
    const QRectF box((width() - w) / 2.0, (height() - h) / 2.0, w, h);

    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(QColor(255, 255, 255, 26), 1.0));
    p.setBrush(QColor(0x16, 0x18, 0x20, 232));
    p.drawRoundedRect(box, 12, 12);

    p.setPen(QColor(232, 234, 240));
    p.setFont(titleFont);
    p.drawText(QRectF(box.left() + 24, box.top() + 22, box.width() - 48, 34),
               Qt::AlignLeft | Qt::AlignVCenter,
               tfm.elidedText(m_error, Qt::ElideRight, int(box.width() - 48)));
    p.setPen(QColor(160, 166, 180));
    p.setFont(hintFont);
    p.drawText(QRectF(box.left() + 24, box.bottom() - 44, box.width() - 48, 26),
               Qt::AlignLeft | Qt::AlignVCenter,
               QStringLiteral("按 Esc 或点击任意处返回"));
}

void PlayerTransition::paintEvent(QPaintEvent *)
{
    if (m_stage == Stage::Idle || m_stage == Stage::Finished)
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    // 1. 变黑过程：黑幕随 progress 0→kBlackoutEnd 从透明升到不透明，
    //    盖住下层界面；之后保持全黑底，形成「黑场 → 封面浮现」的变亮落点。
    const qreal scrim = blackoutLevel();
    p.fillRect(rect(), QColor(0x07, 0x09, 0x0E, qRound(255 * scrim)));

    // 尾部整体渐隐到全黑：封面 / 暗场 / Tips / Loading 一起退去。
    const qreal fadeOut = 1.0 - fadeOutLevel();

    // 2. 变亮：封面全屏居中淡入（不做卡片放大铺展、不做倾角归零）。
    const qreal br = brightness();
    if (br > 0.001)
        paintCover(p, br * fadeOut);

    // 3. 暗场：有层次压暗到暗场，给 Tips / Loading 一个可读落点。
    const qreal dim = dimLevel();
    if (dim > 0.001)
        paintDarkField(p, dim * fadeOut);

    // 尾部渐隐阶段覆盖一层纯黑，把整个画面收束到全黑。
    if (fadeOutLevel() > 0.001)
        p.fillRect(rect(), QColor(0x07, 0x09, 0x0E, qRound(255 * fadeOutLevel())));

    if (m_stage == Stage::Failed) {
        paintError(p);
        return;
    }

    paintTips(p, tipsOpacity());
    paintLoading(p, loadingOpacity());
}

void PlayerTransition::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (m_dimmedFor != size() && !m_cover.isNull())
        buildDimmedCover();
}

// 覆盖层是模态的：鼠标事件全部 accept，阻断向父链传播导致窗口跳位。
void PlayerTransition::mousePressEvent(QMouseEvent *event)
{
    if (m_stage == Stage::Failed) {
        cancel();
        emit returnRequested();   // 失败态点击任意处返回视频信息界面
    }
    event->accept();
}

void PlayerTransition::mouseMoveEvent(QMouseEvent *event) { event->accept(); }
void PlayerTransition::mouseReleaseEvent(QMouseEvent *event) { event->accept(); }

// ===========================================================================
// PlayerControlBar（旧占位，常态不显示）
// ===========================================================================

PlayerControlBar::PlayerControlBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("PlayerControlBar"));
    setAttribute(Qt::WA_TranslucentBackground, true);
    setFixedHeight(72);
    hide();
}

void PlayerControlBar::syncGeometryBar(const QSize &contentSize)
{
    setGeometry(0, contentSize.height() - height(), contentSize.width(), height());
}

void PlayerControlBar::setReveal(qreal value)
{
    const qreal v = clamp01(value);
    if (qFuzzyCompare(m_reveal, v))
        return;
    m_reveal = v;
    if (v <= 0.001) {
        hide();
    } else {
        if (!isVisible()) {
            show();
            raise();
        }
    }
    update();
}

void PlayerControlBar::paintEvent(QPaintEvent *)
{
    if (m_reveal <= 0.001)
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setOpacity(m_reveal);
    QLinearGradient grad(0, 0, 0, height());
    grad.setColorAt(0.0, QColor(7, 9, 14, 0));
    grad.setColorAt(1.0, QColor(7, 9, 14, 190));
    p.fillRect(rect(), grad);
    p.setPen(QPen(QColor(255, 255, 255, 40), 1.0));
    p.drawLine(QPointF(36, 12), QPointF(width() - 36, 12));
    p.setPen(QColor(214, 218, 228, 200));
    p.setFont(wall::ThemeManager::uiFont(12));
    p.drawText(QRectF(36, 26, width() - 72, 30),
               Qt::AlignLeft | Qt::AlignVCenter,
               QStringLiteral("按 Esc 返回视频信息界面"));
}
