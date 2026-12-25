#pragma once

#include <QCache>
#include <QPixmap>
#include <QSet>
#include <QStringList>

namespace wall {

// ---------------------------------------------------------------------------
// WallCoverLibrary
// Qt/C++ port of the folia-major useWallPosterArtwork *strategy* (logic only,
// not the TypeScript code):
//   * a small pool of cover resources, deliberately reused across many cards
//   * size steps [256, 512, 1024] with a hard 1200 device-pixel cap
//   * decoded-variant cache, in-flight de-duplication, failed-variant cache
//   * pickDisplay() degrades to a smaller already-decoded variant while the
//     requested step is unavailable, so a card never flashes blank
//   * prewarm() is an explicit upgrade for real demand, never triggered by hover
// The library owns decoding and caching; PosterCardItem only draws.
// ---------------------------------------------------------------------------
// 封面解码与缓存服务（单例）：把 folia 的「海报封面策略」落地为 C++。
// 一小撮封面资源被大量卡片复用；按尺寸阶梯 [256,512,1024] 解码、
// 硬上限 1200 设备像素；用 QCache 限制内存、QSet 做在途去重与失败记录。
// 卡片只负责绘制，取图一律经 pickDisplay()，因此永不闪白、不重复解码。
class WallCoverLibrary
{
public:
    // 获取全局唯一实例（函数内静态对象，线程安全惰性初始化）。
    static WallCoverLibrary &instance();

    // 可用封面资源数量（= m_paths.size()）。
    int     coverCount() const { return m_paths.size(); }

    // 按索引取封面 QRC 路径；越界返回空字符串。
    QString coverPath(int index) const;

    // 解码尺寸硬上限（1200 设备像素），防止超大图爆内存。
    static int maxCoverSize() { return 1200; }

    // 把请求的 devicePixels 映射到尺寸阶梯中第一个 ≥ 它的档位，
    // 超过阶梯则钳到 maxCoverSize()。
    static int resolveCoverSizeStep(int devicePixels);

    // Best currently available variant for a card of `devicePixels` long edge.
    // 返回当前可用的最佳封面：优先精确档位，其次同步解码一次，
    // 解码失败则降级为已解码的更小档位，保证卡片不闪空白。
    QPixmap pickDisplay(int coverIndex, int devicePixels);

    // Explicit upgrade on real demand (e.g. an expanded card). Hover never
    // calls this, matching folia's "no prewarm on hover" rule.
    // 真实需求（如展开大卡）时才主动解码升级；hover 绝不调用，与 folia 一致。
    void prewarm(int coverIndex, int devicePixels);

    // Diagnostics used by the smoke tests. 冒烟诊断接口：
    // 已解码变体数、解码失败变体数、缓存占用（KB）。
    int decodedVariantCount() const { return m_decoded.count(); }
    int failedVariantCount() const { return m_failed.size(); }
    int cacheCostKb() const { return m_decoded.totalCost(); }

private:
    // 私有构造：初始化 QRC 封面路径列表并设置 QCache 内存预算（48MB）。
    WallCoverLibrary();

    // 把 (coverIndex, step) 打包成 64 位缓存键：高 32 位 index、低 32 位 step。
    static quint64 variantKey(int coverIndex, int step);

    // 解码某个 (coverIndex, step) 变体并写入 QCache；
    // 命中失败表/在途表直接返回空图，避免重复解码与重入。
    QPixmap decode(int coverIndex, int step);

    // 在尺寸阶梯中从大到小找小于 step、且已解码的变体，作为降级显示。
    QPixmap bestDecodedBelow(int coverIndex, int step) const;

    QStringList m_paths;                 // QRC 封面资源路径池
    QCache<quint64, QPixmap> m_decoded;   // decodedVariants，按内存预算 LRU 淘汰
    QSet<quint64>            m_decoding;  // decodingVariants（在途去重，防重入）
    QSet<quint64>            m_failed;    // failedVariants（坏资源只记一次不再重试）
};

} // namespace wall
