#include "FoxVision.h"
#include "StartUpPage.h"
#include "TitleBar.h"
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
        auto click = [&w](int index) {
            const auto buttons = w.findChildren<QAbstractButton *>();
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
