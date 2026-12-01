#ifndef FOXVISION_H
#define FOXVISION_H

#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui {
class FoxVision;
}
QT_END_NAMESPACE

class FoxVision : public QWidget
{
    Q_OBJECT

public:
    explicit FoxVision(QWidget *parent = nullptr);
    ~FoxVision() override;

private:
    Ui::FoxVision *ui;

    void SetUi();
};
#endif // FOXVISION_H
