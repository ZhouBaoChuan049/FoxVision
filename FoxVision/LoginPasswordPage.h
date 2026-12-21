#ifndef LOGINPASSWORDPAGE_H
#define LOGINPASSWORDPAGE_H

#include <QWidget>

#include "LoginWidgets.h"

class QLabel;

// 账号密码登录页（由底部「密码登录」入口切换进入）。
// 账号字段沿用项目现有身份线索：邮箱或已有用户名，不凭空设计后端不兼容规则。
class LoginPasswordPage : public QWidget
{
    Q_OBJECT

public:
    explicit LoginPasswordPage(QWidget *parent = nullptr);

    void resetState();

signals:
    // 接口预留：账号密码登录提交
    void passwordSubmitted(const QString &account, const QString &password);
    void backRequested();

private:
    void onSubmit();
    void togglePasswordVisibility();
    void showMessage(const QString &text, bool error);

    LoginField *m_accountField = nullptr;
    LoginField *m_passwordField = nullptr;
    QLabel *m_message = nullptr;
    bool m_passwordVisible = false;
};

#endif // LOGINPASSWORDPAGE_H
