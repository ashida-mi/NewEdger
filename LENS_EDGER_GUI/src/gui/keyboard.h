#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <QWidget>
#include <QFrame>
#include <QLabel>
#include <QtMultimedia/QMediaPlayer>
#include <QEvent>
#include <QUrl>

namespace Ui
{
    class Keyboard;
}

class Keyboard : public QWidget
{
    Q_OBJECT

public:
    explicit Keyboard(QWidget *parent = nullptr);
    ~Keyboard();
    void setText(const QString &text);

signals:
    void textEntered(const QString &text);

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    Ui::Keyboard *ui;
    QString currentText;
    bool shiftActive;
    bool capsLockActive;
    QList<QFrame *> shiftFrames;

#ifndef Q_OS_WIN
    QMediaPlayer tapSound;
#endif

    void playTapSound();
    void enableClickOnFrames();
    void appendText(const QString &text);
    void deleteLastCharacter();
    void toggleShift();
    void toggleCapsLock();
};

#endif // KEYBOARD_H
