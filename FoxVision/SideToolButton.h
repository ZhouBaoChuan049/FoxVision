#ifndef SIDETOOLBUTTON_H
#define SIDETOOLBUTTON_H

#include <QAbstractButton>
#include <QColor>
#include <QString>

#include "ToolbarIcons.h"

class QVariantAnimation;

// 工具栏通用按钮：统一自绘，支持三种形态与 hover / pressed / checked 三态。
// - Icon:           纯图标方形按钮（顶部星形、搜索、设置、更多、窗口布局）
// - VerticalText:   竖排文字胶囊按钮（FoxVision / Mine / Admin）
// - IconVerticalText: 图标 + 竖排文字（Creator 探索）
class SideToolButton : public QAbstractButton
{
    Q_OBJECT
    Q_PROPERTY(qreal hoverProgress READ hoverProgress WRITE setHoverProgress)

public:
    enum class Style { Icon, VerticalText, IconVerticalText };

    SideToolButton(ToolbarIcon icon, const QString &text, Style style,
                   QWidget *parent = nullptr, bool checkable = false);

    qreal hoverProgress() const { return m_hover; }
    void setHoverProgress(qreal value);

    // 强调色：仅 Creator 使用（浅青绿）；留空则走中性浅灰/白。
    void setAccentColor(const QColor &color) { m_accent = color; update(); }

    // 胶囊圆角，默认 30px
    void setCornerRadius(qreal radius) { m_radius = radius; update(); }

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    void animateHover(qreal target);
    void drawVerticalText(QPainter &painter, const QRectF &rect, const QColor &color);

    ToolbarIcon m_icon;
    QString m_text;
    Style m_style;
    QColor m_accent;
    qreal m_radius = 10.0;   // 圆角矩形：10px 圆角，不是胶囊
    qreal m_hover = 0.0;
    QVariantAnimation *m_hoverAnim = nullptr;
};

#endif // SIDETOOLBUTTON_H
