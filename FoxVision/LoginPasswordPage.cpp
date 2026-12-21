#include "LoginPasswordPage.h"

#include "ui/Theme.h"

#include <QLabel>
#include <QPixmap>
#include <QRegularExpression>
#include <QVBoxLayout>

namespace {

const QString kEmailIcon = QStringLiteral(":/image/Register/email.png");
const QString kMonoLogo  = QStringLiteral(":/image/logo/FoxVisionLogoMono.png");

const QColor kTextTitle (0xF1, 0xF1, 0xF4);
const QColor kTextSub   (0x92, 0x8E, 0x98);
const QColor kTextError (0xE8, 0x89, 0x7F);

const QRegularExpression &emailPattern()
{
    static const QRegularExpression rx(
        QStringLiteral("^[A-Za-z0-9._%+\\-]+@[A-Za-z0-9.\\-]+\\.[A-Za-z]{2,}$"));
    return rx;
}

} // namespace

LoginPasswordPage::LoginPasswordPage(QWidget *parent)
    : QWidget(parent)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *logo = new QLabel(this);
    QPixmap logoPm(kMonoLogo);
    if (!logoPm.isNull())
        logo->setPixmap(logoPm.scaledToWidth(156, Qt::SmoothTransformation));
    logo->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    logo->setFixedHeight(56);
    root->addWidget(logo);
    root->addSpacing(34);

    auto *title = new QLabel(QStringLiteral("账号密码登录"), this);
    title->setFont(wall::ThemeManager::uiFont(19, QFont::DemiBold));
    QPalette tp = title->palette();
    tp.setColor(QPalette::WindowText, kTextTitle);
    title->setPalette(tp);
    root->addWidget(title);
    root->addSpacing(6);

    auto *sub = new QLabel(QStringLiteral("使用邮箱或已有用户名登录 FoxVision"), this);
    sub->setFont(wall::ThemeManager::uiFont(11));
    QPalette sp = sub->palette();
    sp.setColor(QPalette::WindowText, kTextSub);
    sub->setPalette(sp);
    sub->setWordWrap(true);
    root->addWidget(sub);
    root->addSpacing(26);

    m_accountField = new LoginField(kEmailIcon, QStringLiteral("邮箱 / 账号"),
                                    LoginActionButton::Kind::None, this);
    root->addWidget(m_accountField);
    root->addSpacing(12);

    m_passwordField = new LoginField(QString(), QStringLiteral("请输入密码"),
                                     LoginActionButton::Kind::Eye, this);
    m_passwordField->setEchoMode(QLineEdit::Password);
    root->addWidget(m_passwordField);
    root->addSpacing(14);

    m_message = new QLabel(this);
    m_message->setFont(wall::ThemeManager::uiFont(11));
    m_message->setFixedHeight(18);
    QPalette mp = m_message->palette();
    mp.setColor(QPalette::WindowText, kTextError);
    m_message->setPalette(mp);
    root->addWidget(m_message);
    root->addSpacing(6);

    auto *primary = new LoginPrimaryButton(QStringLiteral("登录"), this);
    root->addWidget(primary);
    root->addSpacing(12);

    auto *back = new LoginTextButton(QStringLiteral("返回邮箱验证码登录"), this);
    root->addWidget(back, 0, Qt::AlignHCenter);
    root->addStretch(1);

    connect(m_passwordField, &LoginField::actionTriggered,
            this, &LoginPasswordPage::togglePasswordVisibility);
    connect(primary, &LoginPrimaryButton::clicked, this, &LoginPasswordPage::onSubmit);
    connect(m_passwordField, &LoginField::returnPressed, this, &LoginPasswordPage::onSubmit);
    connect(m_accountField, &LoginField::returnPressed,
            this, [this]() { m_passwordField->focusInput(); });
    connect(back, &LoginTextButton::clicked, this, &LoginPasswordPage::backRequested);
}

void LoginPasswordPage::showMessage(const QString &text, bool error)
{
    QPalette pal = m_message->palette();
    pal.setColor(QPalette::WindowText, error ? kTextError : kTextSub);
    m_message->setPalette(pal);
    m_message->setText(text);
}

void LoginPasswordPage::togglePasswordVisibility()
{
    m_passwordVisible = !m_passwordVisible;
    m_passwordField->setEchoMode(m_passwordVisible ? QLineEdit::Normal : QLineEdit::Password);
    if (m_passwordField->actionButton())
        m_passwordField->actionButton()->setEyeVisible(m_passwordVisible);
    m_passwordField->focusInput();
}

void LoginPasswordPage::onSubmit()
{
    const QString account = m_accountField->text().trimmed();
    if (account.isEmpty()) {
        m_accountField->setError(true);
        showMessage(QStringLiteral("请输入邮箱或用户名"), true);
        m_accountField->focusInput();
        return;
    }
    // 含 @ 时按邮箱格式友好校验；否则视为已有用户名，不额外设计不兼容规则。
    if (account.contains(QLatin1Char('@')) && !emailPattern().match(account).hasMatch()) {
        m_accountField->setError(true);
        showMessage(QStringLiteral("邮箱格式不正确，请检查后重试"), true);
        m_accountField->focusInput();
        return;
    }
    m_accountField->setError(false);

    if (m_passwordField->text().isEmpty()) {
        m_passwordField->setError(true);
        showMessage(QStringLiteral("请输入密码"), true);
        m_passwordField->focusInput();
        return;
    }
    m_passwordField->setError(false);

    emit passwordSubmitted(account, m_passwordField->text());   // 接口预留
    showMessage(QStringLiteral("登录请求已提交，等待账号服务响应"), false);
}

void LoginPasswordPage::resetState()
{
    m_passwordVisible = false;
    m_accountField->clearInput();
    m_passwordField->clearInput();
    m_passwordField->setEchoMode(QLineEdit::Password);
    if (m_passwordField->actionButton())
        m_passwordField->actionButton()->setEyeVisible(false);
    m_accountField->setError(false);
    m_passwordField->setError(false);
    showMessage(QString(), false);
    m_accountField->focusInput();
}
