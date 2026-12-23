#include "videoinfo/VideoInfoData.h"

#include "media/WallCoverLibrary.h"

#include <QLocale>
#include <QStringList>

namespace wall {
namespace {

// 与卡片标题/作者同一套中性中文语汇，避免详情界面出现另一种文风。
const char *const kGenres[] = {
    "氛围 · 城市夜景", "氛围 · 海边", "纪录 · 旅途", "电子 · 视觉",
    "独立 · 现场", "实验 · 短片", "环境 · 自然", "叙事 · 日常"
};
const char *const kReviewers[] = { "林澈", "沈砚", "许一", "周晚", "陈屿", "苏禾" };

QString grouped(quint32 n)
{
    return QLocale(QLocale::English, QLocale::UnitedStates).toString(qulonglong(n));
}

} // namespace

VideoInfoData VideoInfoData::fromRecord(const PosterRecord &record)
{
    const quint32 s = record.seed;
    VideoInfoData d;
    d.code       = record.code;
    d.title      = record.title;
    d.artist     = record.artist;
    d.kind       = record.kind.isEmpty() ? QStringLiteral("视频") : record.kind;
    d.coverIndex = record.coverIndex;
    d.coverPath  = WallCoverLibrary::instance().coverPath(record.coverIndex);

    const bool isSong = (d.kind == QStringLiteral("歌曲"));
    d.introTitle = isSong ? QStringLiteral("歌曲介绍") : QStringLiteral("视频介绍");

    // 8 项字段严格按设计参考的红字清单，UI 排列沿用参考图的双列网格。
    d.metas.clear();
    d.metas.reserve(8);

    const int month = 1 + static_cast<int>((s >> 4) % 12);
    const int day   = 1 + static_cast<int>((s >> 8) % 28);
    const int hour  = static_cast<int>((s >> 12) % 24);
    const int minute= static_cast<int>((s >> 16) % 60);
    d.metas.append({ QStringLiteral("UPLOAD / 上回传时间"),
                     QStringLiteral("%1-%2-%3  %4:%5")
                         .arg(record.year).arg(month, 2, 10, QLatin1Char('0'))
                         .arg(day, 2, 10, QLatin1Char('0'))
                         .arg(hour, 2, 10, QLatin1Char('0'))
                         .arg(minute, 2, 10, QLatin1Char('0')) });
    d.metas.append({ QStringLiteral("DURATION / 上传时长"), record.durationText() });
    d.metas.append({ QStringLiteral("UPLOADER / 上传用户"),
                     QStringLiteral("@%1").arg(record.artist) });
    d.metas.append({ QStringLiteral("GENRE / 分类标签"),
                     QString::fromUtf8(kGenres[(s >> 5) % 8]) });
    d.metas.append({ QStringLiteral("LIKES / 点赞数"),
                     grouped(1200 + (s >> 6) % 88000) });
    d.metas.append({ QStringLiteral("PLAYS / 播放数"),
                     grouped(12000 + (s >> 10) % 960000) });
    d.metas.append({ QStringLiteral("DANMAKU / 弹幕数量"),
                     grouped(120 + (s >> 13) % 9800) });
    d.metas.append({ QStringLiteral("REVIEWER / 审核人员"),
                     QString::fromUtf8(kReviewers[(s >> 17) % 6]) });

    // 介绍文案只做展示用，写得自然一些，不编造平台功能或认证状态。
    if (isSong) {
        d.intro = QStringLiteral(
            "这首来自 %1 的《%2》，把很轻的旋律和一点噪声留在了同一条音轨里。"
            "前奏铺得很慢，人声进来之后也没有急着把情绪推上去，适合在夜里连着听几遍。"
            "如果你刚好在找一段不打扰人的背景音，就从这里开始吧。")
                      .arg(d.artist, d.title);
    } else {
        d.intro = QStringLiteral(
            "这段影像来自 %1 的《%2》。镜头在城市的夜色里缓慢推进，把细碎的光、"
            "远处的声音和偶尔经过的人留在画面上；没有刻意安排的叙事，更像一次安静的记录。"
            "画面之外没有太多要解释的东西，找个舒服的位置，慢慢看完就好。")
                      .arg(d.artist, d.title);
    }

    return d;
}

} // namespace wall
