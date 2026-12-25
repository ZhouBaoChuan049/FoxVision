#pragma once

#include <QColor>
#include <QPixmap>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QWidget>

class QPropertyAnimation;

// ---------------------------------------------------------------------------
// 进/出播放页通用过场动画组件
//
// 职责边界：
// - 只负责「视频信息界面 → 播放页」与「播放页 → 视频信息界面」两段对称的
//   视觉过场，不承载播放器业务逻辑、不加载视频、不创建独立顶层窗口。
// - 挂在 MainWindow 的 contentWidget 上，完整占据内容区，随窗口尺寸变化由
//   syncGeometry() 同步。
//
// 视觉时序（单一 progress 时间线驱动，进/出完全复用同一套）：
//   1. 变黑（有过程）：黑幕从透明淡入到不透明，盖住下层界面；
//   2. 变亮：该视频的封面全屏居中淡入（不做卡片放大铺展、不做倾角归零）；
//   3. 暗场：有层次的非线性压暗 + 左下 Tips + 右下 Phigros 风格白块扫光 Loading；
//   4. 变黑：暗场画面整体渐隐到全黑，随后交给目标页面（进：播放页 / 出：详情层）。
//
// 时长：原过场约 3920ms（1300 + 2×1100 + 420），缩短到原来的 70% ≈ 2744ms。
// ---------------------------------------------------------------------------
class PlayerTransition : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal progress READ progress WRITE setProgress)

public:
    // 对外可查询的动画阶段（冒烟断言 / 状态诊断用）。
    enum class Stage {
        Idle,         // 未启动
        Blackout,     // 变黑过程
        Brightening,  // 变亮，封面全屏浮现
        Darkening,    // 暗场压暗 + Tips/Loading + 尾部渐隐到黑
        Failed,       // 加载失败（保留错误提示）
        Finished,     // 已完成，画面交给目标页面
    };
    Q_ENUM(Stage)

    // 过场方向：复用同一套「黑 → 亮封面 → 暗场 → 黑」动画。
    enum class Mode {
        Enter,  // 进入播放页，完成后 emit playbackReady()
        Exit,   // 退出播放页，完成后 emit returnRequested()
    };
    Q_ENUM(Mode)

    explicit PlayerTransition(QWidget *parent = nullptr);

    // 启动过场。cover 是该视频对应的完整封面；mode 决定完成后的去向。
    void start(const QPixmap &cover, Mode mode = Mode::Enter);
    // Esc / 返回：中止动画，回到原视频信息界面。
    void cancel();

    void syncGeometry(const QSize &contentSize);
    // Finished 已把画面交给目标页面，不算「过场进行中」；否则主窗口的
    // Esc 护卫与再次进入详情→播放的链路会误判为仍在过场。
    bool isActive() const {
        return m_stage != Stage::Idle && m_stage != Stage::Finished;
    }
    Stage stage() const { return m_stage; }
    Mode mode() const { return m_mode; }
    qreal progress() const { return m_progress; }
    int totalDurationMs() const;

    // Tips 文案可按播放器功能动态配置。
    void setTipsText(const QString &text);
    QString tipsText() const { return m_tips; }
    static QString defaultTipsText();

    // 阶段诊断接口（廉价只读，全部由 progress 推导，天然单调无竞态）。
    qreal blackoutLevel() const;    // 底层黑幕强度 0..1（变黑段）
    qreal brightness() const;       // 封面浮现亮度 0..1（变亮段）
    qreal dimLevel() const;         // 暗场压暗程度 0..1
    qreal tipsOpacity() const;      // Tips 淡入程度
    qreal loadingOpacity() const;   // Loading 整体淡入程度
    qreal sweepPhase() const;       // 白色扫光块相位 0..1
    qreal fadeOutLevel() const;     // 尾部整体渐隐到黑 0..1
    QRectF coverRect() const;       // 封面绘制矩形（全屏居中，不拉伸）
    QString errorMessage() const { return m_error; }
    int sweepLoops() const;         // 扫光总次数（=2）
    int tipsPixelSize() const;      // Tips 字号

public slots:
    // 保留加载状态解耦接口：外部首帧就绪时调用可提前结束过场进入播放页。
    void notifyVideoReady();
    void notifyVideoFailed(const QString &message);

signals:
    // Enter 过场完成：主窗口应显示 PlayerPage 并开始视频播放。
    void playbackReady();
    // Exit 过场完成 / 用户取消 / 加载失败：主窗口应返回视频信息界面。
    void returnRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void setProgress(qreal value);
    void setStage(Stage stage);
    void finish();
    void buildDimmedCover();
    QRectF centeredSource(const QSizeF &source, const QSizeF &target) const;
    void paintCover(QPainter &p, qreal opacity);
    void paintDarkField(QPainter &p, qreal dim);
    void paintTips(QPainter &p, qreal opacity);
    void paintLoading(QPainter &p, qreal opacity);
    void paintError(QPainter &p);

    QPixmap m_cover;                 // 原始完整封面
    QPixmap m_dimmed;                // 有层次压暗后的封面（保留构图/色彩关系）
    QSize   m_dimmedFor;             // 压暗图对应的目标尺寸
    QString m_tips;

    qreal m_progress = 0.0;          // 0..1 单一动画进度，所有阶段共享
    Stage m_stage = Stage::Idle;
    Mode  m_mode = Mode::Enter;
    QString m_error;

    QPropertyAnimation *m_progressAnim = nullptr;   // 唯一驱动
};

// ---------------------------------------------------------------------------
// 极简播放器控制栏（旧占位）：保留类型以兼容主窗口装配，当前播放页已由
// PlayerPage 自带真实控制条接管，本类常态 setReveal(0.0) 不显示。
// ---------------------------------------------------------------------------
class PlayerControlBar : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal reveal READ reveal WRITE setReveal)

public:
    explicit PlayerControlBar(QWidget *parent = nullptr);

    qreal reveal() const { return m_reveal; }
    void setReveal(qreal value);
    void syncGeometryBar(const QSize &contentSize);

signals:
    void backRequested();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    qreal m_reveal = 0.0;
};
