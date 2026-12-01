#include "StartUpPage.h"
#include <QGraphicsDropShadowEffect>

StartUpPage::StartUpPage(QDialog *parent)
    : QDialog{parent}{
    this->setWindowFlags(Qt::FramelessWindowHint | Qt::Tool);
    this->setWindowTitle("");
    this->setAttribute(Qt::WA_TranslucentBackground);
    //目标：物理分辨率 3072x1920 下可见区域 2364x1460，顶点 (286,146)
    //系统缩放 200%，Qt 逻辑坐标 = 物理坐标 / 2，故窗口 1232x780，顶点 (118,48)
    this->setFixedSize(1232,780);
    this->move(118,48);

    //白色底板，四周留出阴影空间，可见区域 1182x730
    panel = new QWidget(this);
    panel->setGeometry(25,25,1182,730);
    panel->setStyleSheet("background-color : #000000");

    SetShadow();
    SetLogo();
    SetWaitTime();
}

//阴影效果
void StartUpPage::SetShadow()
{
    QGraphicsDropShadowEffect* shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(25);
    shadow->setOffset(0, 3);
    shadow->setColor(QColor(0, 0, 0, 110));
    panel->setGraphicsEffect(shadow);
}

//Logo设置
void StartUpPage::SetLogo()
{
    QLabel* StartUpLabel = new QLabel(panel);
    StartUpLabel->setGeometry(panel->rect());
    StartUpLabel->setAlignment(Qt::AlignCenter); //让 logo 落在正中央
    QPixmap pixmap(":/image/logo/StartUpPageLogo.png");
    pixmap = pixmap.scaledToHeight(240, Qt::SmoothTransformation);
    StartUpLabel->setPixmap(pixmap);
}

//等待时间
void StartUpPage::SetWaitTime()
{
    closeTimer = new QTimer(this);
    connect(closeTimer, &QTimer::timeout, this, &StartUpPage::onTimeout);
    closeTimer->start(2000);
}
//以"确定/接受"的结果关闭对话框
void StartUpPage::onTimeout(){ this->accept();}
