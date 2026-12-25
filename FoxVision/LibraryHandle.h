#ifndef LIBRARYHANDLE_H
#define LIBRARYHANDLE_H

#include <QAbstractButton>
#include <QEasingCurve>
#include <QSize>

class QGraphicsOpacityEffect;
class QVariantAnimation;

// 「书库」小书签的几何指标（Qt 逻辑像素）。
// 形态参考逐帧参考视频里的窄竖书签，参数参考 folia-major PanelHandle：
// 48 圆形按钮 / bg-black/40 / backdrop-blur / 240ms easeOut 出现 / 160ms 反馈。
namespace LibraryHandleMetrics {
    constexpr int   Width    = 30;
    constexpr int   Height   = 64;
    constexpr qreal Radius   = 9.0;
    constexpr int   LeftEdge = 6;    // 完全滑出后距内容区左边缘的距离
}

// 工具栏完全收拢隐藏后，从窗口左边缘滑出的半透明圆角小组件。
// - 真实 QAbstractButton：可点击、可键盘聚焦，hover / pressed / focus 状态完整；
// - 自绘圆角、发丝描边与竖排「书库」二字，不使用 Unicode 字形冒充图标；
// - 出现 / 退出走 opacity + 横向位移，不动画布局属性（impeccable animate.md）。
class LibraryHandle : public QAbstractButton
{
    Q_OBJECT

public:
    explicit LibraryHandle(QWidget *parent = nullptr);

    // 内容区尺寸变化时重新定位（纵向居中、横向贴左边缘）。
    void syncGeometry(const QSize &contentSize);
    void slideIn();
    void slideOut();

    qreal reveal() const { return m_reveal; }
    bool  isShown() const { return m_shown; }

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    void setReveal(qreal value);
    void animateReveal(qreal to, int durationMs, QEasingCurve::Type curve);
    void animateHover(qreal to);
    void applyRevealGeometry();

    QSize m_contentSize;
    qreal m_reveal = 0.0;   // 0=完全滑出窗口外 / 1=落在左边缘
    qreal m_hover  = 0.0;
    bool  m_shown  = false;
    QVariantAnimation *m_anim = nullptr;
    QVariantAnimation *m_hoverAnim = nullptr;
    QGraphicsOpacityEffect *m_opacity = nullptr;
};

#endif // LIBRARYHANDLE_H
