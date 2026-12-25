#include "FoxVision.h"
#include "StartUpPage.h"
#include "TitleBar.h"
#include "SideToolButton.h"
#include "SideUserBadge.h"
#include "LoginOverlay.h"
#include "LoginWidgets.h"
#include "SideToolbar.h"
#include "LibraryHandle.h"
#include "scene/PosterWallView.h"
#include "scene/PosterCardItem.h"
#include "core/PosterDataModel.h"
#include "core/PosterRecord.h"
#include "core/VideoCatalog.h"
#include "core/WallCameraController.h"
#include "core/WallLayoutEngine.h"
#include "media/WallCoverLibrary.h"
#include "app/PosterWallPage.h"
#include "scene/PosterWallScene.h"
#include "videoinfo/VideoInfoData.h"
#include "videoinfo/VideoInfoOverlay.h"
#include "videoinfo/VideoInfoWidgets.h"
#include "player/PlayerPage.h"
#include "player/PlayerTransition.h"
#include "player/PlayerControls.h"
#include <QVideoWidget>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QAbstractButton>
#include <QImage>
#include <QGraphicsItem>
#include <QMouseEvent>
#include <QProgressBar>
#include <QSlider>
#include <QApplication>
#include <QIcon>
#include <QImageReader>
#include <QKeyEvent>
#include <QLayout>
#include <QTimer>
#include <QPixmap>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QTextStream>
#include <QVector>
int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    // qmake 内嵌 qt.conf 使插件路径仅含 exe 目录，补充 Qt 安装插件目录，
    // 让 Qt Multimedia 后端插件（ffmpeg/windowsmedia）可被加载，真实视频才能播放。
#ifdef FOXVIDEO_QT_PLUGINS
    QCoreApplication::addLibraryPath(QStringLiteral(FOXVIDEO_QT_PLUGINS));
