#include "customlabel.h"

CustomLabel::CustomLabel(QWidget *parent) : QLabel(parent) {}

CustomLabel::CustomLabel(const QString &text, QWidget *parent) : QLabel(text, parent) {}

void CustomLabel::setText(const QString &text)
{
    if(text != this->text()) {
        QLabel::setText(text);
        emit textChanged(text);
    }
}

void CustomLabel::mousePressEvent(QMouseEvent *ev)
{
    emit mousePressed(ev->pos());
}
