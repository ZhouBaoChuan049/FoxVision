#include "media/CoverArtService.h"

#include "media/CoverGenerator.h"

#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QMetaObject>
#include <QThreadPool>
#include <QtGlobal>

namespace wall {

// ---------------------------------------------------------------------------
// Worker job
// ---------------------------------------------------------------------------
class CoverTask : public QRunnable
{
public:
    CoverTask(CoverArtService *service, int id, quint32 seed, int pixelSize, const QString &file)
        : m_service(service)
        , m_id(id)
        , m_seed(seed)
        , m_pixelSize(pixelSize)
        , m_file(file)
    {
        setAutoDelete(true);
    }

    void run() override
    {
        QImage image;

        if (!m_file.isEmpty()) {
            QImageReader reader(m_file);
            reader.setAutoTransform(true);
            const QSize target(m_pixelSize, m_pixelSize);
            reader.setScaledSize(reader.size().scaled(target, Qt::KeepAspectRatioByExpanding));
            image = reader.read();
        }

        if (image.isNull())
            image = CoverGenerator::render(m_seed, m_pixelSize, m_pixelSize);

        // Hand the pixels back to the GUI thread; QPixmap must not be created here.
        QMetaObject::invokeMethod(m_service, [service = m_service, id = m_id, image]() {
            service->onImageReady(id, image);
        }, Qt::QueuedConnection);
    }

private:
    CoverArtService *m_service = nullptr;
    int     m_id        = -1;
    quint32 m_seed      = 0;
    int     m_pixelSize = 256;
    QString m_file;
};

// ---------------------------------------------------------------------------
CoverArtService::CoverArtService(QObject *parent)
    : QObject(parent)
{
    // ~96 MB budget, cost expressed in kilobytes.
    m_cache.setMaxCost(96 * 1024);
}

CoverArtService::~CoverArtService() = default;

CoverArtService &CoverArtService::instance()
{
    static CoverArtService s_instance;
    return s_instance;
}

void CoverArtService::setLocalCoverDir(const QString &dir)
{
    m_localDir = dir;
    m_localFiles.clear();
    if (dir.isEmpty())
        return;

    const QDir d(dir);
    const QStringList filters{ QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"),
                               QStringLiteral("*.png"), QStringLiteral("*.webp") };
    for (const QString &name : d.entryList(filters, QDir::Files, QDir::Name))
        m_localFiles.push_back(d.absoluteFilePath(name));
}

void CoverArtService::request(int id, quint32 seed, int pixelSize)
{
    if (id < 0)
        return;
    if (m_cache.contains(id) || m_inflight.contains(id))
        return;

    const int size = qBound(128, pixelSize, 640);
    QString file;
    if (!m_localFiles.isEmpty())
        file = m_localFiles.at(int(seed % quint32(m_localFiles.size())));

    m_inflight.insert(id);
    QThreadPool::globalInstance()->start(new CoverTask(this, id, seed, size, file));
}

QPixmap CoverArtService::cover(int id) const
{
    QPixmap *cached = m_cache.object(id);
    return cached ? *cached : QPixmap();
}

void CoverArtService::onImageReady(int id, const QImage &image)
{
    m_inflight.remove(id);
    if (image.isNull())
        return;

    auto *pixmap = new QPixmap(QPixmap::fromImage(image));
    const int costKb = qMax(1, image.sizeInBytes() / 1024);
    m_cache.insert(id, pixmap, costKb);

    emit coverReady(id);
}

void CoverArtService::clear()
{
    m_cache.clear();
    m_inflight.clear();
}

} // namespace wall
