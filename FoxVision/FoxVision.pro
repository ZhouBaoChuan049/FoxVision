QT += widgets multimedia multimediawidgets

CONFIG += c++17

# Phigros 真实视频/封面/介绍资源根目录（源码绝对路径，编译期注入 VideoCatalog）。
# 路径为纯 ASCII，规避 qmake/编译器对中文宏的编码问题。
DEFINES += FOXVIDEO_SOURCE_DIR=\\\"$$PWD/image/VideoTestSource\\\"
# qmake 会内嵌 qt.conf 把插件路径指向 exe 目录，导致 Qt Multimedia 后端插件
# （ffmpegmediaplugin / windowsmediaplugin）找不到；注入 Qt 安装插件目录供运行时补充。
DEFINES += FOXVIDEO_QT_PLUGINS=\\\"$$[QT_INSTALL_PLUGINS]\\\"

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

# 海报墙（集成自 Demo）：源码位于 wall/ 子目录，include 以 wall/ 为根
INCLUDEPATH += $$PWD/wall

SOURCES += \
    StartUpPage.cpp \
    main.cpp \
    FoxVision.cpp \
    TitleBar.cpp \
    SideToolbar.cpp \
    LibraryHandle.cpp \
    ToolbarIcons.cpp \
    SideToolButton.cpp \
    SideUserBadge.cpp \
    LoginWidgets.cpp \
    LoginCodePage.cpp \
    LoginPasswordPage.cpp \
    LoginOverlay.cpp

# 海报墙源码（wall/ 子目录，$$files 展开为绝对路径，规避 qmake glob 相对路径问题）
SOURCES += $$files($$PWD/wall/app/*.cpp) \
    $$files($$PWD/wall/core/*.cpp) \
    $$files($$PWD/wall/scene/*.cpp) \
    $$files($$PWD/wall/ui/*.cpp) \
    $$files($$PWD/wall/media/*.cpp)

# 视频信息界面（点击卡片后进入的详情覆盖层）
SOURCES += $$files($$PWD/videoinfo/*.cpp)

# 视频播放页面（第一阶段：完全空白的独立 UI 类，集成在 MainWindow 内容区内）
SOURCES += $$files($$PWD/player/*.cpp)

HEADERS += \
    FoxVision.h \
    StartUpPage.h \
    TitleBar.h \
    SideToolbar.h \
    LibraryHandle.h \
    ToolbarIcons.h \
    SideToolButton.h \
    SideUserBadge.h \
    LoginWidgets.h \
    LoginCodePage.h \
    LoginPasswordPage.h \
    LoginOverlay.h

HEADERS += $$files($$PWD/wall/app/*.h) \
    $$files($$PWD/wall/core/*.h) \
    $$files($$PWD/wall/scene/*.h) \
    $$files($$PWD/wall/ui/*.h) \
    $$files($$PWD/wall/media/*.h)

HEADERS += $$files($$PWD/videoinfo/*.h)

HEADERS += $$files($$PWD/player/*.h)

FORMS += \
    FoxVision.ui

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

RESOURCES += \
    ProectReource.qrc
