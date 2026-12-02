#include "StartUpPage.h"
#include <QGraphicsDropShadowEffect>

StartUpPage::StartUpPage(QDialog *parent)
    : QDialog{parent}{
    this->setWindowFlags(Qt::FramelessWindowHint | Qt::Tool);
    this->setWindowTitle("");
    this->setAttribute(Qt::WA_TranslucentBackground);
    //目标：物理分辨率 3072x1920 下可见区域 2402x1601
    //系统缩放 200%，Qt 逻辑坐标 = 物理坐标 / 2，故窗口 1251x851
    this->setFixedSize(1251,851);
    this->move(118,48);

    //底板四周留出阴影空间，可见区域 1201x801
    panel = new QWidget(this);
    panel->setGeometry(25,25,1201,801);
    //8px 圆角：顶层窗口透明，圆角外侧自然透明，阴影会沿圆角轮廓生成
    panel->setStyleSheet("background-color: #000000; border-radius: 8px;");

    SetShadow();
    SetLogo();
    SetWaitTime();
}

//阴影效果
void StartUpPage::SetShadow()
{
    QGraphicsDropShadowEffect* shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(25); //	控制阴影边缘的模糊程度
    shadow->setOffset(0, 3);  //  阴影偏移
    shadow->setColor(QColor(0, 0, 0, 110)); //阴影颜色
    panel->setGraphicsEffect(shadow); // 设置阴影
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
