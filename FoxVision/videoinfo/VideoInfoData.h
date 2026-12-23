#pragma once

#include "core/PosterRecord.h"

#include <QString>
#include <QVector>

namespace wall {

// 详情界面里的一行元信息。label 沿用参考图的「ENGLISH / 中文」格式，
// 内容按标注要求换成视频业务字段，不再出现发行年份/文件格式/码率。
struct VideoInfoMeta
{
    QString label;
    QString value;
};

// 纯值对象：详情界面上所有文字都由它提供，控件不自己造数据。
// 全部由 PosterRecord::seed 稳定派生，同一张卡片反复打开内容一致。
struct VideoInfoData
{
    QString code;          // 卡片编号，参考图标注「卡片的编号」
    QString title;         // 名称
    QString artist;        // 作者
    QString kind;          // "视频" / "歌曲"
    QString introTitle;    // "视频介绍" / "歌曲介绍"
    QString intro;         // 介绍正文
    QString coverPath;     // 封面资源路径
    int     coverIndex = -1;
    QVector<VideoInfoMeta> metas;   // 固定 8 项，双列 4 行

    static VideoInfoData fromRecord(const PosterRecord &record);
};

} // namespace wall
