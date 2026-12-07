#pragma once

#include <QCache>
#include <QHash>
#include <QObject>
#include <QPixmap>
#include <QSet>
#include <QSize>

namespace wall {

// ---------------------------------------------------------------------------
// CoverArtService
// Asynchronous, cached cover provider.
//
//   * generation/decoding happens on a QThreadPool (never on the GUI thread)
//   * finished images are uploaded to the GUI thread, converted to QPixmap and
//     stored in an LRU cache bounded by memory
//   * cards ask for a cover once and get a `coverReady(id)` notification later
//
// The demo generates artwork procedurally, but `setLocalCoverDir()` lets real
// album art be used when a folder of images is available.
// ---------------------------------------------------------------------------
class CoverArtService : public QObject
{
    Q_OBJECT

public:
    static CoverArtService &instance();

    void request(int id, quint32 seed, int pixelSize);
    QPixmap cover(int id) const;
    bool    isCached(int id) const { return m_cache.contains(id); }

    void setLocalCoverDir(const QString &dir);

    void clear();

signals:
    void coverReady(int id);

private:
    friend class CoverTask;

    explicit CoverArtService(QObject *parent = nullptr);
    ~CoverArtService() override;

    void onImageReady(int id, const QImage &image);

    QCache<int, QPixmap> m_cache;
    QSet<int>            m_inflight;
    QStringList          m_localFiles;
    QString              m_localDir;
};

} // namespace wall
