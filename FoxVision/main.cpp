#include "FoxVision.h"
#include "StartUpPage.h"
#include "TitleBar.h"
#include "SideToolButton.h"
#include "SideUserBadge.h"
#include "LoginOverlay.h"
#include "LoginWidgets.h"
#include <QAbstractButton>
#include <QApplication>
#include <QIcon>
#include <QKeyEvent>
#include <QTimer>
#include <QPixmap>
#include <QDir>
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
