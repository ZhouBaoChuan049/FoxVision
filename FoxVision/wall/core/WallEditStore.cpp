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
    // v6 及更早是「全正方形卡片」的旧布局；v7 起改为巨大海报墙 +
    // folia blockTemplates 矩形卡片，pitch 160→136、墙间隙 58、周期改为
    // 14248x9168。旧坐标会让卡片重叠、盖住通道或留空洞，不做迁移。
    if (!doc.isObject() || doc.object().value(QStringLiteral("version")).toInt(0) < 7)
        return out;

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
    root.insert(QStringLiteral("version"), 7);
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
