#pragma once

#include <QColor>
#include <QString>
#include <QVector>
#include <QWidget>

class QVariantAnimation;

namespace wall {

// ---------------------------------------------------------------------------
// WallOverlayPanel
// The fixed navigation panel that floats in the centre of the viewport. It is a
// plain child widget of the page (never parented to the scene) so the wall can
// scroll underneath it. Shows the current focus + library stats and hosts the
// lens chips (all / favourites / playing).
// ---------------------------------------------------------------------------
class WallOverlayPanel : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal fade READ fade WRITE setFade)

public:
    explicit WallOverlayPanel(QWidget *parent = nullptr);

    void setHeadline(const QString &eyebrow, const QString &title, const QString &subtitle,
                     const QColor &accent, bool animated = true);
    void setStatsText(const QString &text);
    void setLens(int lens);

    int  lens() const { return m_lens; }
    qreal fade() const { return m_fade; }
    void setFade(qreal v);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void lensChanged(int lens);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    QVector<QRectF> chipRects() const;
    static QStringList chipLabels();

    QString m_eyebrow;
    QString m_title;
    QString m_subtitle;
    QString m_stats;

    QString m_nextEyebrow;
    QString m_nextTitle;
    QString m_nextSubtitle;

    QColor m_accent;
    QColor m_nextAccent;
    qreal  m_fade = 1.0;
    bool   m_pendingSwap = false;

    QVariantAnimation *m_fadeAnim = nullptr;
    int m_lens = 0;
    int m_hoverChip = -1;
};

} // namespace wall
