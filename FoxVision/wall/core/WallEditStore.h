#pragma once

#include <QHash>
#include <QPointF>
#include <QString>

namespace wall {

// ============================================================================
// WallEditStore —— 卡片编辑位置的持久化（纯静态 JSON 文件 IO）
//
// 把用户拖动过的卡片位置存到应用数据目录下的 wall_layout.json。
// 与 PosterDataModel 分离，使模型保持纯数据、不掺文件 IO。
// 带 version 字段：当前 v7，旧版本坐标不迁移，load() 直接返回空表回默认布局。
// ============================================================================
class WallEditStore
{
public:
    // 返回持久化文件路径（AppDataLocation/wall_layout.json），并确保目录存在。
    static QString filePath();

    // 读取已保存的 {id -> 左上角} 位置；文件不存在或 version<7 时返回空表。
    static QHash<int, QPointF> load();
    // 把 positions 以 version=7 写入 JSON；成功返回 true，打开失败返回 false。
    static bool save(const QHash<int, QPointF> &positions);
    // 删除持久化文件（恢复默认布局时用）。
    static void clear();
};

} // namespace wall
