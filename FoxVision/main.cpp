#include "FoxVision.h"
#include "StartUpPage.h"
#include "TitleBar.h"
#include "SideToolButton.h"
#include "SideUserBadge.h"
#include "LoginOverlay.h"
#include "LoginWidgets.h"
#include "SideToolbar.h"
#include "scene/PosterWallView.h"
#include "scene/PosterCardItem.h"
#include "core/WallCameraController.h"
#include "core/WallLayoutEngine.h"
#include "media/WallCoverLibrary.h"
#include <QAbstractButton>
#include <QApplication>
#include <QIcon>
#include <QImageReader>
#include <QKeyEvent>
#include <QTimer>
#include <QPixmap>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QVector>
int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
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
