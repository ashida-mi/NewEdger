#ifndef CLICKABLELABELH_H
#define CLICKABLELABELH_H

#include <QtWidgets>

class ClickableLabel : public QLabel
{
    Q_OBJECT
signals:
    void mousePressed(const QPoint &);
    void textChanged(const QString &text);
public:
    ClickableLabel(QWidget *parent = nullptr);
    ClickableLabel(const QString &text, QWidget *parent = nullptr);
    void setText(const QString&);
protected:
    void mousePressEvent(QMouseEvent *ev);
};
#endif
