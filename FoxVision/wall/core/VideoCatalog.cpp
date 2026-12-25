#include "core/VideoCatalog.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

namespace wall {

namespace {

// 编译期注入的源码资源目录（见 FoxVision.pro 的 DEFINES）。
// 若未定义（例如其它工程引用），回退到 exe 同级目录。
QString resolveRoot()
{
#ifdef FOXVIDEO_SOURCE_DIR
    const QString compiled = QStringLiteral(FOXVIDEO_SOURCE_DIR);
    if (QFileInfo::exists(compiled + QStringLiteral("/视频文件")))
        return compiled;
#endif
    const QString besideExe = QCoreApplication::applicationDirPath()
                            + QStringLiteral("/VideoTestSource");
    if (QFileInfo::exists(besideExe + QStringLiteral("/视频文件")))
        return besideExe;
    // 再往上一级找（兼容构建目录在源码子目录的情况）。
    const QString oneUp = QCoreApplication::applicationDirPath()
                        + QStringLiteral("/../../FoxVision/FoxVision/image/VideoTestSource");
    return oneUp;
}

// 9 套资源的显式一一对应表：
//   index / 标题 / 章节 / 曲师 / 介绍 / 封面文件 / 视频文件 / 时长(秒)
// 标题与介绍原文取自 视频介绍信息样本.txt 的 01~09；
// 曲师取自封面文件名「曲名.曲师.png」；
// 视频按曲名缩写与封面一一对应（spas / iga / rrharil / 321 / df /
// entrance-to-the-chaos / ds / exoplanetary-mirage / to-phase2）。
const QVector<VideoEntry> &catalogData()
{
    static const QVector<VideoEntry> data = {
        { 0,
          QStringLiteral("Spasmodic"),
          QStringLiteral("Chapter 5"),
          QStringLiteral("姜米條颶風元力上人"),
          QStringLiteral("A pulse breaks the silence, then refuses to settle. Spasmodic moves like a signal caught between control and collapse: sharp bursts, restless momentum, and sudden turns collide in a relentless rush. Every beat feels urgent, as if the world is struggling to remain intact while something powerful presses against its limits. Yet beneath the chaos lies a strange sense of purpose. The track does not simply overwhelm; it challenges you to keep your balance when certainty disappears. Step into the rhythm, follow its fractures, and discover how much strength can emerge from instability. Every second tests the limits of endurance."),
          QStringLiteral("Spasmodic.姜米條颶風元力上人.png"),
          QStringLiteral("spas-unlock.mp4"), 28 },
        { 1,
          QStringLiteral("Igallta"),
          QStringLiteral("Chapter 6"),
          QStringLiteral("SeURa"),
          QStringLiteral("Beyond the edge of memory, a distant light begins to call. Igallta unfolds with an otherworldly elegance, balancing delicate beauty against an immense, almost sacred force. Its melodies seem to drift through forgotten skies, while each rhythmic surge draws you closer to something that cannot be named. There is wonder here, but also loneliness: the feeling of reaching toward a truth that has always remained just beyond your grasp. As the sound rises, the boundary between dream and reality grows thin. Listen closely, and let the journey carry you toward the unknown. Even silence seems to remember its name, forever."),
          QStringLiteral("Igallta.SeURa.png"),
          QStringLiteral("iga-main.mp4"), 19 },
        { 2,
          QStringLiteral("Rrhar'il"),
          QStringLiteral("Chapter 7"),
          QStringLiteral("TeamGrimoire"),
          QStringLiteral("An ancient mechanism awakens beneath a sky filled with unanswered questions. Rrhar'il carries the weight of a forgotten world, where solemn melodies, intricate rhythms, and overwhelming energy converge. Its progression feels like a trial: each passage reveals another layer, each climax demands greater resolve. The music is mysterious without becoming distant, majestic without losing its urgency. You are not merely watching a legend unfold; you are moving through its final challenge. When the rhythm reaches its height, hesitation has no place. Stand firm, face the unknown, and let the echoes guide you onward. Beyond the trial, only the truth remains."),
          QStringLiteral("Rrharil.TeamGrimoire.png"),
          QStringLiteral("rrharil-unlock.mp4"), 35 },
        { 3,
          QStringLiteral("DESTRUCTION 3,2,1"),
          QStringLiteral("Chapter 8"),
          QStringLiteral("Normal1zervsBrokenNerdz"),
          QStringLiteral("Warning: the system has entered an irreversible sequence. DESTRUCTION 3,2,1 erupts with mechanical intensity, driving percussion, and relentless acceleration. Its soundscape feels like a machine tearing through its own safeguards, turning precision into chaos and momentum into an unstoppable force. Every impact pushes the structure closer to failure, yet the rhythm remains fiercely controlled, as though destruction itself has become a carefully executed program. There is no promise of rescue, no pause for regret. When the countdown begins, all that remains is to face the collapse head-on and witness what survives beyond the final impact. Silence follows the final signal."),
          QStringLiteral("DESTRUCTION321.Normal1zervsBrokenNerdz.png"),
          QStringLiteral("321-unlock-final-plus.mp4"), 27 },
        { 4,
          QStringLiteral("Distorted Fate"),
          QStringLiteral("Chapter 8"),
          QStringLiteral("Sakuzyo"),
          QStringLiteral("Fate is rarely a straight road. It bends, fractures, and leaves its meaning scattered across the choices we make. Distorted Fate transforms that uncertainty into a journey, where soaring melodies meet dramatic shifts and rhythmic force. Beauty and tension exist side by side, creating the sense of standing before a future that refuses to reveal itself. Each movement feels like resistance against an invisible current, a struggle to reclaim direction from forces beyond control. The path may be distorted, but it is not yet decided. Take one step forward, and make the unknown your own. Your next choice changes everything."),
          QStringLiteral("DistortedFate.Sakuzyo.png"),
          QStringLiteral("df-unlock.mp4"), 47 },
        { 5,
          QStringLiteral("Entrance to the Chaos"),
          QStringLiteral("Chapter 9"),
          QStringLiteral("打打だいずvssiromaru"),
          QStringLiteral("The door opens, and order is left behind. Entrance to the Chaos plunges into a world of unstable patterns, fierce momentum, and relentless rhythmic pressure. Its sound feels like opposing forces colliding, each strike widening the fracture between structure and disorder. There is little time to hesitate: the music advances in sharp turns and explosive waves, demanding complete attention. Yet chaos is not emptiness. Beneath its turbulence, hidden patterns begin to emerge, waiting for someone brave enough to follow them. Cross the threshold, trust your instincts, and discover what lies beyond the point of no return. Nothing remains untouched afterward."),
          QStringLiteral("EntrancetotheChaos.打打だいずvssiromaru.png"),
          QStringLiteral("entrance-to-the-chaos-intro.mp4"), 46 },
        { 6,
          QStringLiteral("Desultory Signals"),
          QStringLiteral("Chapter 9"),
          QStringLiteral("technoplanet"),
          QStringLiteral("Across a fractured distance, faint transmissions drift through the noise, carrying fragments of a message no one can fully understand. Desultory Signals turns that uncertainty into motion, weaving bright electronic textures and restless rhythms into a journey through scattered moments. Each sound feels like a beacon appearing briefly before fading into the dark, leaving only an echo and another direction to follow. The track balances urgency with a sense of discovery, as though searching itself has become the purpose. Keep listening between the signals. Somewhere beyond the interference, a connection is waiting to be found, if you dare to follow."),
          QStringLiteral("DesultorySignals.technoplanet.png"),
          QStringLiteral("ds-unlock-intro-sound.mp4"), 18 },
        { 7,
          QStringLiteral("Exoplanetary Mirage"),
          QStringLiteral("Chapter 9"),
          QStringLiteral("かめりあ"),
          QStringLiteral("Far beyond familiar horizons, a distant world shimmers like a promise that may never be reached. Exoplanetary Mirage captures the wonder of deep space through vivid motion, intricate textures, and a dazzling sense of scale. Its energy surges like a voyage through unknown atmospheres, where every horizon reveals another illusion and every answer opens a new question. Beneath the brilliance lies uncertainty: perhaps the destination is real, perhaps it is only a reflection cast by the void. Keep moving, even when the stars deceive you. The search itself becomes the journey, and the mirage becomes your guide. Beyond the stars."),
          QStringLiteral("ExoplanetaryMirage.かめりあ.png"),
          QStringLiteral("exoplanetary-mirage-intro.mp4"), 40 },
        { 8,
          QStringLiteral("To Phase 2"),
          QStringLiteral("Main Story / Finale"),
          QStringLiteral("Pigeon Games"),
          QStringLiteral("Beyond the boundaries of the known universe, a silent phenomenon begins to unfold. A distant void stretches across the stars, bending light and distorting the fabric of space itself. Amid this cosmic silence, a solitary figure emerges, suspended between stillness and motion. The world seems to dissolve around her, as fragments of reality drift into an endless abyss. Yet this is not an ending. It is a transition, a passage toward something deeper and more mysterious. As the darkness gives way to another vision, the journey enters its next phase. What awaits beyond remains unwritten."),
          QStringLiteral("to-phase2.png"),
          QStringLiteral("to-phase2.mp4"), 34 },
    };
    return data;
}

} // namespace

QString VideoEntry::coverPath() const
{
    return VideoCatalog::rootDir() + QStringLiteral("/视频封面/") + coverFile;
}

QString VideoEntry::videoPath() const
{
    return VideoCatalog::rootDir() + QStringLiteral("/视频文件/") + videoFile;
}

QString VideoCatalog::rootDir()
{
    static const QString root = resolveRoot();
    return root;
}

const QVector<VideoEntry> &VideoCatalog::entries()
{
    return catalogData();
}

int VideoCatalog::count()
{
    return catalogData().size();
}

const VideoEntry &VideoCatalog::at(int index)
{
    const auto &data = catalogData();
    if (index < 0 || index >= data.size())
        return data.first();
    return data.at(index);
}

int VideoCatalog::indexForCard(int cardId)
{
    const int n = count();
    if (n <= 0)
        return 0;
    // 稳定、分散的映射：相邻卡片尽量拿到不同资源，周期回卷同一 id 结果不变。
    const int mixed = (cardId * 7 + cardId / 9) % n;
    return mixed < 0 ? mixed + n : mixed;
}

} // namespace wall
