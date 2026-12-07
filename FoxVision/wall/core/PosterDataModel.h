#pragma once

#include "core/PosterRecord.h"

#include <QHash>
#include <QObject>
#include <QVector>

namespace wall {

// ---------------------------------------------------------------------------
// PosterDataModel
// Owns every poster record of the wall. Cards never own their data: they read
// it from the model so that playing / selection state stays centralised.
// ---------------------------------------------------------------------------
class PosterDataModel : public QObject
{
    Q_OBJECT

public:
    explicit PosterDataModel(QObject *parent = nullptr);

    // Builds the demo library: procedural metadata + world layout.
    void generateDemoLibrary(int targetCount);
    void clear();

    int  count() const { return m_records.size(); }
    const PosterRecord &at(int index) const { return m_records.at(index); }
    const QVector<PosterRecord> &records() const { return m_records; }

    const PosterRecord *find(int id) const;
    int  indexOf(int id) const;

    // --- viewport culling query -------------------------------------------
    // Returns the ids of all cards whose world rect intersects `worldRect`.
    QVector<int> idsIntersecting(const QRectF &worldRect) const;

    QRectF worldBounds() const { return m_worldBounds; }

    // --- geometry editing --------------------------------------------------
    void setWorldPosition(int id, const QPointF &topLeft);
    QHash<int, QPointF> worldPositions() const;
    void applyWorldPositions(const QHash<int, QPointF> &positions);
    void resetLayout();

    // --- playing state -----------------------------------------------------
    int  playingId() const { return m_playingId; }
    void togglePlaying(int id);
    void setPlayingId(int id);

    // --- selection state ---------------------------------------------------
    int  selectedId() const { return m_selectedId; }
    void setSelectedId(int id);

signals:
    void libraryReset();
    void geometryChanged(int id);
    void playingChanged(int previousId, int currentId);
    void selectionChanged(int previousId, int currentId);

private:
    PosterRecord buildRecord(int index, const QRectF &rect, CardShape shape) const;

    QVector<PosterRecord> m_records;
    QHash<int, int>       m_idToIndex;
    QVector<QRectF>       m_originalRects;
    QRectF                m_worldBounds;
    int                   m_playingId  = -1;
    int                   m_selectedId = -1;
};

} // namespace wall
