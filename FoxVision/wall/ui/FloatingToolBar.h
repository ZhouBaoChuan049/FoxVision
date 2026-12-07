#pragma once

#include <QRect>
#include <QWidget>

namespace wall {

// ---------------------------------------------------------------------------
// FloatingToolBar
// Bottom-right floating control cluster (zoom / reset / edit / grid / theme).
// Fully hand painted so it matches the rest of the design language.
// ---------------------------------------------------------------------------
class FloatingToolBar : public QWidget
{
    Q_OBJECT

public:
    explicit FloatingToolBar(QWidget *parent = nullptr);

    void setEditActive(bool active);
    void setGridActive(bool active);
    void setDarkTheme(bool dark);

    bool isEditActive() const { return m_edit; }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void zoomInRequested();
    void zoomOutRequested();
    void resetRequested();
    void editToggled(bool active);
    void gridToggled(bool active);
    void themeToggled();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    enum Button { ZoomIn = 0, ZoomOut, Reset, Edit, Grid, Theme, ButtonCount };

    QRectF buttonRect(int index) const;
    int    buttonAt(const QPointF &pos) const;
    QString tooltipFor(int index) const;
    void   paintIcon(QPainter *p, int index, const QRectF &rect, const QColor &color);

    int m_hover   = -1;
    int m_pressed = -1;
    bool m_edit = false;
    bool m_grid = true;
    bool m_dark = true;
};

} // namespace wall
