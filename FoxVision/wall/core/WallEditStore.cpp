#include "core/WallEditStore.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

#include <algorithm>

namespace wall {

QString WallEditStore::filePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/wall_layout.json");
}

QHash<int, QPointF> WallEditStore::load()
{
    QHash<int, QPointF> out;

    QFile file(filePath());
    if (!file.open(QIODevice::ReadOnly))
        return out;

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject() || doc.object().value(QStringLiteral("version")).toInt(0) < 2)
        return out; // 旧瀑布流坐标不迁移到 Bravais 块布局

    const QJsonArray items = doc.object().value(QStringLiteral("cards")).toArray();
    for (const QJsonValue &v : items) {
        const QJsonObject o = v.toObject();
        const int id = o.value(QStringLiteral("id")).toInt(-1);
        if (id < 0)
            continue;
        out.insert(id, QPointF(o.value(QStringLiteral("x")).toDouble(),
                               o.value(QStringLiteral("y")).toDouble()));
    }
    return out;
}

bool WallEditStore::save(const QHash<int, QPointF> &positions)
{
    QJsonArray items;
    QList<int> ids = positions.keys();
    std::sort(ids.begin(), ids.end());
    for (int id : ids) {
        const QPointF p = positions.value(id);
        QJsonObject o;
        o.insert(QStringLiteral("id"), id);
        o.insert(QStringLiteral("x"), p.x());
        o.insert(QStringLiteral("y"), p.y());
        items.append(o);
    }

    QJsonObject root;
    root.insert(QStringLiteral("version"), 2);
    root.insert(QStringLiteral("cards"), items);

    QFile file(filePath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return true;
}

void WallEditStore::clear()
{
    QFile::remove(filePath());
}

} // namespace wall
