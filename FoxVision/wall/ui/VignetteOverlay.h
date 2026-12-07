#pragma once

#include <QPixmap>
#include <QWidget>

namespace wall {

// ---------------------------------------------------------------------------
// VignetteOverlay
// Non-interactive glass layer painted on top of the wall: edge falloff plus a
// soft top scrim so the floating panels always read against the artwork.
// The gradient is pre-rendered into a pixmap so panning stays cheap.
// ---------------------------------------------------------------------------
class VignetteOverlay : public QWidget
{
    Q_OBJECT

public:
    explicit VignetteOverlay(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void rebuildCache();

    QPixmap m_cache;
};

} // namespace wall
