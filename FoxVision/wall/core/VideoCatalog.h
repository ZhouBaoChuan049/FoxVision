#pragma once

#include <QString>
#include <QVector>

namespace wall {

// ============================================================================
// VideoCatalog —— Phigros 主线 BOSS 曲「视频 / 封面 / 介绍」三元组资源清单
//
// 9 套资源的来源都在 image/VideoTestSource/ 下，按文件名一一对应：
//   - 视频文件/*.mp4         （真实影片，运行时本地绝对路径加载，不进 QRC）
//   - 视频封面/*.png         （2048x1080 封面，同样本地路径加载）
//   - 视频介绍信息样本.txt   （01~09 的曲名 / 章节 / 英文介绍）
//
// 资源目录由编译期宏 FOXVIDEO_SOURCE_DIR 注入（源码绝对路径），
// 运行时也支持回退到 exe 同级目录下的 VideoTestSource/。
// 768 张卡片按稳定索引复用这 9 套资源（允许多个卡片复用同一套）。
// ============================================================================
struct VideoEntry
{
    int     index       = -1;    // 0..8，与目录中的序号一致
    QString title;               // 曲目名（来自介绍信息样本.txt 的编号行）
    QString chapter;             // 章节（Chapter 5..9 / 终章）
    QString artist;              // 曲师（来自封面文件名 "曲名.曲师.png"）
    QString intro;               // 介绍正文（来自介绍信息样本.txt，原文保留）
    QString coverFile;           // 视频封面/ 下的文件名
    QString videoFile;           // 视频文件/ 下的文件名
    int     durationSec = 0;     // 真实视频时长（秒，用于详情与未就绪时的兜底）

    // 封面 / 视频的绝对本地路径（根据资源根目录拼接）。
    QString coverPath() const;
    QString videoPath() const;
};

class VideoCatalog
{
public:
    // 资源根目录（优先编译期宏 FOXVIDEO_SOURCE_DIR，回退到 exe 旁）。
    static QString rootDir();

    // 全部 9 套资源（函数内静态，首次调用时初始化）。
    static const QVector<VideoEntry> &entries();

    // 资源套数（9）。
    static int count();

    // 按 0..8 取一条资源；越界时返回第 0 条。
    static const VideoEntry &at(int index);

    // 把卡片逻辑 id 稳定映射到 0..8 的资源下标，允许多个卡片复用同一套资源。
    static int indexForCard(int cardId);
};

} // namespace wall