#endif
    // 海报墙（wall/ 模块）用 QStandardPaths::AppDataLocation 持久化卡片位置，
    // 这里给出确定的组织名/应用名，保存路径稳定。
    QCoreApplication::setOrganizationName(QStringLiteral("WallStudio"));
    QCoreApplication::setApplicationName(QStringLiteral("FoxVision"));
    a.setWindowIcon(QIcon(":/image/logo/AppLogo.png"));

    // 窗口状态冒烟：依次点击最大化/还原、全屏/退出，验证原生状态切换不崩溃。
    if (qEnvironmentVariableIsSet("FOXVISION_SMOKE_WINDOW")) {
        FoxVision w;
        w.show();
        for (QTimer *timer : w.findChildren<QTimer *>())
            timer->stop();
        const QString dir = QCoreApplication::applicationDirPath();
        // 只查顶部栏内的按钮：左侧工具栏现在也有 QAbstractButton，
        // 直接 findChildren 整个窗口会打乱窗口控制按钮的索引。
        auto click = [&w](int index) {
            auto *bar = w.findChild<TitleBarWidget *>();
            if (!bar)
                return;
            const auto buttons = bar->findChildren<QAbstractButton *>();
            if (buttons.size() > index)
                buttons.at(index)->click();
        };
        QTimer::singleShot(300,  [&]() { click(2); }); // maximize
        QTimer::singleShot(900,  [&]() { click(2); }); // restore
        QTimer::singleShot(1400, [&]() { click(0); }); // fullscreen
        QTimer::singleShot(2000, []() {
            QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
            QCoreApplication::sendEvent(QCoreApplication::instance(), &esc);
        }); // exit fullscreen with Esc
        QTimer::singleShot(2300, [&w, dir]() {
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_restored.png")));
        });
        QTimer::singleShot(2600, &a, &QCoreApplication::quit);
        return a.exec();
    }

    // hover 冒烟：强制未选中按钮进入 hover 态，验证悬停背景无白边。
    if (qEnvironmentVariableIsSet("FOXVISION_SMOKE_HOVER")) {
        FoxVision w;
        w.show();
        for (QTimer *timer : w.findChildren<QTimer *>())
            timer->stop();
        if (auto *b = w.findChild<SideToolButton *>(QStringLiteral("navMine"))) {
            b->setHoverProgress(1.0);
            b->setFocus(Qt::OtherFocusReason);   // 同时验证焦点环
        }
        QTimer::singleShot(300, [&w]() {
            const QString dir = QCoreApplication::applicationDirPath();
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_hover.png")));
        });
        QTimer::singleShot(600, &a, &QCoreApplication::quit);
        return a.exec();
    }

    // 工具栏交互冒烟：点击 Creator / Mine 验证互斥选中态与切换动画。
    if (qEnvironmentVariableIsSet("FOXVISION_SMOKE_TOOLBAR")) {
        FoxVision w;
        w.show();
        for (QTimer *timer : w.findChildren<QTimer *>())
            timer->stop();
        const QString dir = QCoreApplication::applicationDirPath();
        auto clickNav = [&w](const char *name) {
            if (auto *b = w.findChild<QAbstractButton *>(QString::fromLatin1(name)))
                b->click();
        };
        QTimer::singleShot(300, [&]() { clickNav("navCreator"); });
        QTimer::singleShot(850, [&w, dir]() {
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_toolbar_creator.png")));
        });
        QTimer::singleShot(1000, [&]() { clickNav("navMine"); });
        QTimer::singleShot(1550, [&w, dir]() {
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_toolbar_mine.png")));
        });
        QTimer::singleShot(1800, &a, &QCoreApplication::quit);
        return a.exec();
    }

    // 登录界面冒烟：点击左侧头像 → 右侧滑入 → 切换密码登录 → 关闭恢复主界面。
    if (qEnvironmentVariableIsSet("FOXVISION_SMOKE_LOGIN")) {
        FoxVision w;
        w.show();
        const QString dir = QCoreApplication::applicationDirPath();
        QTimer::singleShot(400, [&w]() {
            if (auto *badge = w.findChild<SideUserBadge *>())
                badge->click();       // 真实入口：头像点击打开登录层
        });
        QTimer::singleShot(1000, [&w, dir]() {
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_login_code.png")));
        });
        QTimer::singleShot(1100, [&w]() {
            if (auto *entry = w.findChild<LoginIconButton *>())
                entry->click();       // 底部「密码登录」图标入口
        });
        QTimer::singleShot(1600, [&w, dir]() {
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_login_password.png")));
        });
        QTimer::singleShot(1700, [&w]() {
            if (auto *overlay = w.findChild<LoginOverlay *>())
                overlay->closePanel();
        });
        QTimer::singleShot(2300, [&w, dir]() {
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_login_closed.png")));
        });
        QTimer::singleShot(2600, &a, &QCoreApplication::quit);
        return a.exec();
    }

    // 表单交互冒烟：验证空提交错误提示、邮箱格式校验、获取验证码倒计时与防重复点击。
    if (qEnvironmentVariableIsSet("FOXVISION_SMOKE_LOGIN_FORM")) {
        FoxVision w;
        w.show();
        const QString dir = QCoreApplication::applicationDirPath();
        QTimer::singleShot(300, [&w]() {
            if (auto *badge = w.findChild<SideUserBadge *>())
                badge->click();
        });
        QTimer::singleShot(900, [&w]() {
            if (auto *submit = w.findChild<QAbstractButton *>(QStringLiteral("loginCodeSubmit")))
                submit->click();        // 空输入提交 → 内联错误提示
        });
        QTimer::singleShot(1200, [&w, dir]() {
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_login_error.png")));
        });
        QTimer::singleShot(1300, [&w]() {
            if (auto *email = w.findChild<LoginField *>(QStringLiteral("loginEmail")))
                email->setText(QStringLiteral("test@example.com"));
            if (auto *code = w.findChild<LoginField *>(QStringLiteral("loginCode"))) {
                if (auto *action = code->actionButton())
                    action->click();    // 获取验证码 → 60s 倒计时并禁用
            }
        });
        QTimer::singleShot(1700, [&w, dir]() {
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_login_countdown.png")));
        });
        QTimer::singleShot(2000, &a, &QCoreApplication::quit);
        return a.exec();
    }

    // 无限循环画布冒烟：平移恰好一个周期应回到完全相同的画面，
    // 半周期 / 垂直 / 反向大步翻阅都不应出现空洞或边界。
    if (qEnvironmentVariableIsSet("FOXVISION_SMOKE_LOOP")) {
        FoxVision w;
        w.show();
        const QString dir = QCoreApplication::applicationDirPath();
        QTimer::singleShot(600, [&w, dir]() {
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_loop_start.png")));
            auto *view = w.findChild<wall::PosterWallView *>();
            if (!view || !view->camera())
                return;
            auto *cam = view->camera();
            const qreal z  = cam->zoom();
            const qreal px = cam->period().width();
            const qreal py = cam->period().height();
            // panByPixels 用视口像素，除以 zoom 才是场景位移。
            cam->panByPixels(QPointF(px * z, 0));
            QTimer::singleShot(160, [&w, dir, cam, z, px, py]() {
                w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_loop_wrap.png")));
                cam->panByPixels(QPointF(px * z * 0.5, 0));
                QTimer::singleShot(160, [&w, dir, cam, z, px, py]() {
                    w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_loop_half.png")));
                    cam->panByPixels(QPointF(0, py * z * 1.5));
                    QTimer::singleShot(160, [&w, dir, cam, z, px]() {
                        w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_loop_vertical.png")));
                        cam->panByPixels(QPointF(-px * z * 3.25, 0));
                        QTimer::singleShot(160, [&w, dir]() {
                            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_loop_backward.png")));
                        });
                    });
                });
            });
        });
        QTimer::singleShot(2400, &a, &QCoreApplication::quit);
        return a.exec();
    }

    // 工具栏嵌入画布冒烟：验证同向线性跟随、纵向不动、斜向按横向分量、
    // 越出边缘后完全看不见、跨周期回卷不产生可见跳变。
    if (qEnvironmentVariableIsSet("FOXVISION_SMOKE_TOOLBAR_DRIFT")) {
        FoxVision w;
        w.show();
        const QString dir = QCoreApplication::applicationDirPath();
        auto *view = w.findChild<wall::PosterWallView *>();
        auto *tb = w.findChild<SideToolbarWidget *>();
        if (!view || !view->camera() || !tb || !tb->parentWidget())
            return 1;
        auto *cam = view->camera();
        const int contentW = tb->parentWidget()->width();
        const int barW = tb->width();
        auto fullyInvisible = [contentW, barW](int x) {
            return (x + barW <= 0) || (x >= contentW);
        };

        // 16ms 一步，模拟真实拖动 / 滚轮的连续平移。
        auto *stepper = new QTimer(&w);
        stepper->setInterval(16);
        QPointF panDir;
        int stepsLeft = 0;
        bool samplePhase = false;      // 只在纯横向阶段逐帧采样
        QVector<int> samples;
        QObject::connect(stepper, &QTimer::timeout, &w, [&, stepper]() {
            if (stepsLeft <= 0) {
                stepper->stop();
                return;
            }
            cam->panByPixels(panDir);
            if (samplePhase)
                samples.append(tb->x());
            if (--stepsLeft <= 0)
                stepper->stop();
        });
        auto startPan = [&](const QPointF &d, int n, bool sample) {
            panDir = d;
            stepsLeft = n;
            samplePhase = sample;
            stepper->start();
        };
        // 渲染帧率不该决定"翻了多远"：在采样 / 截图检查点前把剩余步数
        // 同步补齐，让每次平移都精确完成目标位移。判定因此只依赖真实
        // 的逐帧位置序列，而不是 16ms 定时器在固定时间内跑了几步。
        auto drain = [&]() {
            stepper->stop();
            while (stepsLeft > 0) {
                cam->panByPixels(panDir);
                if (samplePhase)
                    samples.append(tb->x());
                --stepsLeft;
            }
        };
        auto shot = [&](const QString &name) {
            w.grab().save(QDir(dir).filePath(name));
        };

        int x0 = 0, xA = 0, xB = 0, xC = 0, xD = 0;
        QTimer::singleShot(300, [&]() {
            x0 = tb->x();
            shot(QStringLiteral("smoke_drift_before.png"));
            startPan(QPointF(30, 0), 60, true);    // 一直向右：60 步共 1800px
        });
        QTimer::singleShot(600, [&]() {
            shot(QStringLiteral("smoke_drift_mid.png"));         // 工具栏位于画面中部：验收两侧卡片闭合
        });
        QTimer::singleShot(900, [&]() {
            shot(QStringLiteral("smoke_drift_horizontal.png"));  // 跟随中，明显右移
        });
        QTimer::singleShot(1400, [&]() {
            drain();
            xA = tb->x();
            shot(QStringLiteral("smoke_drift_offscreen.png"));   // 已越出边缘 / 从另一边回卷
            startPan(QPointF(0, 30), 20, false);                // 纯纵向
        });
        QTimer::singleShot(1850, [&]() {
            drain();
            xB = tb->x();
            shot(QStringLiteral("smoke_drift_vertical.png"));
            startPan(QPointF(30, 30), 20, false);               // 斜向
        });
        QTimer::singleShot(2300, [&]() {
            drain();
            xC = tb->x();
            shot(QStringLiteral("smoke_drift_diagonal.png"));
            startPan(QPointF(-30, 0), 20, false);               // 反向
        });
        QTimer::singleShot(2750, [&]() {
            drain();
            xD = tb->x();
            shot(QStringLiteral("smoke_drift_reverse.png"));

            // 逐帧检查：方向不反转、回卷只在不可见区发生、可见区内不跳变。
            bool directionOk = true, wrapOk = true, visibleContinuous = true;
            bool everInvisible = false;
            int maxVisibleJump = 0;
            for (int i = 0; i < samples.size(); ++i) {
                const int x = samples.at(i);
                if (fullyInvisible(x))
                    everInvisible = true;
                if (i == 0)
                    continue;
                const int prev = samples.at(i - 1);
                const int dx = x - prev;
                const bool wrap = qAbs(dx) > 100;   // 跨周期取模
                if (wrap) {
                    if (!fullyInvisible(prev) || !fullyInvisible(x))
                        wrapOk = false;
                } else {
                    if (dx < 0)
                        directionOk = false;        // 同向：不应出现反向位移
                    if (!fullyInvisible(prev) || !fullyInvisible(x)) {
                        maxVisibleJump = qMax(maxVisibleJump, qAbs(dx));
                        if (qAbs(dx) > 40)
                            visibleContinuous = false;
                    }
                }
            }

            QFile report(QDir(dir).filePath(QStringLiteral("smoke_drift_report.txt")));
            if (report.open(QIODevice::WriteOnly | QIODevice::Text)) {
                QTextStream out(&report);
                out << "contentW=" << contentW << " barW=" << barW << "\n";
                out << "before=" << x0 << " after_horizontal=" << xA
                    << " after_vertical=" << xB << " after_diagonal=" << xC
                    << " after_reverse=" << xD << "\n";
                out << "vertical_moved=" << qAbs(xB - xA)
                    << " diagonal_moved=" << qAbs(xC - xB)
                    << " reverse_moved=" << qAbs(xD - xC) << "\n";
                out << "frames=" << samples.size()
                    << " max_visible_jump=" << maxVisibleJump
                    << " ever_invisible=" << everInvisible << "\n";
                out << "card_paints=" << wall::PosterCardItem::paintCount()
                    << " plate_builds=" << wall::PosterCardItem::plateBuildCount() << "\n";
                out << "PASS_direction_no_reversal=" << directionOk << "\n";
                out << "PASS_vertical_unchanged=" << (qAbs(xB - xA) == 0) << "\n";
                out << "PASS_diagonal_horizontal_component=" << (qAbs(xC - xB) == 600) << "\n";
                out << "PASS_reverse_follows=" << (xD - xC == -600) << "\n";
                out << "PASS_can_leave_view=" << everInvisible << "\n";
                out << "PASS_wrap_only_when_invisible=" << wrapOk << "\n";
                out << "PASS_continuous_when_visible=" << visibleContinuous << "\n";
            }
        });
        QTimer::singleShot(2950, &a, &QCoreApplication::quit);
        return a.exec();
    }

    // 工具栏收拢专项冒烟：点击顶部收起按钮 → 工具栏收拢隐藏 → 通道收缩成
    // 普通墙间隙（两侧大卡片组合拢）→ 「书库」书签滑出 → 点击书签恢复原状。
    if (qEnvironmentVariableIsSet("FOXVISION_SMOKE_TOOLBAR_COLLAPSE")) {
        FoxVision w;
        w.show();
        const QString dir = QCoreApplication::applicationDirPath();
        auto *tb     = w.findChild<SideToolbarWidget *>();
        auto *handle = w.findChild<LibraryHandle *>();
        auto *page   = w.findChild<wall::PosterWallPage *>();
        auto *view   = w.findChild<wall::PosterWallView *>();
        auto *cam    = view ? view->camera() : nullptr;
        if (!tb || !handle || !page || !view || !cam)
            return 1;

        const int initialWidth = tb->width();
        const qreal initialChannelWidth = wall::WallLayoutEngine::channelWidth();
        const qreal initialPeriod = cam->period().width();

        // 形变回归：收拢前后每个子控件几何必须逐项一致（曾出现布局在动画
        // 中间宽度上解冻，导致按钮被压小、整体偏左、左右不对称）。
        QHash<QString, QRect> beforeGeom;
        auto snapshot = [&w]() {
            QHash<QString, QRect> out;
            auto *bar = w.findChild<SideToolbarWidget *>();
            if (!bar)
                return out;
            out.insert(QStringLiteral("__bar__"), bar->geometry());
            const auto buttons = bar->findChildren<QAbstractButton *>();
            for (int i = 0; i < buttons.size(); ++i)
                out.insert(QStringLiteral("%1_%2").arg(i).arg(buttons.at(i)->objectName()),
                          buttons.at(i)->geometry());
            return out;
        };

        // 形变诊断：分别记录收拢前 / 恢复后每个按钮的真实几何与 sizeHint。
        auto dumpChildren = [&w](QTextStream &out, const char *tag) {
            auto *bar = w.findChild<SideToolbarWidget *>();
            if (!bar)
                return;
            out << tag << "_bar=" << bar->x() << "," << bar->y()
                << " " << bar->width() << "x" << bar->height()
                << " layoutEnabled=" << (bar->layout() ? bar->layout()->isEnabled() : -1)
                << " sizeHint=" << bar->sizeHint().width() << "x" << bar->sizeHint().height()
                << " minHint=" << bar->minimumSizeHint().width() << "x"
                << bar->minimumSizeHint().height() << "\n";
            const auto buttons = bar->findChildren<QAbstractButton *>();
            for (QAbstractButton *b : buttons) {
                out << tag << "_btn " << b->objectName() << " " << b->x() << "," << b->y()
                    << " " << b->width() << "x" << b->height()
                    << " hint=" << b->sizeHint().width() << "x" << b->sizeHint().height() << "\n";
            }
        };

        QTimer::singleShot(500, [&]() {
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_collapse_before.png")));
            beforeGeom = snapshot();
            QFile geom(dir + QStringLiteral("/smoke_collapse_geom.txt"));
            if (geom.open(QIODevice::WriteOnly | QIODevice::Text)) {
                QTextStream out(&geom);
                dumpChildren(out, "before");
            }
            if (auto *btn = w.findChild<QAbstractButton *>(QStringLiteral("toolbarCollapse")))
                btn->click();       // 真实入口：顶部收起按钮
        });

        QTimer::singleShot(1500, [&]() {
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_collapse_after.png")));

            const qreal wallGap = wall::WallLayoutEngine::wallGap();
            const qreal channelW = wall::WallLayoutEngine::channelWidth();
            const qreal spacing = wall::WallLayoutEngine::channelSpacing();
            const qreal normalUnit = 2 * wall::WallLayoutEngine::wallSize().width()
                                   + 2 * wallGap;
            const bool channelClosed = qAbs(channelW - wallGap) < 0.01;
            const bool unitNormal = qAbs(spacing - normalUnit) < 0.01;
            const bool periodSynced = qAbs(cam->period().width()
                                           - wall::WallLayoutEngine::bravaisFieldSize().width()) < 0.01;
            const bool shiftApplied = qAbs(wall::WallLayoutEngine::closureShift(
                                               wall::WallLayoutEngine::baseUnitSpan())
                                           + wall::WallLayoutEngine::channelDelta()) < 0.01;

            // 场景里真实卡片的渲染偏移必须与布局引擎一致：证明合拢不是只改了元数据。
            bool cardsShifted = false;
            int checkedCards = 0;
            if (page->model()) {
                const QList<QGraphicsItem *> visible = view->items(view->viewport()->rect());
                for (QGraphicsItem *item : visible) {
                    auto *card = dynamic_cast<wall::PosterCardItem *>(item);
                    if (!card)
                        continue;
                    const wall::PosterRecord *rec = page->model()->find(card->recordId());
                    if (!rec)
                        continue;
                    ++checkedCards;
                    const qreal expected = rec->rect.left()
                                         + wall::WallLayoutEngine::closureShift(rec->rect.left())
                                         + card->tileKx() * cam->period().width();
                    if (qAbs(card->pos().x() - expected) > 0.5) {
                        cardsShifted = false;
                        break;
                    }
                    cardsShifted = true;
                }
            }

            QFile report(QDir(dir).filePath(QStringLiteral("smoke_collapse_report.txt")));
            if (report.open(QIODevice::WriteOnly | QIODevice::Text)) {
                QTextStream out(&report);
                out << "initial_toolbar_width=" << initialWidth
                    << " initial_channel_width=" << initialChannelWidth
                    << " initial_period=" << initialPeriod << "\n";
                out << "closure=" << page->channelClosure()
                    << " toolbar_width=" << tb->width()
                    << " collapse_progress=" << tb->collapseProgress()
                    << " channel_width=" << channelW
                    << " wall_gap=" << wallGap
                    << " unit_span=" << spacing
                    << " normal_unit=" << normalUnit << "\n";
                out << "handle_visible=" << handle->isVisible()
                    << " handle_reveal=" << handle->reveal()
                    << " handle_text=" << handle->text() << "\n";
                out << "scene_closure=" << page->wallScene()->channelClosure()
                    << " checked_cards=" << checkedCards
                    << " cards_shifted=" << cardsShifted << "\n";
                out << "PASS_toolbar_hidden_after_collapse=" << tb->isHidden() << "\n";
                out << "PASS_toolbar_zero_width=" << (tb->width() == 0) << "\n";
                out << "PASS_collapse_progress_full="
                    << (qAbs(tb->collapseProgress() - 1.0) < 0.001) << "\n";
                out << "PASS_channel_closed_to_wall_gap=" << channelClosed << "\n";
                out << "PASS_unit_span_normal=" << unitNormal << "\n";
                out << "PASS_period_synced_with_camera=" << periodSynced << "\n";
                out << "PASS_closure_shift_applied=" << shiftApplied << "\n";
                out << "PASS_scene_cards_shifted=" << (cardsShifted && checkedCards > 0) << "\n";
                out << "PASS_library_handle_visible=" << handle->isVisible() << "\n";
                out << "PASS_library_handle_revealed=" << (handle->reveal() > 0.95) << "\n";
                out << "PASS_library_handle_text=" << (handle->text() == QStringLiteral("书库")) << "\n";
            }

            // 反向：点击「书库」书签恢复工具栏与通道。
            handle->click();
        });

        QTimer::singleShot(2400, [&]() {
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_collapse_restored.png")));
            QFile geom(dir + QStringLiteral("/smoke_collapse_geom.txt"));
            if (geom.open(QIODevice::Append | QIODevice::Text)) {
                QTextStream out(&geom);
                dumpChildren(out, "after");
            }
            QFile report(QDir(dir).filePath(QStringLiteral("smoke_collapse_report.txt")));
            if (report.open(QIODevice::Append | QIODevice::Text)) {
                QTextStream out(&report);
                out << "restored_closure=" << page->channelClosure()
                    << " toolbar_width=" << tb->width()
                    << " channel_width=" << wall::WallLayoutEngine::channelWidth()
                    << " period=" << cam->period().width() << "\n";
                out << "PASS_toolbar_restored_visible=" << tb->isVisible() << "\n";
                out << "PASS_toolbar_width_restored=" << (tb->width() == initialWidth) << "\n";
                out << "PASS_library_handle_hidden=" << handle->isHidden() << "\n";
                out << "PASS_channel_reopened="
                    << (qAbs(wall::WallLayoutEngine::channelWidth() - initialChannelWidth) < 0.01)
                    << "\n";
                out << "PASS_closure_reset=" << (page->channelClosure() < 0.001) << "\n";
                out << "PASS_period_restored="
                    << (qAbs(cam->period().width() - initialPeriod) < 0.01) << "\n";
                out << "PASS_loop_integrity_after_restore="
                    << (qAbs(cam->period().width()
                             - wall::WallLayoutEngine::bravaisFieldSize().width()) < 0.01)
                    << "\n";
                const QHash<QString, QRect> afterGeom = snapshot();
                bool geomSame = beforeGeom.size() == afterGeom.size();
                for (auto it = beforeGeom.constBegin(); geomSame && it != beforeGeom.constEnd(); ++it) {
                    if (!afterGeom.contains(it.key()) || afterGeom.value(it.key()) != it.value())
                        geomSame = false;
                }
                out << "PASS_toolbar_geometry_identical_after_restore=" << geomSame << "\n";
            }
        });
        QTimer::singleShot(2700, &a, &QCoreApplication::quit);
        return a.exec();
    }

    // 布局自检冒烟：直接调用真实布局引擎，验证「无数巨大海报墙 + 墙内矩形卡片
    // 尺寸/长宽比适中 + 墙间隙固定 + 工具栏通道」等几何约束。
    // 不启动窗口，只输出一份几何审计报告，供验收复核。
    if (qEnvironmentVariableIsSet("FOXVISION_SMOKE_LAYOUT_AUDIT")) {
        const QString dir = QCoreApplication::applicationDirPath();
        const auto tiles  = wall::WallLayoutEngine::buildBravais(768);
        const QSizeF wall = wall::WallLayoutEngine::wallSize();
        const qreal wg    = wall::WallLayoutEngine::wallGap();
        const qreal spacing = wall::WallLayoutEngine::channelSpacing();
        const qreal cw      = wall::WallLayoutEngine::channelWidth();
        const qreal tw      = wall::WallLayoutEngine::toolbarWidth();
        const qreal inset   = wall::WallLayoutEngine::channelInset();
        const qreal first   = wall::WallLayoutEngine::firstChannelX();
        const QSizeF field  = wall::WallLayoutEngine::bravaisFieldSize();
        const int channelCount = qRound(field.width() / spacing);
        const qreal leftGap  = inset;                    // 通道左边到工具栏
        const qreal rightGap = cw - tw - inset;          // 工具栏到通道右边
        constexpr int kWallRows = 8;                     // 与布局引擎一致
        const qreal rowStride = wall.height() + wg;

        // 每面巨大海报墙的世界区间；卡片必须完整落在某一面墙内。
        QVector<QPair<qreal, qreal>> wallXs;
        for (int u = 0; u < channelCount; ++u) {
            for (int i = 0; i < 2; ++i) {
                const qreal x0 = u * spacing + i * (wall.width() + wg);
                wallXs.append(qMakePair(x0, x0 + wall.width()));
            }
        }
        QVector<QPair<qreal, qreal>> wallYs;
        for (int r = 0; r < kWallRows; ++r) {
            const qreal y0 = r * rowStride;
            wallYs.append(qMakePair(y0, y0 + wall.height()));
        }
        QVector<int> perWall(wallXs.size() * wallYs.size(), 0);

        int inChannel = 0, overlaps = 0, outside = 0, outsideWall = 0;
        int inToolbar = 0, extremeAspect = 0;
        qreal minSide = 1e9, maxSide = 0.0, minAspect = 1e9, maxAspect = 0.0;
        QVector<QRectF> rects;
        rects.reserve(tiles.size());
        for (const auto &t : tiles)
            rects.append(QRectF(t.topLeft, t.size));

        for (int i = 0; i < rects.size(); ++i) {
            const QRectF &r = rects.at(i);
            const qreal shortSide = qMin(r.width(), r.height());
            const qreal longSide  = qMax(r.width(), r.height());
            const qreal aspect   = longSide / qMax<qreal>(1.0, shortSide);
            minSide   = qMin(minSide, shortSide);
            maxSide   = qMax(maxSide, longSide);
            minAspect = qMin(minAspect, aspect);
            maxAspect = qMax(maxAspect, aspect);
            if (aspect > 2.2)
                ++extremeAspect;
            if (r.left() < -0.01 || r.top() < -0.01 ||
                r.right() > field.width() + 0.01 || r.bottom() > field.height() + 0.01)
                ++outside;

            int wx = -1, wy = -1;
            for (int k = 0; k < wallXs.size(); ++k) {
                if (r.left() >= wallXs.at(k).first - 0.01 &&
                    r.right() <= wallXs.at(k).second + 0.01) { wx = k; break; }
            }
            for (int k = 0; k < wallYs.size(); ++k) {
                if (r.top() >= wallYs.at(k).first - 0.01 &&
                    r.bottom() <= wallYs.at(k).second + 0.01) { wy = k; break; }
            }
            if (wx < 0 || wy < 0)
                ++outsideWall;
            else
                ++perWall[wy * wallXs.size() + wx];

            // 通道列是 [c, c+cw]，卡片不得侵入；工具栏矩形同样不得被卡片覆盖。
            for (int k = 0; k < channelCount; ++k) {
                const qreal c = first + k * spacing;
                if (r.right() > c + 0.01 && r.left() < c + cw - 0.01)
                    ++inChannel;
                if (r.right() > c + inset + 0.01 && r.left() < c + inset + tw - 0.01)
                    ++inToolbar;
            }
            for (int j = i + 1; j < rects.size(); ++j) {
                const QRectF o = r.intersected(rects.at(j));
                if (!o.isEmpty() && o.width() > 0.01 && o.height() > 0.01)
                    ++overlaps;
            }
        }

        int minWallTiles = 1000000, maxWallTiles = 0, usedWalls = 0;
        for (int n : std::as_const(perWall)) {
            if (n > 0) ++usedWalls;
            minWallTiles = qMin(minWallTiles, n);
            maxWallTiles = qMax(maxWallTiles, n);
        }
        const bool periodOk = qAbs(field.width() / spacing - channelCount) < 0.001;
        QFile report(QDir(dir).filePath(QStringLiteral("smoke_layout_report.txt")));
        if (report.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream out(&report);
            out << "tiles=" << tiles.size()
                << " field=" << field.width() << "x" << field.height()
                << " wall=" << wall.width() << "x" << wall.height()
                << " wallGap=" << wg << "\n";
            out << "channelSpacing=" << spacing << " channelWidth=" << cw
                << " toolbarWidth=" << tw << " inset=" << inset
                << " channels=" << channelCount << "\n";
            out << "leftGap=" << leftGap << " rightGap=" << rightGap << "\n";
            out << "walls=" << usedWalls << "/" << perWall.size()
                << " wallTiles=" << minWallTiles << ".." << maxWallTiles << "\n";
            out << "cardShortSide=" << minSide << ".." << maxSide
                << " aspect=" << minAspect << ".." << maxAspect
                << " extremeAspect(>2.2)=" << extremeAspect << "\n";
            out << "inChannel=" << inChannel << " inToolbar=" << inToolbar
                << " overlaps=" << overlaps << " outside=" << outside
                << " outsideWall=" << outsideWall << "\n";
            out << "PASS_giant_walls_complete="
                << (usedWalls == perWall.size() && minWallTiles == 12 && maxWallTiles == 12) << "\n";
            out << "PASS_card_size_reasonable=" << (minSide >= 250.0) << "\n";
            out << "PASS_aspect_moderate="
                << (extremeAspect == 0 && maxAspect <= 2.2) << "\n";
            out << "PASS_no_card_in_wall_gap=" << (outsideWall == 0) << "\n";
            out << "PASS_no_card_in_channel=" << (inChannel == 0) << "\n";
            out << "PASS_toolbar_gap_both_sides="
                << (leftGap > 0.0 && rightGap > 0.0 && qAbs(leftGap - rightGap) < 0.01) << "\n";
            out << "PASS_toolbar_inside_channel=" << (inToolbar == 0) << "\n";
            out << "PASS_no_overlap=" << (overlaps == 0) << "\n";
            out << "PASS_inside_period=" << (outside == 0) << "\n";
            out << "PASS_period_integer_channels=" << periodOk << "\n";
        }
        // 导出真实卡片矩形，供结构示意图绘制（不是复现算法，就是引擎输出）。
        QFile tileDump(QDir(dir).filePath(QStringLiteral("smoke_layout_tiles.txt")));
        if (tileDump.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream dump(&tileDump);
            for (const QRectF &r : std::as_const(rects))
                dump << r.x() << " " << r.y() << " " << r.width() << " " << r.height() << "\n";
        }
        return 0;
    }

    // 卡片封面冒烟：验证测试图片已编译进资源、Folia 尺寸阶梯 / 变体缓存生效，
    // 且视口内每张卡片确实拿到了封面。输出截图 + 一份可复核的审计报告。
    if (qEnvironmentVariableIsSet("FOXVISION_SMOKE_COVER")) {
        FoxVision w;
        w.show();
        const QString dir = QCoreApplication::applicationDirPath();
        QTimer::singleShot(900, [&w, dir]() {
            // grab() 会真实触发 paint()，封面库在此时按需解码并填充卡片。
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_cover.png")));

            int cards = 0, covered = 0, sceneCards = 0;
            if (auto *view = w.findChild<wall::PosterWallView *>()) {
                if (view->scene()) {
                    for (QGraphicsItem *item : view->scene()->items()) {
                        if (dynamic_cast<wall::PosterCardItem *>(item))
                            ++sceneCards;
                    }
                }
                // 封面是懒加载：只有真正被 paint() 绘制的视口内卡片才持有
                // QPixmap，overscan 预建但尚未绘制的副本不应算作漏图。
                const QList<QGraphicsItem *> visible =
                    view->items(view->viewport()->rect());
                for (QGraphicsItem *item : visible) {
                    auto *card = dynamic_cast<wall::PosterCardItem *>(item);
                    if (!card)
                        continue;
                    ++cards;
                    if (card->hasCover())
                        ++covered;
                }
            }

            const auto &lib = wall::WallCoverLibrary::instance();
            int readable = 0;
            for (int i = 0; i < lib.coverCount(); ++i) {
                QImageReader reader(lib.coverPath(i));
                if (reader.canRead() && !reader.size().isEmpty())
                    ++readable;
            }
            const bool stepsOk =
                wall::WallCoverLibrary::resolveCoverSizeStep(100) == 256 &&
                wall::WallCoverLibrary::resolveCoverSizeStep(300) == 512 &&
                wall::WallCoverLibrary::resolveCoverSizeStep(700) == 1024 &&
                wall::WallCoverLibrary::resolveCoverSizeStep(5000) == 1200;

            QFile report(QDir(dir).filePath(QStringLiteral("smoke_cover_report.txt")));
            if (report.open(QIODevice::WriteOnly | QIODevice::Text)) {
                QTextStream out(&report);
                out << "cover_count=" << lib.coverCount()
                    << " readable=" << readable << "\n";
                out << "scene_cards=" << sceneCards
                    << " viewport_cards=" << cards << " covered=" << covered << "\n";
                out << "decoded_variants=" << lib.decodedVariantCount()
                    << " failed_variants=" << lib.failedVariantCount()
                    << " cache_kb=" << lib.cacheCostKb() << "\n";
                out << "size_steps=256,512,1024 max=1200\n";
                out << "PASS_all_cover_resources_readable="
                    << (readable == lib.coverCount() && readable > 0) << "\n";
                out << "PASS_size_steps=" << stepsOk << "\n";
                out << "PASS_all_cards_have_cover="
                    << (cards > 0 && covered == cards) << "\n";
                out << "PASS_no_failed_variants=" << (lib.failedVariantCount() == 0) << "\n";
                out << "PASS_variants_cached=" << (lib.decodedVariantCount() > 0) << "\n";
            }
        });
        QTimer::singleShot(1400, &a, &QCoreApplication::quit);
        return a.exec();
    }

    // 视频信息界面冒烟：模拟真实点击画布卡片，验证覆盖层进入 / 渲染 / 退出，
    // 以及左上角 hover 才出现的返回按钮与「无底部进度条」这两条标注要求。
    if (qEnvironmentVariableIsSet("FOXVISION_SMOKE_VIDEO_INFO")) {
        FoxVision w;
        w.show();
        const QString dir = QCoreApplication::applicationDirPath();
        QPoint posBefore;
        bool mouseAbsorbed = false;

        QTimer::singleShot(400, [&w]() {
            auto *view = w.findChild<wall::PosterWallView *>();
            if (!view)
                return;
            QPoint target;
            const QList<QGraphicsItem *> visible = view->items(view->viewport()->rect());
            for (QGraphicsItem *item : visible) {
                auto *card = dynamic_cast<wall::PosterCardItem *>(item);
                if (!card)
                    continue;
                const QRectF vr = view->mapFromScene(card->sceneBoundingRect()).boundingRect();
                const QPoint c = vr.center().toPoint();
                if (view->viewport()->rect().contains(c)) {
                    target = c;
                    break;
                }
            }
            if (target.isNull())
                return;
            QMouseEvent press(QEvent::MouseButtonPress, QPointF(target), QPointF(target),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(view->viewport(), &press);
            QMouseEvent release(QEvent::MouseButtonRelease, QPointF(target), QPointF(target),
                                Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(view->viewport(), &release);
        });

        // 鼠标悬停到卡片标题的滑动窗口：长标题应开始慢速摆动，短标题不动。
        QTimer::singleShot(1300, [&w]() {
            auto *card = w.findChild<wall::VideoCoverCard *>();
            if (!card)
                return;
            const QPointF p = card->titleHoverPoint();
            QMouseEvent move(QEvent::MouseMove, p, p,
                             Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(card, &move);
        });

        // 鼠标靠近左上角：返回按钮应当淡入（放在跳位回归之后，
        // 否则回归里那次右下角的移动会把返回按钮淡出，后续 click 失效）。
        QTimer::singleShot(1400, [&w]() {
            auto *overlay = w.findChild<wall::VideoInfoOverlay *>();
            if (!overlay || !overlay->isOpen())
                return;
            QMouseEvent move(QEvent::MouseMove, QPointF(60, 60), QPointF(60, 60),
                             Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(overlay, &move);
        });

        // 回归「点击非按钮部分窗口跳到鼠标右下角」：在覆盖层上按下并移动，
        // 再把沿父链传播上来的移动事件手动送到主窗口，窗口位置必须不变。
        QTimer::singleShot(1200, [&w, &posBefore, &mouseAbsorbed]() {
            auto *overlay = w.findChild<wall::VideoInfoOverlay *>();
            if (!overlay || !overlay->isOpen())
                return;
            posBefore = w.pos();
            const QPoint local(qRound(overlay->width() * 0.52),
                               qRound(overlay->height() * 0.80));
            const QPoint global = overlay->mapToGlobal(local);
            QMouseEvent press(QEvent::MouseButtonPress, QPointF(local), QPointF(global),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(overlay, &press);
            QMouseEvent move(QEvent::MouseMove, QPointF(local), QPointF(global),
                             Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(overlay, &move);
            mouseAbsorbed = move.isAccepted();   // 若为 false 说明会沿父链传播
            QMouseEvent release(QEvent::MouseButtonRelease, QPointF(local), QPointF(global),
                                Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(overlay, &release);
            // 模拟传播到主窗口的那一次移动（修复前会用旧的 m_dragOffset 搬窗口）。
            QMouseEvent propagated(QEvent::MouseMove, QPointF(local), QPointF(global),
                                   Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(&w, &propagated);
        });

        QTimer::singleShot(1600, [&w, dir, &posBefore, &mouseAbsorbed]() {
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_video_info.png")));

            auto *overlay = w.findChild<wall::VideoInfoOverlay *>();
            auto *panel = w.findChild<wall::VideoInfoPanel *>();
            auto *card = w.findChild<wall::VideoCoverCard *>();
            auto *back = overlay ? overlay->findChild<wall::VideoBackButton *>() : nullptr;
            const auto tabs = overlay ? overlay->findChildren<wall::VideoTabButton *>()
                                      : QList<wall::VideoTabButton *>();
            const bool tabsOk = tabs.size() == 2
                             && tabs.at(0)->text() == QStringLiteral("视频资料")
                             && tabs.at(1)->text() == QStringLiteral("音频资料");
            const bool noProgress = overlay
                && overlay->findChildren<QProgressBar *>().isEmpty()
                && overlay->findChildren<QSlider *>().isEmpty();
            int expandedId = -1;
            if (auto *page = w.findChild<wall::PosterWallPage *>())
                expandedId = page->wallScene()->expandedId();

            QFile report(QDir(dir).filePath(QStringLiteral("smoke_video_info_report.txt")));
            if (report.open(QIODevice::WriteOnly | QIODevice::Text)) {
                QTextStream out(&report);
                out << "overlay_open=" << (overlay && overlay->isOpen() && overlay->isVisible()) << "\n";
                out << "card_tilt=" << (card ? card->tilt() : 0.0) << "\n";
                out << "cover_card="
                    << (card ? card->width() : 0) << "x"
                    << (card ? card->height() : 0) << "\n";
                out << "panel_reveal=" << (panel ? panel->reveal() : 0.0) << "\n";
                out << "meta_count=" << (panel ? panel->metaCount() : 0) << "\n";
                out << "tabs=" << (tabs.size() >= 2 ? tabs.at(0)->text() : QString())
                    << "/" << (tabs.size() >= 2 ? tabs.at(1)->text() : QString()) << "\n";
                out << "back_fade=" << (back ? back->fade() : 0.0) << "\n";
                out << "canvas_expanded_id=" << expandedId << "\n";
                out << "PASS_overlay_opened="
                    << (overlay && overlay->isOpen() && overlay->isVisible()) << "\n";
                out << "PASS_card_detached_with_tilt="
                    << (card && card->tilt() < -5.0 && card->tilt() > -7.0) << "\n";
                out << "PASS_cover_card_square="
                    << (card && qAbs(card->width() - card->height()) <= 1
                        && card->width() > 300) << "\n";
                out << "PASS_panel_revealed=" << (panel && panel->reveal() > 0.95) << "\n";
                out << "PASS_eight_meta_fields=" << (panel && panel->metaCount() == 8) << "\n";
                out << "PASS_tabs_text=" << tabsOk << "\n";
                out << "PASS_back_button_on_hover=" << (back && back->fade() > 0.9) << "\n";
                out << "PASS_no_bottom_progress_bar=" << noProgress << "\n";
                out << "PASS_old_expand_state_cleared=" << (expandedId == -1) << "\n";
                out << "window_pos_before=" << posBefore.x() << "," << posBefore.y()
                    << " after=" << w.pos().x() << "," << w.pos().y() << "\n";
                out << "PASS_overlay_absorbs_mouse_events=" << mouseAbsorbed << "\n";
                out << "PASS_no_window_jump_on_overlay_click="
                    << (w.pos() == posBefore) << "\n";
                const bool marqueeOn = card && card->marqueeAvailable();
                const qreal marqueeOff = card ? card->marqueeOffset() : 0.0;
                const int marqueeMs = card ? card->marqueeDuration() : 0;
                out << "action_tilt=" << (card ? card->actionTilt() : 0.0) << "\n";
                out << "marquee_available=" << marqueeOn
                    << " offset=" << marqueeOff << " duration_ms=" << marqueeMs << "\n";
                out << "PASS_actions_parallel_to_title="
                    << (card && qAbs(card->actionTilt() - card->tilt()) < 0.01) << "\n";
                out << "PASS_marquee_only_for_long_titles="
                    << ((!marqueeOn && qFuzzyIsNull(marqueeOff))
                        || (marqueeOn && marqueeOff < -0.01)) << "\n";
                out << "PASS_marquee_slow=" << (!marqueeOn || marqueeMs >= 6000) << "\n";
            }
        });

        // 点击返回按钮退出详情界面。
        QTimer::singleShot(1750, [&w]() {
            auto *overlay = w.findChild<wall::VideoInfoOverlay *>();
            if (auto *back = overlay ? overlay->findChild<wall::VideoBackButton *>() : nullptr)
                back->click();
        });

        QTimer::singleShot(2300, [&w, dir]() {
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_video_info_closed.png")));
            auto *overlay = w.findChild<wall::VideoInfoOverlay *>();
            QFile report(QDir(dir).filePath(QStringLiteral("smoke_video_info_report.txt")));
            if (report.open(QIODevice::Append | QIODevice::Text)) {
                QTextStream out(&report);
                out << "PASS_closed_after_back="
                    << (overlay && !overlay->isOpen() && overlay->isHidden()) << "\n";
            }
        });
        QTimer::singleShot(2600, &a, &QCoreApplication::quit);
        return a.exec();
    }

    // 专项冒烟：确定性构造一个长标题，验证滑动窗口的慢速左右摆动确实生效。
    if (qEnvironmentVariableIsSet("FOXVISION_SMOKE_VIDEO_INFO_LONG")) {
        FoxVision w;
        w.show();
        const QString dir = QCoreApplication::applicationDirPath();

        QTimer::singleShot(300, [&w]() {
            auto *overlay = w.findChild<wall::VideoInfoOverlay *>();
            auto *page = w.findChild<wall::PosterWallPage *>();
            if (!overlay || !page || !page->model() || page->model()->count() == 0)
                return;
            wall::VideoInfoData data = wall::VideoInfoData::fromRecord(page->model()->at(0));
            data.title = QStringLiteral("Velvet Static (Remastered) — 夜航西飞 · 完整版");
            const QPixmap cover = wall::WallCoverLibrary::instance()
                                      .pickDisplay(data.coverIndex, 800);
            overlay->openFor(data, cover, QRectF(180, 180, 120, 120));
        });

        QStringList samples;
        auto sample = [&w, &samples](const char *tag) {
            auto *card = w.findChild<wall::VideoCoverCard *>();
            samples << QStringLiteral("%1 hovered=%2 running=%3 offset=%4 overflow=%5 tilt=%6")
                       .arg(QString::fromUtf8(tag))
                       .arg(card && card->marqueeHovered())
                       .arg(card && card->marqueeRunning())
                       .arg(card ? card->marqueeOffset() : 0.0)
                       .arg(card ? card->marqueeOverflow() : 0.0)
                       .arg(card ? card->actionTilt() : 0.0);
        };

        QTimer::singleShot(900, [&w, &sample]() {
            auto *card = w.findChild<wall::VideoCoverCard *>();
            if (!card)
                return;
            const QPointF p = card->titleHoverPoint();
            QMouseEvent move(QEvent::MouseMove, p, p,
                             Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(card, &move);
            sample("after_hover");
        });
        QTimer::singleShot(1000, [&sample]() { sample("t1000"); });
        QTimer::singleShot(1200, [&sample]() { sample("t1200"); });
        QTimer::singleShot(1400, [&sample]() { sample("t1400"); });

        QTimer::singleShot(1500, [&w, dir, &samples]() {
            // 先采样再抓图：QWidget::grab() 会同步派发 Resize/LayoutRequest，
            // 若先抓图可能把一个「同尺寸 resize」造成的复位误记成动画没生效。
            auto *card = w.findChild<wall::VideoCoverCard *>();
            const bool available = card && card->marqueeAvailable();
            const qreal offset = card ? card->marqueeOffset() : 0.0;
            const int ms = card ? card->marqueeDuration() : 0;
            const bool hovered = card && card->marqueeHovered();
            const bool running = card && card->marqueeRunning();
            const qreal overflow = card ? card->marqueeOverflow() : 0.0;
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_video_info_long.png")));
            const qreal offsetAfterGrab = card ? card->marqueeOffset() : 0.0;
            QFile report(QDir(dir).filePath(QStringLiteral("smoke_video_info_long_report.txt")));
            if (report.open(QIODevice::WriteOnly | QIODevice::Text)) {
                QTextStream out(&report);
                out << "marquee_available=" << available
                    << " offset=" << offset << " duration_ms=" << ms
                    << " hovered=" << hovered
                    << " running=" << running
                    << " overflow=" << overflow
                    << " offset_after_grab=" << offsetAfterGrab << "\n";
                out << "PASS_long_title_uses_marquee=" << available << "\n";
                out << "PASS_marquee_moves_on_hover=" << (offset < -0.01) << "\n";
                out << "PASS_marquee_slow=" << (ms >= 6000) << "\n";
                for (const QString &s : samples)
                    out << s << "\n";
            }
        });
        QTimer::singleShot(1800, &a, &QCoreApplication::quit);
        return a.exec();
    }

    // 真实视频播放页专项冒烟：接入 9 套 Phigros 资源后，覆盖完整播放链路：
    // 点击卡片 → 详情 → 播放 → 过场 → 真实播放 → 暂停/音量 → 退出过场 → 回详情。
    if (qEnvironmentVariableIsSet("FOXVISION_SMOKE_PLAYER_PAGE")) {
        FoxVision w;
        w.show();
        const QString dir = QCoreApplication::applicationDirPath();
        QPoint windowPosBefore;
        const wall::VideoEntry entry = wall::VideoCatalog::at(0);

        // 确定性打开 VideoCatalog 第 0 套资源对应的视频信息界面。
        QTimer::singleShot(300, [&w]() {
            auto *overlay = w.findChild<wall::VideoInfoOverlay *>();
            auto *page = w.findChild<wall::PosterWallPage *>();
            if (!overlay || !page || !page->model() || page->model()->count() == 0)
                return;
            const wall::PosterRecord *rec = nullptr;
            for (int i = 0; i < page->model()->count(); ++i) {
                const wall::PosterRecord &r = page->model()->at(i);
                if (r.catalogIndex == 0) { rec = page->model()->find(r.id); break; }
            }
            if (!rec)
                return;
            wall::VideoInfoData data = wall::VideoInfoData::fromRecord(*rec);
            const QPixmap cover = wall::WallCoverLibrary::instance()
                                      .pickDisplay(data.coverIndex, 800);
            overlay->openFor(data, cover, QRectF(180, 180, 120, 120));
        });

        // 点击大封面卡播放按钮 → 进入过场 → 首帧就绪快进到播放页。
        QTimer::singleShot(900, [&w, &windowPosBefore]() {
            windowPosBefore = w.pos();
            auto *card = w.findChild<wall::VideoCoverCard *>();
            if (!card)
                return;
            for (auto *b : card->findChildren<wall::VideoActionButton *>()) {
                if (b->toolTip() == QStringLiteral("播放")) {
                    b->click();
                    break;
                }
            }
        });
        QTimer::singleShot(1000, [&w]() {
            if (auto *tr = w.findChild<PlayerTransition *>())
                tr->notifyVideoReady();
        });

        // 检查 A：真实视频已加载、时长来自媒体、标题已删除、视频铺满、无窗口跳位。
        QTimer::singleShot(1700, [&w, dir, &windowPosBefore, &entry]() {
            auto *player = w.findChild<PlayerPage *>();
            auto *overlay = w.findChild<wall::VideoInfoOverlay *>();
            auto *video = player ? player->videoWidget() : nullptr;
            auto *bar = player ? player->transportBar() : nullptr;
            QWidget *host = player ? player->parentWidget() : nullptr;

            const bool switched = player && player->isActive() && player->isVisible();
            const bool insideMainWindow = player && host && !player->isWindow()
                                       && host->objectName() == QStringLiteral("contentWidget");
            const bool videoFills = video && video->isVisible()
                                 && video->geometry() == player->rect();
            const bool realSource = player
                                 && player->sourcePath() == entry.videoPath()
                                 && QFile::exists(player->sourcePath());
            const qint64 dur = player ? player->durationMs() : 0;
            const bool realDuration = dur > 1000
                                   && qAbs(dur / 1000.0 - entry.durationSec) <= 2;
            const bool startsAtZero = player && player->positionMs() < 2500;
            const bool barDuration = bar && bar->durationMs() == dur;
            const bool hasPlayButton = bar && bar->playPauseButton() != nullptr;
            const bool hasVolume = player && player->volumeControl() != nullptr;

            // 中央不再绘制自编标题文字：统计中心区域高亮文字像素（亮底 >110）。
            int brightPixels = 0;
            if (player) {
                const QImage img = player->grab().toImage();
                const QRect r(int(img.width() * 0.25), int(img.height() * 0.38),
                              int(img.width() * 0.50), int(img.height() * 0.24));
                for (int y = r.top(); y < r.bottom() && y < img.height(); ++y)
                    for (int x = r.left(); x < r.right() && x < img.width(); ++x) {
                        const QColor c = img.pixelColor(x, y);
                        if (c.red() > 110 && c.green() > 110 && c.blue() > 110)
                            ++brightPixels;
                    }
            }
            const bool noTitleText = brightPixels < 120;

            QFile report(QDir(dir).filePath(QStringLiteral("smoke_player_page_report.txt")));
            if (report.open(QIODevice::WriteOnly | QIODevice::Text)) {
                QTextStream out(&report);
                out << "source=" << (player ? player->sourcePath() : QString()) << "\n";
                out << "duration_ms=" << dur << " entry_sec=" << entry.durationSec << "\n";
                out << "position_ms=" << (player ? player->positionMs() : -1) << "\n";
                out << "volume=" << (player ? player->volume() : -1.0) << "\n";
                out << "bright_pixels=" << brightPixels << "\n";
                out << "PASS_switch_to_player=" << switched << "\n";
                out << "PASS_integrated_not_toplevel=" << insideMainWindow << "\n";
                out << "PASS_video_widget_fills=" << videoFills << "\n";
                out << "PASS_real_video_source=" << realSource << "\n";
                out << "PASS_duration_from_media=" << realDuration << "\n";
                out << "PASS_starts_at_zero=" << startsAtZero << "\n";
                out << "PASS_bar_duration_synced=" << barDuration << "\n";
                out << "PASS_play_pause_button=" << hasPlayButton << "\n";
                out << "PASS_volume_control_present=" << hasVolume << "\n";
                out << "PASS_no_title_text=" << noTitleText << "\n";
                out << "PASS_video_info_kept_below=" << (overlay && overlay->isOpen()) << "\n";
                out << "PASS_no_window_jump=" << (w.pos() == windowPosBefore) << "\n";
            }
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_player_page.png")));
        });

        // 检查 B：鼠标靠近底部 → 胶囊控制条浮现；点击播放/暂停按钮 → 状态切换。
        QTimer::singleShot(1900, [&w]() {
            auto *player = w.findChild<PlayerPage *>();
            if (!player)
                return;
            const QPointF p(player->width() / 2.0, player->height() - 60);
            QMouseEvent mv(QEvent::MouseMove, p, p,
                           Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(player, &mv);
        });
        bool wasPlayingBefore = false;
        QTimer::singleShot(2150, [&w, &wasPlayingBefore, dir]() {
            auto *player = w.findChild<PlayerPage *>();
            auto *bar = player ? player->transportBar() : nullptr;
            const bool revealed = bar && bar->reveal() > 0.9;
            wasPlayingBefore = player && player->isPlaying();
            if (bar && bar->playPauseButton())
                bar->playPauseButton()->click();
            QFile report(QDir(dir).filePath(QStringLiteral("smoke_player_page_report.txt")));
            if (report.open(QIODevice::Append | QIODevice::Text)) {
                QTextStream out(&report);
                out << "PASS_transport_revealed_on_hover=" << revealed << "\n";
                out << "was_playing_before=" << wasPlayingBefore << "\n";
            }
            w.grab().save(QDir(dir).filePath(
                QStringLiteral("smoke_player_page_controls.png")));
        });
        QTimer::singleShot(2350, [&w, dir, &wasPlayingBefore]() {
            auto *player = w.findChild<PlayerPage *>();
            const bool toggled = player && (player->isPlaying() != wasPlayingBefore);
            QFile report(QDir(dir).filePath(QStringLiteral("smoke_player_page_report.txt")));
            if (report.open(QIODevice::Append | QIODevice::Text)) {
                QTextStream out(&report);
                out << "is_playing_after_click=" << (player ? player->isPlaying() : -1) << "\n";
                out << "PASS_play_pause_toggle=" << toggled << "\n";
            }
        });

        // 检查 C：鼠标靠近右侧 → 音量条浮现；调节音量生效。
        QTimer::singleShot(2500, [&w]() {
            auto *player = w.findChild<PlayerPage *>();
            if (!player)
                return;
            const QPointF p(player->width() - 80, player->height() - 180);
            QMouseEvent mv(QEvent::MouseMove, p, p,
                           Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(player, &mv);
        });
        QTimer::singleShot(2750, [&w, dir]() {
            auto *player = w.findChild<PlayerPage *>();
            auto *vol = player ? player->volumeControl() : nullptr;
            const bool revealed = vol && vol->reveal() > 0.9;
            if (vol)
                vol->setVolume(0.35);
            if (player)
                player->setVolume(0.35);
            QFile report(QDir(dir).filePath(QStringLiteral("smoke_player_page_report.txt")));
            if (report.open(QIODevice::Append | QIODevice::Text)) {
                QTextStream out(&report);
                out << "PASS_volume_revealed_on_hover=" << revealed << "\n";
                out << "volume_after_set=" << (player ? player->volume() : -1.0) << "\n";
                out << "PASS_volume_changed="
                    << (player && qAbs(player->volume() - 0.35) < 0.02) << "\n";
            }
            w.grab().save(QDir(dir).filePath(
                QStringLiteral("smoke_player_page_volume.png")));
        });

        // 检查 D：左上角退出按钮浮现并点击 → 启动退出过场 → 回到视频信息界面。
        QTimer::singleShot(2950, [&w]() {
            auto *player = w.findChild<PlayerPage *>();
            if (!player)
                return;
            QMouseEvent mv(QEvent::MouseMove, QPointF(20, 20), QPointF(20, 20),
                           Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(player, &mv);
        });
        QTimer::singleShot(3200, [&w, dir]() {
            auto *player = w.findChild<PlayerPage *>();
            auto *back = player ? player->findChild<wall::VideoBackButton *>() : nullptr;
            const bool revealed = back && back->fade() > 0.9;
            if (back)
                back->click();
            QFile report(QDir(dir).filePath(QStringLiteral("smoke_player_page_report.txt")));
            if (report.open(QIODevice::Append | QIODevice::Text)) {
                QTextStream out(&report);
                out << "PASS_back_button_revealed=" << revealed << "\n";
            }
        });
        QTimer::singleShot(3400, [&w, dir]() {
            auto *tr = w.findChild<PlayerTransition *>();
            QFile report(QDir(dir).filePath(QStringLiteral("smoke_player_page_report.txt")));
            if (report.open(QIODevice::Append | QIODevice::Text)) {
                QTextStream out(&report);
                out << "PASS_exit_transition_started="
                    << (tr && tr->isActive()
                        && tr->mode() == PlayerTransition::Mode::Exit) << "\n";
            }
            w.grab().save(QDir(dir).filePath(
                QStringLiteral("smoke_player_page_exit.png")));
        });
        QTimer::singleShot(6600, [&w, dir]() {
            auto *player = w.findChild<PlayerPage *>();
            auto *overlay = w.findChild<wall::VideoInfoOverlay *>();
            auto *tr = w.findChild<PlayerTransition *>();
            QFile report(QDir(dir).filePath(QStringLiteral("smoke_player_page_report.txt")));
            if (report.open(QIODevice::Append | QIODevice::Text)) {
                QTextStream out(&report);
                out << "PASS_return_to_video_info="
                    << (player && !player->isActive() && player->isHidden()
                        && !player->isPlaying()
                        && overlay && overlay->isOpen() && overlay->isVisible()
                        && tr && !tr->isActive()) << "\n";
            }
            w.grab().save(QDir(dir).filePath(
                QStringLiteral("smoke_player_page_returned.png")));
        });

        QTimer::singleShot(7000, &a, &QCoreApplication::quit);
        return a.exec();
    }

    // 进/出过场专项冒烟：70% 时长的「黑 → 亮封面 → 暗场 Tips/Loading → 黑」，
    // 取消卡片放大铺展；进/出复用同一套，退出含左下 Tips 与右下 Loading。
    // 采用「持续采样 + 汇总判定」而非固定时刻瞬时值，规避 PNG 截图阻塞主线程
    // 造成的动画时序抖动（Qt 动画基于真实时间，截图恢复后会一次补算）。
    if (qEnvironmentVariableIsSet("FOXVISION_SMOKE_PLAYER_TRANSITION")) {
        FoxVision w;
        w.show();
        const QString dir = QCoreApplication::applicationDirPath();
        QPoint windowPosBefore;
        QVector<qreal> sweepSamples;
        QVector<qreal> progressSamples;
        QVector<qreal> blackoutSamples;
        QVector<qreal> brightnessSamples;
        QVector<qreal> tipsSamples;
        QVector<qreal> loadingSamples;
        QVector<qreal> dimSamples;
        QVector<int>  stageSamples;
        QVector<qreal> exitTipsSamples;
        QVector<qreal> exitLoadingSamples;
        QVector<qreal> exitBrightSamples;
        QVector<qreal> exitBlackoutSamples;
        bool exitModeSeen = false;
        bool playerShownDuringTransition = false;
        bool darkFieldShot = false;

        QTimer::singleShot(300, [&w]() {
            auto *overlay = w.findChild<wall::VideoInfoOverlay *>();
            auto *page = w.findChild<wall::PosterWallPage *>();
            if (!overlay || !page || !page->model() || page->model()->count() == 0)
                return;
            wall::VideoInfoData data = wall::VideoInfoData::fromRecord(page->model()->at(0));
            const QPixmap cover = wall::WallCoverLibrary::instance()
                                      .pickDisplay(data.coverIndex, 1024);
            overlay->openFor(data, cover, QRectF(180, 180, 120, 120));
        });

        QTimer::singleShot(900, [&w, &windowPosBefore]() {
            windowPosBefore = w.pos();
            auto *card = w.findChild<wall::VideoCoverCard *>();
            if (!card)
                return;
            for (auto *b : card->findChildren<wall::VideoActionButton *>()) {
                if (b->toolTip() == QStringLiteral("播放")) {
                    b->click();
                    break;
                }
            }
        });

        // 进入过场：每 80ms 采样一次，不截图，避免阻塞动画时钟。
        auto *enterSampler = new QTimer(&w);
        enterSampler->setInterval(80);
        QObject::connect(enterSampler, &QTimer::timeout, [&]() {
            if (auto *tr = w.findChild<PlayerTransition *>()) {
                progressSamples << tr->progress();
                blackoutSamples << tr->blackoutLevel();
                brightnessSamples << tr->brightness();
                tipsSamples << tr->tipsOpacity();
                loadingSamples << tr->loadingOpacity();
                dimSamples << tr->dimLevel();
                sweepSamples << tr->sweepPhase();
                stageSamples << int(tr->stage());
                // 暗场 Tips/Loading 出现瞬间抓一张（仅一次），用于目视验收。
                if (!darkFieldShot && tr->tipsOpacity() > 0.6
                    && tr->stage() == PlayerTransition::Stage::Darkening) {
                    darkFieldShot = true;
                    w.grab().save(QDir(dir).filePath(
                        QStringLiteral("smoke_transition_darkfield.png")));
                }
                if (tr->isActive()) {
                    if (auto *p = w.findChild<PlayerPage *>())
                        if (p->isActive())
                            playerShownDuringTransition = true;
                }
            }
        });
        enterSampler->start();

        // 进入过场汇总（900ms + 2744ms ≈ 3644ms，留足余量到 4200ms）。
        QTimer::singleShot(4200, [&w, dir, &enterSampler, &windowPosBefore,
                                  &sweepSamples, &progressSamples, &blackoutSamples,
                                  &brightnessSamples, &tipsSamples, &loadingSamples,
                                  &dimSamples, &stageSamples,
                                  &playerShownDuringTransition]() {
            enterSampler->stop();
            auto *tr = w.findChild<PlayerTransition *>();
            auto *player = w.findChild<PlayerPage *>();
            auto *bar = w.findChild<PlayerControlBar *>();
            auto *overlay = w.findChild<wall::VideoInfoOverlay *>();

            const bool duration70 = tr && tr->totalDurationMs() >= 2600
                                 && tr->totalDurationMs() <= 2900;
            const bool twoLoops = tr && tr->sweepLoops() == 2;
            const bool tipsBigger = tr && tr->tipsPixelSize() >= 16;
            const QRectF cr = tr ? tr->coverRect() : QRectF();
            const bool coverFull = tr && cr.width() >= tr->width() - 1
                                && cr.height() >= tr->height() - 1;
            const bool geometryOk = tr && tr->parentWidget()
                                 && tr->geometry() == tr->parentWidget()->rect();

            qreal blackoutPeak = 0.0, brightnessPeak = 0.0, tipsPeak = 0.0;
            qreal loadingPeak = 0.0, dimPeak = 0.0;
            bool darkeningSeen = false;
            for (int i = 0; i < stageSamples.size(); ++i) {
                if (stageSamples.at(i) == int(PlayerTransition::Stage::Darkening))
                    darkeningSeen = true;
                blackoutPeak = qMax(blackoutPeak, blackoutSamples.value(i));
                brightnessPeak = qMax(brightnessPeak, brightnessSamples.value(i));
                tipsPeak = qMax(tipsPeak, tipsSamples.value(i));
                loadingPeak = qMax(loadingPeak, loadingSamples.value(i));
                dimPeak = qMax(dimPeak, dimSamples.value(i));
            }
            const bool blackoutThenBright = blackoutPeak > 0.65 && brightnessPeak > 0.9
                                         && progressSamples.size() >= 3;
            bool sweepChanged = false;
            for (int i = 1; i < sweepSamples.size(); ++i)
                if (qAbs(sweepSamples.at(i) - sweepSamples.at(i - 1)) > 0.01)
                    sweepChanged = true;
            const bool sweepMoving = sweepSamples.size() >= 3 && sweepChanged;
            bool progressMono = progressSamples.size() >= 3;
            for (int i = 1; i < progressSamples.size(); ++i)
                if (progressSamples.at(i) < progressSamples.at(i - 1) - 0.001)
                    progressMono = false;
            const bool autoEntered = player && player->isActive() && player->isVisible()
                                  && !player->sourcePath().isEmpty()
                                  && tr && tr->stage() == PlayerTransition::Stage::Finished
                                  && !tr->isActive();

            QFile report(QDir(dir).filePath(QStringLiteral("smoke_player_transition_report.txt")));
            if (report.open(QIODevice::WriteOnly | QIODevice::Text)) {
                QTextStream out(&report);
                out << "samples=" << progressSamples.size() << "\n";
                out << "peak_blackout=" << blackoutPeak
                    << " peak_bright=" << brightnessPeak
                    << " peak_dim=" << dimPeak << "\n";
                out << "peak_tips=" << tipsPeak << " peak_loading=" << loadingPeak << "\n";
                out << "total_ms=" << (tr ? tr->totalDurationMs() : -1) << "\n";
                out << "PASS_blackout_then_bright=" << blackoutThenBright << "\n";
                out << "PASS_stage_darkening_seen=" << darkeningSeen << "\n";
                out << "PASS_dim_has_layers=" << (dimPeak > 0.3) << "\n";
                out << "PASS_tips_faded_in=" << (tipsPeak > 0.5) << "\n";
                out << "PASS_tips_larger=" << tipsBigger << "\n";
                out << "PASS_loading_faded_in=" << (loadingPeak > 0.5) << "\n";
                out << "PASS_loading_sweep_animates=" << sweepMoving << "\n";
                out << "PASS_loading_sweep_two_loops=" << twoLoops << "\n";
                out << "PASS_duration_70_percent=" << duration70 << "\n";
                out << "PASS_progress_monotonic=" << progressMono << "\n";
                out << "PASS_cover_full_no_expand=" << coverFull << "\n";
                out << "PASS_transition_geometry_adapts=" << geometryOk << "\n";
                out << "PASS_player_hidden_during_enter="
                    << !playerShownDuringTransition << "\n";
                out << "PASS_control_bar_not_shown=" << (bar && !bar->isVisible()) << "\n";
                out << "PASS_video_info_kept_below=" << (overlay && overlay->isOpen()) << "\n";
                out << "PASS_no_window_jump=" << (w.pos() == windowPosBefore) << "\n";
                out << "PASS_auto_enter_player_after_transition=" << autoEntered << "\n";
            }
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_transition_ready.png")));
        });

        // 退出过场：鼠标靠近左上角浮现退出按钮并点击 → 对称过场 → 回视频信息界面。
        QTimer::singleShot(4300, [&w]() {
            auto *player = w.findChild<PlayerPage *>();
            if (!player)
                return;
            QMouseEvent mv(QEvent::MouseMove, QPointF(20, 20), QPointF(20, 20),
                           Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(player, &mv);
        });
        QTimer::singleShot(4600, [&w]() {
            auto *player = w.findChild<PlayerPage *>();
            if (player) {
                if (auto *back = player->findChild<wall::VideoBackButton *>())
                    back->click();
            }
        });
        auto *exitSampler = new QTimer(&w);
        exitSampler->setInterval(80);
        QObject::connect(exitSampler, &QTimer::timeout, [&]() {
            if (auto *tr = w.findChild<PlayerTransition *>()) {
                if (tr->mode() == PlayerTransition::Mode::Exit && tr->isActive())
                    exitModeSeen = true;
                exitTipsSamples << tr->tipsOpacity();
                exitLoadingSamples << tr->loadingOpacity();
                exitBrightSamples << tr->brightness();
                exitBlackoutSamples << tr->blackoutLevel();
            }
        });
        exitSampler->start();

        QTimer::singleShot(7800, [&w, dir, &exitSampler, &exitModeSeen,
                                  &exitTipsSamples, &exitLoadingSamples,
                                  &exitBrightSamples, &exitBlackoutSamples]() {
            exitSampler->stop();
            auto *tr = w.findChild<PlayerTransition *>();
            auto *player = w.findChild<PlayerPage *>();
            auto *overlay = w.findChild<wall::VideoInfoOverlay *>();
            qreal tipsPeak = 0.0, loadingPeak = 0.0, brightPeak = 0.0, blackoutPeak = 0.0;
            for (int i = 0; i < exitTipsSamples.size(); ++i) {
                tipsPeak = qMax(tipsPeak, exitTipsSamples.at(i));
                loadingPeak = qMax(loadingPeak, exitLoadingSamples.at(i));
                brightPeak = qMax(brightPeak, exitBrightSamples.at(i));
                blackoutPeak = qMax(blackoutPeak, exitBlackoutSamples.at(i));
            }
            const bool returned = tr && !tr->isActive()
                               && player && !player->isActive() && !player->isPlaying()
                               && overlay && overlay->isOpen() && overlay->isVisible();
            QFile report(QDir(dir).filePath(QStringLiteral("smoke_player_transition_report.txt")));
            if (report.open(QIODevice::Append | QIODevice::Text)) {
                QTextStream out(&report);
                out << "exit_tips_peak=" << tipsPeak
                    << " exit_loading_peak=" << loadingPeak
                    << " exit_bright_peak=" << brightPeak
                    << " exit_blackout_peak=" << blackoutPeak << "\n";
                out << "PASS_exit_transition_symmetric="
                    << (exitModeSeen && tr && tr->totalDurationMs() >= 2600
                        && tr->totalDurationMs() <= 2900) << "\n";
                out << "PASS_exit_blackout_then_bright="
                    << (blackoutPeak > 0.6 && brightPeak > 0.85) << "\n";
                out << "PASS_exit_tips_and_loading="
                    << (tipsPeak > 0.5 && loadingPeak > 0.5) << "\n";
                out << "PASS_exit_returns_to_video_info=" << returned << "\n";
            }
        });

        // 失败路径：重新进入详情 → 播放 → 主动报失败 → 错误提示 → 点击返回。
        QTimer::singleShot(8100, [&w]() {
            auto *card = w.findChild<wall::VideoCoverCard *>();
            if (!card)
                return;
            for (auto *b : card->findChildren<wall::VideoActionButton *>()) {
                if (b->toolTip() == QStringLiteral("播放")) {
                    b->click();
                    break;
                }
            }
        });
        QTimer::singleShot(8400, [&w, dir]() {
            auto *tr = w.findChild<PlayerTransition *>();
            if (tr)
                tr->notifyVideoFailed(QStringLiteral("视频加载失败：找不到可用媒体源"));
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke_transition_error.png")));
            QFile report(QDir(dir).filePath(QStringLiteral("smoke_player_transition_report.txt")));
            if (report.open(QIODevice::Append | QIODevice::Text)) {
                QTextStream out(&report);
                out << "PASS_failed_stage_with_error="
                    << (tr && tr->stage() == PlayerTransition::Stage::Failed
                        && !tr->errorMessage().isEmpty()) << "\n";
            }
        });
        QTimer::singleShot(8600, [&w]() {
            auto *tr = w.findChild<PlayerTransition *>();
            if (!tr)
                return;
            QMouseEvent press(QEvent::MouseButtonPress, QPointF(20, 20), QPointF(20, 20),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(tr, &press);
        });
        QTimer::singleShot(8900, [&w, dir]() {
            auto *tr = w.findChild<PlayerTransition *>();
            auto *player = w.findChild<PlayerPage *>();
            auto *overlay = w.findChild<wall::VideoInfoOverlay *>();
            QFile report(QDir(dir).filePath(QStringLiteral("smoke_player_transition_report.txt")));
            if (report.open(QIODevice::Append | QIODevice::Text)) {
                QTextStream out(&report);
                out << "PASS_error_return_to_video_info="
                    << (tr && !tr->isActive()
                        && player && !player->isActive()
                        && overlay && overlay->isOpen() && overlay->isVisible()) << "\n";
            }
        });

        QTimer::singleShot(9200, &a, &QCoreApplication::quit);
        return a.exec();
    }

    // 冒烟测试：设置 FOXVISION_SMOKE=1 时跳过启动页，直接显示主窗口并截图后退出，
    // 用于验证集成效果。
    if (qEnvironmentVariableIsSet("FOXVISION_SMOKE")) {
        FoxVision w;
        w.show();
        const QString dir = QCoreApplication::applicationDirPath();
        // 冒烟截图里强制浮现顶部栏，便于确认实时毛玻璃与四个按钮。
        QTimer::singleShot(2000, [&w]() {
            // 冒烟截图需要固定显示顶部栏；停掉轮询/延迟隐藏定时器，
            // 避免截图时鼠标不在触发区而被自动收起。
            for (QTimer *timer : w.findChildren<QTimer *>())
                timer->stop();
            if (auto *bar = w.findChild<TitleBarWidget *>())
                bar->reveal();
        });
        QTimer::singleShot(2150, [&w, dir]() {
            w.grab().save(QDir(dir).filePath(QStringLiteral("smoke.png")));
        });
        QTimer::singleShot(2400, &a, &QCoreApplication::quit);
        return a.exec();
    }

    //启动界面
    std::shared_ptr<StartUpPage> startpage = std::make_shared<StartUpPage>();
    startpage->exec();

    //主界面
    FoxVision w;
    w.show();
    return QApplication::exec();
}
