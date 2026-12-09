#include "toastwidget.h"
#include <QVBoxLayout>
#include <QApplication>
#include <QScreen>
#include <QWindow>

void toast(const QString& message, QWidget *parent/* = nullptr*/, int durationMs/* = 2000*/)
{
    ToastWidget* toast = new ToastWidget(message, durationMs, parent);
    toast->showToast();
}

ToastWidget::ToastWidget(const QString &message, int durationMs, QWidget *parent)
    : QWidget(parent, Qt::Window | Qt::FramelessWindowHint | Qt::ToolTip)
{
    setupUi(message);

    // Set window attributes for top-level visibility
    setAttribute(Qt::WA_TranslucentBackground);

    // Set up opacity effect
    opacityEffect = new QGraphicsOpacityEffect(this);
    messageLabel->setGraphicsEffect(opacityEffect);

    // Set up timer for auto-close
    timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &QWidget::close);
    timer->setSingleShot(true);
    timer->setInterval(durationMs);

    // Set up fade-out animation using opacity effect
    fadeAnimation = new QPropertyAnimation(opacityEffect, "opacity");
    fadeAnimation->setDuration(500);
    fadeAnimation->setStartValue(0.0);
    fadeAnimation->setEndValue(1.0);
}

void ToastWidget::setupUi(const QString &message)
{
    // Set style for toast
    setStyleSheet("background-color: rgba(0, 0, 0, 160); border-radius: 10px;");

    // Create label for message
    messageLabel = new QLabel(message, this);
    messageLabel->setStyleSheet("color: white; font-size: 18px; padding: 10px;");
    messageLabel->setAlignment(Qt::AlignCenter);

    // Set up layout
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(messageLabel);
    setLayout(layout);

    // Adjust size to content
    adjustSize();
}

void ToastWidget::showToast()
{
    // Ensure the toast is raised to the top
    raise();

    QSize toastSize = size();
    QSize parentSize;
    if (parentWidget() == nullptr) {
        QScreen *screen = QApplication::primaryScreen();
        parentSize = screen->geometry().size();
    } else {
        parentSize = parentWidget()->size();
    }
    move((parentSize.width() - toastSize.width()) / 2, (parentSize.height() - toastSize.height()) / 2);

    // Show the widget, ensure it's activated, and start the timer
    show();
    activateWindow();
    timer->start();
    fadeAnimation->start();
}
