#ifndef NUMPAD_H
#define NUMPAD_H

#include <QWidget>
#include <QLabel>
#include <QEvent>
#include <QMouseEvent>
#include <QSignalMapper>
#include <QSignalMapper>

namespace Ui
{
    class Numpad;
}

class Numpad : public QWidget
{
    Q_OBJECT

public:
    explicit Numpad(QWidget *parent = nullptr);
    ~Numpad();

    void setCurrentText(const QString &text);

signals:
    void numberChanged(const QString &text);
    void nextInput();

private:
    Ui::Numpad *ui;

    void enableClickOnLabels();
    void valueChange(QString, QString addText = "");
    bool eventFilter(QObject *obj, QEvent *event) override;
};

#endif // NUMPAD_H

