#pragma once

#include "videoinfo/VideoInfoData.h"

#include <QAbstractButton>
#include <QPixmap>
#include <QWidget>

class QVariantAnimation;

namespace wall {

// ---------------------------------------------------------------------------
// 左上角返回按钮：圆形深底 + 矢量 chevron。图样照参考图的小黑圆 + "<"，
// 不使用 Unicode 字形；fade 由覆盖层控制，鼠标靠近左上角才淡入。
// ---------------------------------------------------------------------------
class VideoBackButton : public QAbstractButton
{
    Q_OBJECT
    Q_PROPERTY(qreal fade READ fade WRITE setFade)

public:
    explicit VideoBackButton(QWidget *parent = nullptr);

    qreal fade() const { return m_fade; }
    void setFade(qreal value);
    void setHovered(bool hovered);

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    qreal m_fade = 0.0;
    bool m_hovered = false;
};

// ---------------------------------------------------------------------------
// 大封面卡底部的动作按钮：矢量播放三角 / 加号，全部为真实可聚焦控件。
// ---------------------------------------------------------------------------
class VideoActionButton : public QAbstractButton
{
    Q_OBJECT

public:
    enum class Glyph { Play, AddToQueue };

    explicit VideoActionButton(Glyph glyph, const QString &text = QString(),
                               QWidget *parent = nullptr);

    // 与大封面卡同角度倾斜：按钮仍是可聚焦的真实控件，只是内部绘制绕中心旋转，
    // 因此视觉上和卡片里的标题文字保持平行。
    void setTilt(qreal degrees);
    qreal tilt() const { return m_tilt; }
    QSizeF visualSize() const;   // 旋转前的按钮视觉尺寸
    QRectF visualRect() const;   // 居中，供父卡片在旋转坐标系里对齐

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    void paintVisual(QPainter &painter, const QRectF &r) const;

    Glyph m_glyph;
    QString m_text;
    QSizeF m_visualSize;
    qreal m_tilt = 0.0;
    bool m_hovered = false;
};

// ---------------------------------------------------------------------------
// 左侧大封面卡：整张卡从背景画布脱离后落在这里。
// 视觉上按 kTiltDeg 倾斜，封面按 cover 居中裁剪；标题、作者沿用卡片原有文字，
// 底部保留播放按钮与「加入队列」按钮。按钮是真实子控件，位置经同一旋转
// 变换换算，因此键盘焦点与点击都成立。
// ---------------------------------------------------------------------------
class VideoCoverCard : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal tilt READ tilt WRITE setTilt)

public:
    explicit VideoCoverCard(QWidget *parent = nullptr);

    qreal tilt() const { return m_tilt; }
    void setTilt(qreal degrees);

    void setContent(const VideoInfoData &data, const QPixmap &cover);
    // 过场动画起点：当前完整封面与卡片视觉外框（只读取）。
    const QPixmap &coverPixmap() const { return m_cover; }
    QRectF visualCardBox() const { return cardBox(); }

    // 冒烟诊断（廉价只读）
    qreal actionTilt() const;
    bool  marqueeAvailable() const;      // 标题是否需要滑动窗口
    qreal marqueeOffset() const;
    int   marqueeDuration() const;       // 往返一次时长（验证「要慢」）
    bool  marqueeHovered() const;
    qreal marqueeOverflow() const;
    bool  marqueeRunning() const;     // 摆动动画是否正在跑
    QPointF titleHoverPoint() const;     // 标题窗口中心，已换算到 widget 坐标

signals:
    void playRequested();
    void queueRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    QRectF cardBox() const;   // widget 内居中留白后的正方形卡片，留出旋转与阴影余量
    QPointF rotateAroundCenter(const QPointF &p) const;
    QPointF unrotateAroundCenter(const QPointF &p) const;
    QRectF titleWindow() const;   // 卡片局部坐标下标题的「滑动窗口」
    void layoutActions();
    void configureMarquee();
    void setMarqueeHovered(bool hovered);

    QPixmap m_cover;
    VideoInfoData m_data;
    qreal m_tilt = 0.0;

    VideoActionButton *m_play = nullptr;
    VideoActionButton *m_queue = nullptr;

    // 长标题的滑动窗口：只有标题超出窗口宽度、且鼠标悬停在窗口内时才摆动。
    QVariantAnimation *m_marqueeAnim = nullptr;
    QVariantAnimation *m_marqueeReturn = nullptr;
    qreal m_marqueeOverflow = 0.0;   // 需要滚动才能看完的像素数
    qreal m_marqueeOffset = 0.0;     // 当前文字左移量（0 .. -overflow）
    bool  m_marqueeHovered = false;
    bool  m_marqueeConfigured = false;  // 防止同尺寸 resize 打断摆动
};

// ---------------------------------------------------------------------------
// 顶部资料切换：文字按标注为「视频资料 / 音频资料」，选中态有下划线。
// ---------------------------------------------------------------------------
class VideoTabButton : public QAbstractButton
{
    Q_OBJECT
    Q_PROPERTY(qreal reveal READ reveal WRITE setReveal)

public:
    explicit VideoTabButton(const QString &text, QWidget *parent = nullptr);

    qreal reveal() const { return m_reveal; }
    void setReveal(qreal value);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    qreal m_reveal = 1.0;
};

// ---------------------------------------------------------------------------
// 右侧信息区：编号、名称、作者、双列 4 行元信息、介绍标题与正文。
// 全部按参考图的排版自绘，reveal 驱动淡入 + 轻微上移。
// ---------------------------------------------------------------------------
class VideoInfoPanel : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal reveal READ reveal WRITE setReveal)

public:
    explicit VideoInfoPanel(QWidget *parent = nullptr);

    qreal reveal() const { return m_reveal; }
    void setReveal(qreal value);
    void setContent(const VideoInfoData &data);
    bool audioTabSelected() const;
    int metaCount() const { return m_data.metas.size(); }  // 冒烟诊断

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void layoutTabs();
    QString bodyText() const;
    void drawMetaCell(QPainter *painter, const QRectF &cell, const VideoInfoMeta &meta,
                      int labelSize, int valueSize) const;

    VideoInfoData m_data;
    qreal m_reveal = 1.0;
    VideoTabButton *m_videoTab = nullptr;
    VideoTabButton *m_audioTab = nullptr;
};

} // namespace wall
