#include "core/PosterDataModel.h"

#include "core/WallLayoutEngine.h"
#include "media/WallCoverLibrary.h"

#include <QRandomGenerator>
#include <QtMath>

namespace wall {

namespace {

const char *const kArtists[] = {
    "Aurora Lane", "夜航船", "Kaito Mori", "Lumen", "陈小满", "Neon Fields",
    "Hikari", "Sora & The Tide", "Low Tide Club", "柏林雾", "November Kids",
    "Vela", "Slow Weather", "南屿", "Paper Atlas", "The Quiet Hours"
};

const char *const kTitles[] = {
    "Glass Horizon", "潮汐之间", "Midnight Transit", "Paper Moons", "南方以南",
    "Slow Orbit", "霓虹渡口", "Velvet Static", "Sea of Signals", "凌晨四点的雾",
    "Analog Hearts", "Quiet Machines", "Blue Hour", "回声走廊", "Concrete Garden",
    "Silver Rain", "Soft Landing", "Half Light", "山与海", "Neon Cathedral",
    "Drift", "Winter Signal", "Parallel", "落日之前", "Satellite Lullaby"
};

const char *const kAlbums[] = {
    "Nocturne", "Bravais", "Ocean Floor", "Field Notes", "深蓝纪", "Lattice",
    "Northbound", "Sea Glass", "Slow Cinema", "Paper Rooms"
};

const char *const kCategories[] = { "ALBUM", "SINGLE", "EP", "LIVE" };

QString suffixedTitle(const QString &base, quint32 seed)
{
    switch (seed % 7) {
    case 0:  return base + QStringLiteral(" (Live)");
    case 1:  return base + QStringLiteral(" — Reprise");
    case 2:  return base + QStringLiteral(" (Remastered)");
    default: return base;
    }
}

} // namespace

PosterDataModel::PosterDataModel(QObject *parent)
    : QObject(parent)
{
}

void PosterDataModel::clear()
{
    m_records.clear();
    m_idToIndex.clear();
    m_originalRects.clear();
    m_worldBounds = QRectF();
    m_playingId   = -1;
    m_selectedId  = -1;
}

void PosterDataModel::generateDemoLibrary(int targetCount)
{
    clear();

    // Folia Bravais：12x8 块模板，128 格 + 8 缝隙，不再使用随机瀑布流。
    const QVector<WallLayoutEngine::Tile> tiles =
        WallLayoutEngine::buildBravais(qMax(12, targetCount));

    m_records.reserve(tiles.size());
    for (int i = 0; i < tiles.size(); ++i) {
        const WallLayoutEngine::Tile &t = tiles.at(i);
        m_records.push_back(buildRecord(i, QRectF(t.topLeft, t.size), t.shape));
        m_idToIndex.insert(i, i);
    }

    m_originalRects.reserve(m_records.size());
    m_worldBounds = QRectF();
    for (const PosterRecord &r : std::as_const(m_records)) {
        m_originalRects.push_back(r.rect);
        m_worldBounds = m_worldBounds.isNull() ? r.rect : m_worldBounds.united(r.rect);
    }

    emit libraryReset();
}

PosterRecord PosterDataModel::buildRecord(int index, const QRectF &rect, CardShape shape) const
{
    const quint32 seed = static_cast<quint32>(index) * 2654435761u + 0x9E3779B9u;

    PosterRecord r;
    r.id     = index;
    r.shape  = shape;
    r.rect   = rect;
    r.seed   = seed;
    // 不再给卡片分配强调色：Folia 空画框只有中性发丝线。

    r.title  = suffixedTitle(QString::fromUtf8(kTitles[(index * 7 + index / 5) % 25]), seed);
    r.artist = QString::fromUtf8(kArtists[(index * 3 + index / 11) % 16]);
    r.album  = QString::fromUtf8(kAlbums[(index * 5 + index / 9) % 10]);
    r.category = QString::fromLatin1(kCategories[seed % 4]);
    // 分析图：左上角长期存在的类型标签，说明这张卡是"视频"还是"歌曲"。
    r.kind     = (seed % 3 == 0) ? QStringLiteral("视频") : QStringLiteral("歌曲");
    // folia fallbackBackground(tile.id)：按稳定哈希从封面池挑一张，允许复用；
    // 周期回卷时同一逻辑 id 的副本会拿到同一张图，视觉不会跳变。
    const int coverCount = qMax(1, WallCoverLibrary::instance().coverCount());
    r.coverIndex = static_cast<int>((seed >> 9) % quint32(coverCount));
    r.year     = 2018 + static_cast<int>(seed % 9);

    const QChar letter = QChar(QLatin1Char('A').unicode() + static_cast<ushort>(seed % 6));
    r.code = QStringLiteral("%1-%2").arg(letter).arg(index + 1, 3, 10, QLatin1Char('0'));

    r.durationSec = 148 + static_cast<int>((seed >> 3) % 232);
    r.trackCount  = 1 + static_cast<int>((seed >> 7) % 11);
    r.favourite   = (seed % 9) == 0;

    return r;
}

const PosterRecord *PosterDataModel::find(int id) const
{
    const int index = m_idToIndex.value(id, -1);
    if (index < 0 || index >= m_records.size())
        return nullptr;
    return &m_records.at(index);
}

int PosterDataModel::indexOf(int id) const
{
    return m_idToIndex.value(id, -1);
}

QVector<int> PosterDataModel::idsIntersecting(const QRectF &worldRect) const
{
    QVector<int> out;
    out.reserve(48);
    // A linear scan is plenty for ~800 records (tens of microseconds) and keeps
    // the model free of index-invalidation bugs while editing.
    for (const PosterRecord &r : m_records) {
        if (r.rect.intersects(worldRect))
            out.push_back(r.id);
    }
    return out;
}

void PosterDataModel::setWorldPosition(int id, const QPointF &topLeft)
{
    const int index = indexOf(id);
    if (index < 0)
        return;

    PosterRecord &r = m_records[index];
    if (r.rect.topLeft() == topLeft)
        return;

    r.rect.moveTopLeft(topLeft);
    m_worldBounds = m_worldBounds.isNull() ? r.rect : m_worldBounds.united(r.rect);
    emit geometryChanged(id);
}

QHash<int, QPointF> PosterDataModel::worldPositions() const
{
    QHash<int, QPointF> out;
    out.reserve(m_records.size());
    for (const PosterRecord &r : m_records)
        out.insert(r.id, r.rect.topLeft());
    return out;
}

void PosterDataModel::applyWorldPositions(const QHash<int, QPointF> &positions)
{
    if (positions.isEmpty())
        return;

    m_worldBounds = QRectF();
    for (PosterRecord &r : m_records) {
        const auto it = positions.constFind(r.id);
        if (it != positions.constEnd())
            r.rect.moveTopLeft(it.value());
        m_worldBounds = m_worldBounds.isNull() ? r.rect : m_worldBounds.united(r.rect);
    }
    emit libraryReset();
}

void PosterDataModel::resetLayout()
{
    for (int i = 0; i < m_records.size() && i < m_originalRects.size(); ++i) {
        m_records[i].rect = m_originalRects.at(i);
        m_worldBounds = m_worldBounds.isNull() ? m_records[i].rect
                                               : m_worldBounds.united(m_records[i].rect);
    }
    emit libraryReset();
}

void PosterDataModel::togglePlaying(int id)
{
    setPlayingId(m_playingId == id ? -1 : id);
}

void PosterDataModel::setPlayingId(int id)
{
    if (id == m_playingId)
        return;
    if (id >= 0 && !find(id))
        return;

    const int previous = m_playingId;
    m_playingId = id;
    emit playingChanged(previous, m_playingId);
}

void PosterDataModel::setSelectedId(int id)
{
    if (id == m_selectedId)
        return;
    if (id >= 0 && !find(id))
        return;

    const int previous = m_selectedId;
    m_selectedId = id;
    emit selectionChanged(previous, m_selectedId);
}

} // namespace wall
