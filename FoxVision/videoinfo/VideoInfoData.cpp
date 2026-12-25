#include "videoinfo/VideoInfoData.h"

#include "core/VideoCatalog.h"
#include "media/WallCoverLibrary.h"

#include <QStringList>

namespace wall {
namespace {

} // namespace

// 详情界面所有文字均来自真实资源（VideoCatalog 的 9 套 Phigros 主线 BOSS 曲），
// 与封面、视频按文件名一一对应；不再有任何自编标题、作者、分类或介绍文案。
VideoInfoData VideoInfoData::fromRecord(const PosterRecord &record)
{
    const VideoEntry &entry = VideoCatalog::at(record.catalogIndex);
    VideoInfoData d;
    d.code       = record.code;
    d.title      = entry.title;
    d.artist     = entry.artist;
    d.kind       = QStringLiteral("视频");
    d.coverIndex = record.coverIndex;
    d.coverPath  = WallCoverLibrary::instance().coverPath(record.coverIndex);
    d.introTitle = QStringLiteral("视频介绍");
    d.intro      = entry.intro;   // 介绍信息样本.txt 的对应段落原文

    // 8 项元信息全部取自真实资源字段，不编造点赞/播放/弹幕/审核等数据。
    d.metas.clear();
    d.metas.reserve(8);
    d.metas.append({ QStringLiteral("CHAPTER / 章节"), entry.chapter });
    d.metas.append({ QStringLiteral("ARTIST / 曲师"), entry.artist });
    d.metas.append({ QStringLiteral("DURATION / 时长"), record.durationText() });
    d.metas.append({ QStringLiteral("TITLE / 曲目"), entry.title });
    d.metas.append({ QStringLiteral("CODE / 编号"), record.code });
    d.metas.append({ QStringLiteral("SOURCE / 来源"), QStringLiteral("Phigros Main Story") });
    d.metas.append({ QStringLiteral("KIND / 类型"), QStringLiteral("视频") });
    d.metas.append({ QStringLiteral("COVER / 封面"), entry.coverFile });

    return d;
}

} // namespace wall
