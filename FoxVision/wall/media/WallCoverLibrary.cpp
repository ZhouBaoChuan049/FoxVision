#include "media/WallCoverLibrary.h"

#include "core/VideoCatalog.h"

#include <QImage>
#include <QImageReader>
#include <QSize>
#include <QtGlobal>

namespace wall {

namespace {

// folia useWallPosterArtwork: COVER_SIZE_STEPS / COVER_MAX_SIZE.
// 尺寸阶梯：解码目标长边按这三档取，避免产生任意尺寸的碎片缓存。
constexpr int kSizeSteps[] = { 256, 512, 1024 };
constexpr int kCoverMaxSize = 1200;
// ~48 MB of decoded variants; QCache evicts least-recently-used ones.
// 缓存预算约 48MB，超出时 QCache 自动淘汰最近最少使用的变体。
constexpr int kCacheBudgetKb = 48 * 1024;

} // namespace

// 私有构造：登记 QRC 里的测试封面资源（短 ASCII 别名，避免中文资源名编译问题），
// 并设置 QCache 内存预算。8000x3556 / 37MB 的原图以 1400px 缩放 JPEG 代替，
// 让可执行文件与解码器都保持轻量；真实视频帧日后经 PosterCardItem::setCover() 注入。
WallCoverLibrary::WallCoverLibrary()
{
    // 9 张 Phigros 主线 BOSS 曲封面，来自 VideoCatalog 的本地绝对路径，
    // 与视频/介绍按文件名一一对应；尺寸阶梯缓存策略保持不变。
    for (const VideoEntry &entry : VideoCatalog::entries())
        m_paths.append(entry.coverPath());
    m_decoded.setMaxCost(kCacheBudgetKb);
}

// 单例访问器：函数内静态对象，首次调用时构造并初始化封面路径。
WallCoverLibrary &WallCoverLibrary::instance()
{
    static WallCoverLibrary s_instance;
    return s_instance;
}

// 按索引取 QRC 路径；index 越界返回空字符串（调用方据此判定无效封面）。
QString WallCoverLibrary::coverPath(int index) const
{
    if (index < 0 || index >= m_paths.size())
        return QString();
    return m_paths.at(index);
}

// 尺寸阶梯解析：先把 devicePixels 钳到 [1, 1200]，再取第一个 ≥ 它的档位；
// 若超过最大档位（1024）仍 ≤1200，则钳到硬上限 1200。
int WallCoverLibrary::resolveCoverSizeStep(int devicePixels)
{
    // resolveCoverSizeStep(): the first step that covers the requested size;
    // anything beyond the ladder is clamped to the hard maximum.
    const int want = qBound(1, devicePixels, kCoverMaxSize);
    for (int step : kSizeSteps) {
        if (step >= want)
            return step;
    }
    return kCoverMaxSize;
}

// 复合缓存键：高 32 位放 coverIndex、低 32 位放 step，
// 唯一标识某个封面的某个解码尺寸变体。
quint64 WallCoverLibrary::variantKey(int coverIndex, int step)
{
    return (quint64(quint32(coverIndex)) << 32) | quint64(quint32(step));
}

// 解码并缓存 (coverIndex, step) 变体：
//   1. 若该变体在失败表或在途表 → 直接返回空图（防坏资源反复重试 / 防重入）；
//   2. 若 QCache 已有 → 命中返回；
//   3. 记入在途表，用 QImageReader 在解码阶段直接按 step 等比缩放（省内存）；
//   4. 对不预先报告尺寸的格式，退回全解码 + SmoothTransformation 缩放；
//   5. 移出在途表；解码为空则记入失败表；
//   6. 成功则以 image.sizeInBytes()/1024 为 cost 插入 QCache（下限 1KB）。
QPixmap WallCoverLibrary::decode(int coverIndex, int step)
{
    const quint64 key = variantKey(coverIndex, step);
    if (m_failed.contains(key) || m_decoding.contains(key))
        return QPixmap();
    if (QPixmap *ready = m_decoded.object(key))
        return *ready;

    // decodingVariants: never decode the same variant twice (also guards
    // against re-entrant paint while a decode is in progress).
    m_decoding.insert(key);

    const QString path = coverPath(coverIndex);
    QImage image;
    if (!path.isEmpty()) {
        QImageReader reader(path);
        reader.setAutoTransform(true);
        const QSize original = reader.size();
        if (original.isValid() && original.width() > 0 && original.height() > 0) {
            // Scale during decode, not after: the equivalent of folia asking
            // the artwork service for a specific cover size.
            reader.setScaledSize(original.scaled(QSize(step, step),
                                                 Qt::KeepAspectRatio));
            image = reader.read();
        }
        if (image.isNull()) {
            // Some formats do not report a size up front; fall back to a full
            // decode followed by a smooth downscale.
            QImageReader plain(path);
            plain.setAutoTransform(true);
            image = plain.read();
            if (!image.isNull())
                image = image.scaled(QSize(step, step), Qt::KeepAspectRatio,
                                     Qt::SmoothTransformation);
        }
    }

    m_decoding.remove(key);

    if (image.isNull()) {
        // failedVariants: a broken resource must not be retried every frame.
        m_failed.insert(key);
        return QPixmap();
    }

    auto *pixmap = new QPixmap(QPixmap::fromImage(image));
    const int costKb = qMax(1, int(image.sizeInBytes() / 1024));
    m_decoded.insert(key, pixmap, costKb);
    return *pixmap;
}

// 降级取图：在尺寸阶梯中从大往小找第一个 < step 且已解码的变体返回；
// 全都没有则返回空图。这样请求的档位尚未解码时卡片也不会闪空白。
QPixmap WallCoverLibrary::bestDecodedBelow(int coverIndex, int step) const
{
    // folia pickDisplay(): while the requested step is not decoded, show the
    // largest already-decoded smaller variant instead of an empty card.
    for (int i = int(sizeof(kSizeSteps) / sizeof(kSizeSteps[0])) - 1; i >= 0; --i) {
        const int smaller = kSizeSteps[i];
        if (smaller >= step)
            continue;
        if (QPixmap *ready = m_decoded.object(variantKey(coverIndex, smaller)))
            return *ready;
    }
    return QPixmap();
}

// 卡片取图主入口：校验 index → 解析目标 step → 命中 QCache 直接返回；
// 未命中则同步 decode 一次（Qt 资源在本地，同步解码比异步管线更可预测）；
// 仍失败则降级到 bestDecodedBelow()。
QPixmap WallCoverLibrary::pickDisplay(int coverIndex, int devicePixels)
{
    if (coverIndex < 0 || coverIndex >= m_paths.size())
        return QPixmap();

    const int step = resolveCoverSizeStep(devicePixels);
    const quint64 key = variantKey(coverIndex, step);
    if (QPixmap *ready = m_decoded.object(key))
        return *ready;

    // Qt resources are local, so one synchronous decode per (cover, step) is
    // cheaper and far more predictable than an async pipeline here. The
    // caches above still give the same "never blank, never repeat" behaviour.
    const QPixmap made = decode(coverIndex, step);
    if (!made.isNull())
        return made;

    return bestDecodedBelow(coverIndex, step);
}

// 主动预热：对真实需求（如展开大卡）提前解码目标档位到缓存；
// hover 不调用本函数，遵循 folia「hover 不预热」规则。
void WallCoverLibrary::prewarm(int coverIndex, int devicePixels)
{
    if (coverIndex < 0 || coverIndex >= m_paths.size())
        return;
    decode(coverIndex, resolveCoverSizeStep(devicePixels));
}

} // namespace wall
