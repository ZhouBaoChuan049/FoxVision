#ifndef SIDEUSERBADGE_H
#define SIDEUSERBADGE_H

#include <QAbstractButton>
#include <QPixmap>
#include <QString>

// 用户信息组件：圆形裁剪头像 + 精致环形边框 + 居中用户名。
// 整体是一个可点击按钮，后续可连接个人信息界面。
class SideUserBadge : public QAbstractButton
{
    Q_OBJECT

public:
    explicit SideUserBadge(QWidget *parent = nullptr);

    void setName(const QString &name);
    // 后续接入真实头像：传入任意尺寸图片，内部做圆形裁剪与居中缩放。
    void setAvatar(const QPixmap &avatar);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QString m_name;
    QPixmap m_avatar;
};

#endif // SIDEUSERBADGE_H
