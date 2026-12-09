#include "loadingscreen.h"
#include "ui_loading_widget.h" // This assumes your Ui file is named `loadingScreen.ui`
#include <QTimer>
#include <QProgressBar>

LoadingScreen::LoadingScreen(QWidget *parent) : QWidget(parent),
                                                ui(new Ui::Loading_Widget),
                                                progress(0),
                                                timer(new QTimer(this))
{
    ui->setupUi(this);
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    setFixedSize(1024, 600);

    connect(timer, &QTimer::timeout, this, &LoadingScreen::updateProgress);
    timer->start(50); // Update every 50ms
}

LoadingScreen::~LoadingScreen()
{
    delete ui;
    delete timer;
}

void LoadingScreen::updateProgress()
{
    progress += 5;                       // Increase progress by 5 every step
    ui->progressBar->setValue(progress); // Update progress bar

    if (progress >= 100)
    {
        timer->stop();                                  // Stop the timer once the progress reaches 100
        QTimer::singleShot(500, this, &QWidget::close); // Close after a short delay
    }
}
