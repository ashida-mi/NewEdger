#include "clickablelabel.h"

ClickableLabel::ClickableLabel(QWidget *parent) : QLabel(parent) {}

ClickableLabel::ClickableLabel(const QString &text, QWidget *parent) : QLabel(text, parent) {}

void ClickableLabel::setText(const QString &text)
{
    if(text != this->text()) {
        QLabel::setText(text);
        emit textChanged(text);
    }
}

void ClickableLabel::mousePressEvent(QMouseEvent *ev)
{
    emit mousePressed(ev->pos());
}


