#ifndef LOGINWIDGETS_H
#define LOGINWIDGETS_H

#include <QWidget>
#include <QAbstractButton>
#include <QLineEdit>
#include <QPixmap>
#include <QString>

class QVariantAnimation;

// 登录界面通用控件层。
// 与项目既有的 SideToolButton / SideUserBadge 一样，全部采用自绘 QWidget/QAbstractButton，
// 不使用原生 QPushButton 默认样式；状态（default / hover / focus / disabled / error）
// 由 QPainter 统一表达，保证深色登录面板与现有 UI 的视觉语言一致。

namespace LoginMetrics {
    constexpr int FieldHeight      = 44;
    constexpr int FieldRadius      = 6;
    constexpr int PrimaryHeight    = 44;
    constexpr int PrimaryRadius    = 22;
    constexpr int IconBox          = 20;
    constexpr int FieldIconMargin  = 14;
    constexpr int AltButtonSize    = 40;
}

// ---------------------------------------------------------------------------
// LoginActionButton：输入框右端的小动作按钮。
// 三种形态：清除（X）、文字（获取验证码 / 倒计时）、显示密码（眼睛）。
// ---------------------------------------------------------------------------
class LoginActionButton : public QAbstractButton
{
    Q_OBJECT

public:
    enum class Kind { None, Clear, Text, Eye };

    explicit LoginActionButton(Kind kind, QWidget *parent = nullptr);

    Kind kind() const { return m_kind; }
    void setEyeVisible(bool visible);
    bool eyeVisible() const { return m_eyeVisible; }
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    Kind m_kind;
    bool m_eyeVisible = false;   // Eye 形态：true 表示密码当前可见
    bool m_hovered = false;
};

// ---------------------------------------------------------------------------
// LoginField：带左侧 QRC 图标、焦点环与错误态的输入框容器。
// 内部 QLineEdit 无边框、透明背景，所有背景与状态由本控件 paintEvent 绘制。
// ---------------------------------------------------------------------------
class LoginField : public QWidget
{
    Q_OBJECT

public:
    // iconPath 为 Qt 资源路径（:/image/...），不使用任何绝对路径。
    // iconPath 为空时，绘制项目统一风格的锁形线性图标。
    explicit LoginField(const QString &iconPath,
                        const QString &placeholder,
                        LoginActionButton::Kind action,
                        QWidget *parent = nullptr);

    QString text() const;
    void setText(const QString &text);
    void setEchoMode(QLineEdit::EchoMode mode);
    void setValidatorDigits(int maxLength = 6);   // 仅允许数字（验证码）
    void setError(bool on);
    bool hasError() const { return m_error; }
    void setActionText(const QString &text);
    void setActionEnabled(bool enabled);
    void showClearButton(bool visible);
    LoginActionButton *actionButton() const { return m_action; }
    void focusInput();
    void clearInput();

signals:
    void textChanged(const QString &text);
    void actionTriggered();
    void returnPressed();

protected:
    void paintEvent(QPaintEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    void refreshFocus(qreal value);

    QPixmap m_icon;
    bool m_lockIcon = false;
    QLineEdit *m_edit = nullptr;
    LoginActionButton *m_action = nullptr;
    QVariantAnimation *m_focusAnim = nullptr;
    qreal m_focusProgress = 0.0;
    bool m_error = false;
    bool m_hovered = false;
};

// ---------------------------------------------------------------------------
// LoginPrimaryButton：白色胶囊主按钮（登录 / 注册）。
// ---------------------------------------------------------------------------
class LoginPrimaryButton : public QAbstractButton
{
    Q_OBJECT

public:
    explicit LoginPrimaryButton(const QString &text, QWidget *parent = nullptr);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    bool m_hovered = false;
};

// ---------------------------------------------------------------------------
// LoginTextButton：次级文字按钮（返回邮箱验证码登录 / 关闭等）。
// ---------------------------------------------------------------------------
class LoginTextButton : public QAbstractButton
{
    Q_OBJECT

public:
    explicit LoginTextButton(const QString &text, QWidget *parent = nullptr);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    bool m_hovered = false;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
};

// ---------------------------------------------------------------------------
// LoginIconButton：底部「其他登录方式」圆形图标入口（含 Tooltip）。
// ---------------------------------------------------------------------------
class LoginIconButton : public QAbstractButton
{
    Q_OBJECT

public:
    explicit LoginIconButton(const QString &iconPath, QWidget *parent = nullptr);
    void setIconPath(const QString &iconPath);

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    QPixmap m_icon;
    bool m_hovered = false;
};

#endif // LOGINWIDGETS_H
