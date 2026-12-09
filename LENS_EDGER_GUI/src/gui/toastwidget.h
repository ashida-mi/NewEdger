#ifndef TOASTWIDGET_H
#define TOASTWIDGET_H

#include <QWidget>
#include <QLabel>
#include <QTimer>
#include <QPropertyAnimation>
#include <QGraphicsOpacityEffect>

void toast(const QString& message, QWidget *parent = nullptr, int durationMs = 2000);

class ToastWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ToastWidget(const QString &message, int durationMs = 2000, QWidget *parent = nullptr);

    void showToast();

private:
    QLabel *messageLabel;
    QTimer *timer;
    QPropertyAnimation *fadeAnimation;
    QGraphicsOpacityEffect *opacityEffect;

    void setupUi(const QString &message);
};

#endif // TOASTWIDGET_H
