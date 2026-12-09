#ifndef LOADINGSREEN_H
#define LOADINGSREEN_H

#include <QWidget>
#include <QTimer>
#include <QProgressBar>

namespace Ui
{
    class LoadingScreen;
    class Loading_Widget;
}

class LoadingScreen : public QWidget
{
    Q_OBJECT

public:
    explicit LoadingScreen(QWidget *parent = nullptr);
    ~LoadingScreen();

private slots:
    void updateProgress();

private:
    Ui::Loading_Widget *ui;
    int progress;
    QTimer *timer;
};

#endif // LOADINGSREEN_H
