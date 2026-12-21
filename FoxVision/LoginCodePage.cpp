#include "LoginCodePage.h"

#include "ui/Theme.h"

#include <QLabel>
#include <QPixmap>
#include <QRegularExpression>
#include <QTimer>
#include <QVBoxLayout>

namespace {

const QString kEmailIcon = QStringLiteral(":/image/Register/email.png");
const QString kCodeIcon  = QStringLiteral(":/image/Register/code.png");
const QString kMonoLogo  = QStringLiteral(":/image/logo/FoxVisionLogoMono.png");

constexpr int kCountdownSeconds = 60;

const QColor kTextTitle (0xF1, 0xF1, 0xF4);
const QColor kTextSub   (0x92, 0x8E, 0x98);
const QColor kTextError (0xE8, 0x89, 0x7F);

// 邮箱格式：与常见账号体系一致，不引入手机号或自定义账号规则。
const QRegularExpression &emailPattern()
{
    static const QRegularExpression rx(
        QStringLiteral("^[A-Za-z0-9._%+\\-]+@[A-Za-z0-9.\\-]+\\.[A-Za-z]{2,}$"));
    return rx;
}

QLabel *makeLogoLabel(QWidget *parent)
{
    auto *logo = new QLabel(parent);
    QPixmap pm(kMonoLogo);
    if (!pm.isNull()) {
        logo->setPixmap(pm.scaledToWidth(156, Qt::SmoothTransformation));
    }
    logo->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    logo->setFixedHeight(56);
    return logo;
}

} // namespace

LoginCodePage::LoginCodePage(QWidget *parent)
    : QWidget(parent)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    root->addWidget(makeLogoLabel(this));
    root->addSpacing(34);

    auto *title = new QLabel(QStringLiteral("邮箱登录"), this);
    title->setFont(wall::ThemeManager::uiFont(19, QFont::DemiBold));
    QPalette tp = title->palette();
    tp.setColor(QPalette::WindowText, kTextTitle);
    title->setPalette(tp);
    root->addWidget(title);
    root->addSpacing(6);

    auto *sub = new QLabel(QStringLiteral("未注册的邮箱验证通过后将自动注册并登录"), this);
    sub->setFont(wall::ThemeManager::uiFont(11));
    QPalette sp = sub->palette();
    sp.setColor(QPalette::WindowText, kTextSub);
    sub->setPalette(sp);
    sub->setWordWrap(true);
    root->addWidget(sub);
    root->addSpacing(26);

    m_emailField = new LoginField(kEmailIcon, QStringLiteral("请输入邮箱"),
                                  LoginActionButton::Kind::Clear, this);
    m_emailField->setObjectName(QStringLiteral("loginEmail"));
    root->addWidget(m_emailField);
    root->addSpacing(12);

    m_codeField = new LoginField(kCodeIcon, QStringLiteral("请输入验证码"),
                                 LoginActionButton::Kind::Text, this);
    m_codeField->setObjectName(QStringLiteral("loginCode"));
    m_codeField->setValidatorDigits(6);
    m_codeField->setActionText(QStringLiteral("获取验证码"));
    root->addWidget(m_codeField);
    root->addSpacing(14);

    // 固定高度的内联提示：出现 / 消失不改变表单布局，避免跳动。
    m_message = new QLabel(this);
    m_message->setFont(wall::ThemeManager::uiFont(11));
    m_message->setFixedHeight(18);
    m_message->setWordWrap(false);
    QPalette mp = m_message->palette();
    mp.setColor(QPalette::WindowText, kTextError);
    m_message->setPalette(mp);
    root->addWidget(m_message);
    root->addSpacing(6);

    auto *primary = new LoginPrimaryButton(QStringLiteral("登录 / 注册"), this);
    primary->setObjectName(QStringLiteral("loginCodeSubmit"));
    root->addWidget(primary);
    root->addStretch(1);

    m_countdown = new QTimer(this);
    m_countdown->setInterval(1000);
    connect(m_countdown, &QTimer::timeout, this, &LoginCodePage::updateCountdown);

    connect(m_codeField, &LoginField::actionTriggered, this, &LoginCodePage::onRequestCode);
    connect(primary, &LoginPrimaryButton::clicked, this, &LoginCodePage::onSubmit);
    connect(m_codeField, &LoginField::returnPressed, this, &LoginCodePage::onSubmit);
    connect(m_emailField, &LoginField::returnPressed, this, [this]() { m_codeField->focusInput(); });
}

