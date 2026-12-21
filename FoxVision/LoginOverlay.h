#ifndef LOGINOVERLAY_H
#define LOGINOVERLAY_H

#include <QWidget>
#include <QAbstractButton>
#include <QPixmap>
#include <QSize>

class QPropertyAnimation;
class QVariantAnimation;
class QStackedWidget;
class LoginCodePage;
class LoginPasswordPage;
class LoginIconButton;

// 登录 / 注册交互层：叠加在主窗口内容区之上的模态覆盖层。
// - 不是独立窗口、不改动主窗口布局；作为 contentWidget 的子控件覆盖显示。
// - 左侧：主界面实时快照 + 分离式 box blur + 半透明暗色遮罩（毛玻璃）。
// - 右侧：深色登录面板，QPropertyAnimation 驱动从右侧滑入 / 滑出。
// - 面板内 QStackedWidget 管理「邮箱验证码」与「账号密码」两种模式。
// - 只负责 UI、交互状态、输入校验与信号槽接口；不伪造认证成功、不编造 API。
class LoginOverlay : public QWidget
{
    Q_OBJECT

public:
    explicit LoginOverlay(QWidget *parent = nullptr);

    // 由主窗口在 contentWidget 尺寸变化时调用，保持覆盖层与面板贴合。
    void syncGeometry(const QSize &contentSize);
    bool isOpen() const { return m_open; }
    bool isCapturing() const { return m_capturing; }

public slots:
    void open();
    void closePanel();
    void showCodeMode();
    void showPasswordMode();

signals:
    void opened();
    void closed();
    // 后端接口预留信号（当前工程无账号服务，故不连接任何认证实现）
    void emailCodeRequested(const QString &email);
    void emailCodeSubmitted(const QString &email, const QString &code);
    void passwordSubmitted(const QString &account, const QString &password);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void buildUi();
    void layoutCloseButton();   // 关闭按钮在面板上的右上角绝对定位
    void captureBackdrop();
    int  panelWidth() const;
    void animateScrim(qreal target, int durationMs);
    void animatePanel(int targetX, int durationMs, bool hideOnFinish);
    void updateAltEntry();

    QWidget *m_panel = nullptr;
    QStackedWidget *m_stack = nullptr;
    LoginCodePage *m_codePage = nullptr;
    LoginPasswordPage *m_passwordPage = nullptr;
    LoginIconButton *m_altButton = nullptr;
    QAbstractButton *m_closeButton = nullptr;

    QPixmap m_blurred;              // 主界面快照模糊结果
    QSize m_capturedFor;
    qreal m_scrimOpacity = 0.0;
    QVariantAnimation *m_scrimAnim = nullptr;
    QPropertyAnimation *m_panelAnim = nullptr;

    bool m_open = false;
    bool m_capturing = false;
    bool m_altIsBack = false;       // 底部图标入口当前是否为「返回邮箱验证码登录」
};

#endif // LOGINOVERLAY_H
