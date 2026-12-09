#include "keyboard.h"
#include "ui_keyboard.h"

Keyboard::Keyboard(QWidget *parent) : QWidget(parent),
                                      ui(new Ui::Keyboard),
                                      shiftActive(false),
                                      capsLockActive(false)
{

    ui->setupUi(this);

#ifndef Q_OS_WIN
    tapSound.setMedia(QUrl::fromLocalFile(""));
    tapSound.setVolume(3);
#endif

    enableClickOnFrames();
}

Keyboard::~Keyboard()
{
    delete ui;
}

void Keyboard::playTapSound()
{
#ifndef Q_OS_WIN
    tapSound.setMedia(QUrl::fromLocalFile("")); // Reset source to trigger play
    tapSound.play();
#endif
}

void Keyboard::enableClickOnFrames()
{
    QList<QFrame *> frames = findChildren<QFrame *>();

    for (QFrame *frame : frames) {
        QList<QLabel *> labels = frame->findChildren<QLabel *>();
        if (labels.size() == 1) { // Control buttons
            QString keyText = labels[0]->text().trimmed().toLower();
            if (keyText == "space" || keyText == "backspace" || keyText == "enter" ||
                keyText == "shift" || keyText == "caps lock") {

                frame->installEventFilter(this);
                if (keyText == "shift") {
                    shiftFrames.append(frame);
                }
            }
        } else if (labels.size() == 2) { // Normal keys
            frame->installEventFilter(this);
        }
    }
}

bool Keyboard::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress)  {
        QFrame *frame = qobject_cast<QFrame *>(obj);
        if (frame) {

            playTapSound();
            QList<QLabel *> labels = frame->findChildren<QLabel *>();

            if (labels.size() == 1)
            { // Control buttons
                QString key = labels[0]->text().trimmed().toLower();

                if (key == "shift") {
                    toggleShift();
                } else if (key == "caps lock") {
                    toggleCapsLock();
                } else if (key == "space") {
                    appendText(" ");
                } else if (key == "backspace") {
                    deleteLastCharacter();
                } else if (key == "enter") {
                    emit textEntered("enter");
                }
            } else if (labels.size() == 2) { // Normal keys
                QString text = shiftActive ? labels[0]->text() : labels[1]->text();

                if (capsLockActive) {
                    text = text.toUpper();
                } else {
                    text = text.toLower();
                }

                appendText(text);
            }

            return true;
        }
    }
    return QWidget::eventFilter(obj, event);
}

void Keyboard::appendText(const QString &text)
{
    currentText += text;
    emit textEntered(currentText);
}

void Keyboard::setText(const QString &text)
{
    currentText = text;
}

void Keyboard::deleteLastCharacter()
{
    if (!currentText.isEmpty()) {
        currentText.chop(1);
        emit textEntered(currentText);
    }
}

void Keyboard::toggleShift()
{
    shiftActive = !shiftActive;
    QString color = shiftActive ? "#1c64ff" : "#abb2c1";
    for (QFrame *frame : shiftFrames) {
        frame->setStyleSheet("background-color: " + color + ";");
    }
}

void Keyboard::toggleCapsLock()
{
    capsLockActive = !capsLockActive;

    QList<QFrame *> frames = findChildren<QFrame *>();
    for (QFrame *frame : frames) {
        QList<QLabel *> labels = frame->findChildren<QLabel *>();
        if (labels.size() == 2) {
            labels[0]->setText(capsLockActive ? labels[0]->text().toUpper() : labels[0]->text().toLower());
            labels[1]->setText(capsLockActive ? labels[1]->text().toUpper() : labels[1]->text().toLower());
        }
    }
}