void LoginCodePage::showMessage(const QString &text, bool error)
{
    QPalette pal = m_message->palette();
    pal.setColor(QPalette::WindowText, error ? kTextError : kTextSub);
    m_message->setPalette(pal);
    m_message->setText(text);
}

bool LoginCodePage::validateEmail(QString *email, bool markField)
{
    const QString value = m_emailField->text().trimmed();
    if (value.isEmpty()) {
        if (markField) m_emailField->setError(true);
        showMessage(QStringLiteral("请输入邮箱地址"), true);
        m_emailField->focusInput();
        return false;
    }
    if (!emailPattern().match(value).hasMatch()) {
        if (markField) m_emailField->setError(true);
        showMessage(QStringLiteral("邮箱格式不正确，请检查后重试"), true);
        m_emailField->focusInput();
        return false;
    }
    m_emailField->setError(false);
    if (email) *email = value;
    return true;
}

void LoginCodePage::onRequestCode()
{
    // 倒计时期间按钮已禁用，天然防重复点击；这里再兜一层状态判断。
    if (m_countdown->isActive())
        return;
    QString email;
    if (!validateEmail(&email, true))
        return;

    emit codeRequested(email);       // 接口预留，不编造 API、不伪造发送成功
    m_remaining = kCountdownSeconds;
    m_codeField->setActionEnabled(false);
    updateCountdown();
    m_countdown->start();
    showMessage(QStringLiteral("验证码请求已提交，等待账号服务响应"), false);
    m_codeField->focusInput();
}

void LoginCodePage::updateCountdown()
{
    if (m_remaining <= 0) {
        m_countdown->stop();
        m_codeField->setActionText(QStringLiteral("重新获取"));
        m_codeField->setActionEnabled(true);
        return;
    }
    m_codeField->setActionText(QStringLiteral("%1s 后重发").arg(m_remaining));
    --m_remaining;
    if (m_remaining < 0) {
        m_countdown->stop();
        m_codeField->setActionText(QStringLiteral("重新获取"));
        m_codeField->setActionEnabled(true);
    }
}

void LoginCodePage::onSubmit()
{
    QString email;
    if (!validateEmail(&email, true))
        return;

    const QString code = m_codeField->text().trimmed();
    if (code.isEmpty()) {
        m_codeField->setError(true);
        showMessage(QStringLiteral("请输入验证码"), true);
        m_codeField->focusInput();
        return;
    }
    if (code.length() != 6) {
        m_codeField->setError(true);
        showMessage(QStringLiteral("验证码为 6 位数字"), true);
        m_codeField->focusInput();
        return;
    }
    m_codeField->setError(false);
    emit codeSubmitted(email, code);   // 接口预留，不伪造登录 / 注册成功
    showMessage(QStringLiteral("验证请求已提交，等待账号服务响应"), false);
}

void LoginCodePage::resetState()
{
    if (m_countdown->isActive())
        m_countdown->stop();
    m_remaining = 0;
    m_emailField->clearInput();
    m_codeField->clearInput();
    m_emailField->setError(false);
    m_codeField->setError(false);
    m_codeField->setActionText(QStringLiteral("获取验证码"));
    m_codeField->setActionEnabled(true);
    showMessage(QString(), false);
    m_emailField->focusInput();
}
