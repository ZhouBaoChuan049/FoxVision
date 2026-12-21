#ifndef LOGINCODEPAGE_H
#define LOGINCODEPAGE_H

#include <QWidget>

#include "LoginWidgets.h"

class QLabel;
class QTimer;

// 邮箱验证码登录 / 注册页（默认模式）。
// 只负责 UI、交互状态、输入校验与信号发出；不伪造认证结果、不编造后端 API。
class LoginCodePage : public QWidget
{
    Q_OBJECT

public:
    explicit LoginCodePage(QWidget *parent = nullptr);

    void resetState();          // 每次打开面板时清空输入与错误提示

signals:
    // 接口预留：获取验证码 / 提交邮箱验证码登录注册
    void codeRequested(const QString &email);
    void codeSubmitted(const QString &email, const QString &code);

private:
    void onRequestCode();
    void onSubmit();
    bool validateEmail(QString *email, bool markField);
    void showMessage(const QString &text, bool error);
    void updateCountdown();

    LoginField *m_emailField = nullptr;
    LoginField *m_codeField = nullptr;
    QLabel *m_message = nullptr;
    QTimer *m_countdown = nullptr;
    int m_remaining = 0;
};

#endif // LOGINCODEPAGE_H
