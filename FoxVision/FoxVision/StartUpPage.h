#ifndef STARTUPPAGE_H
#define STARTUPPAGE_H

#include <QDialog>
#include <QLabel>
#include <Qpixmap>
#include <QTimer>
class StartUpPage : public QDialog
{
    Q_OBJECT
public:
    explicit StartUpPage(QDialog *parent = nullptr);

signals:

private slots:
    void onTimeout();

private:
    void SetShadow();
    void SetLogo();
    void SetWaitTime();

    QWidget* panel;
    QTimer* closeTimer;
};

#endif // STARTUPPAGE_H
