#pragma once

#include <QColor>
#include <QRectF>
#include <QString>

namespace wall {

// ============================================================================
// PosterRecord —— 单张海报卡片的数据值对象（纯数据，无行为、无 Qt 控件）
//
// 一张卡片的所有信息都在这里，坐标使用「世界坐标」：
//   - 世界坐标是布局引擎一次性生成后固定的坐标，不随相机平移/缩放而变化；
//   - 相机只移动视图变换，从不修改 PosterRecord；
//   - 只有用户显式编辑（拖动卡片）时才会改 rect，并由 WallEditStore 持久化。
// 卡片图形项（PosterCardItem）只持有本结构的一份拷贝并按 id 从模型同步。
// ============================================================================

// 卡片形状枚举：供早期瀑布流与形状计算使用。
// 当前「巨大海报墙」布局主要由 BlockSlot 的 cols/rows 直接决定宽高，
// 这里的枚举值由 shapeForSlot() 按长宽比归类得到，写入记录供外部读取。
enum class CardShape {
    Square = 0,   // 正方形，宽高比 1 : 1
    Portrait = 1, // 竖版，宽高比约 1 : 1.42
    Tall = 2,     // 长竖版，宽高比约 1 : 1.85
    Wide = 3      // 横幅，宽高比约 2.9 : 1（左封面、右信息）
};

struct PosterRecord
{
    int      id         = -1;      // 卡片唯一逻辑 id（等于生成序号，稳定不变）
    QString  title;                // 标题，展示在卡片与详情界面
    QString  artist;               // 作者 / 创作者名
    QString  album;                // 所属专辑名
    QString  category;             // 分类标签：ALBUM / SINGLE / EP / LIVE
    QString  kind;                 // "歌曲" / "视频" —— 卡片左上角长期存在的类型标签
    QString  code;                 // 目录编号，如 "A-014"，供详情界面显示
    int      coverIndex = -1;      // 封面池索引（WallCoverLibrary），允许不同卡片复用同一张图
    int      catalogIndex = -1;    // VideoCatalog 资源套下标 0..8，决定标题/封面/视频/介绍
    int      durationSec = 0;      // 时长（秒）
    int      year        = 2026;   // 年份
    int      trackCount  = 1;      // 曲目数
    bool     favourite   = false;  // 是否已收藏（控制 hover 星标初始状态）

    CardShape shape  = CardShape::Square; // 形状分类（由 slot 长宽比推导）
    QRectF    rect;                       // 世界坐标几何：左上角 + 尺寸
    quint32   seed   = 0;                 // 由 id 派生的稳定哈希种子，驱动元信息与封面分配
    QColor    accent;                     // 每卡强调色（当前中性风格下未使用，保留字段）

    // 返回卡片尺寸，即 rect 的大小（世界坐标单位）。
    QSizeF size() const { return rect.size(); }

    // 是否为横幅卡（宽卡在布局与详情中有特殊处理）。
    bool   isWide() const { return shape == CardShape::Wide; }

    // 把时长 durationSec 格式化为 "M:SS"（秒补零到两位），供界面显示。
    QString durationText() const
    {
        const int m = durationSec / 60;
        const int s = durationSec % 60;
        return QStringLiteral("%1:%2").arg(m).arg(s, 2, 10, QLatin1Char('0'));
    }
};

} // namespace wall
