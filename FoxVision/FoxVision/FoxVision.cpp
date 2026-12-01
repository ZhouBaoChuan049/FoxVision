#include "FoxVision.h"
#include "ui_FoxVision.h"
#include <QGraphicsDropShadowEffect>

FoxVision::FoxVision(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::FoxVision)
{
    ui->setupUi(this);
    SetUi();
}

void FoxVision::SetUi()
{
    this->setWindowFlags(Qt::FramelessWindowHint);
    this->setWindowTitle("");
    this->setAttribute(Qt::WA_TranslucentBackground);

    //目标：物理分辨率 3072x1920 下可见区域 2364x1460，顶点 (286,146)
    //系统缩放 200%，Qt 逻辑坐标 = 物理坐标 / 2，故窗口 1232x780，顶点 (118,48)
    this->setFixedSize(1232,780);
    this->move(118,48);

    //阴影效果
    QGraphicsDropShadowEffect* shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(25);
    shadow->setOffset(0, 3);
    shadow->setColor(QColor(0, 0, 0, 110));
    ui->contentWidget->setGraphicsEffect(shadow);
}

FoxVision::~FoxVision()
{
    delete ui;
}
