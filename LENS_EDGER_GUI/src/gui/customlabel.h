#ifndef CUSTOMLABEL_H
#define CUSTOMLABEL_H

#include <QtWidgets>

class CustomLabel : public QLabel
{
    Q_OBJECT
signals:
    void mousePressed(const QPoint &);
    void textChanged(const QString &text);
public:
    CustomLabel(QWidget *parent = nullptr);
    CustomLabel(const QString &text, QWidget *parent = nullptr);
    void setText(const QString&);
protected:
    void mousePressEvent(QMouseEvent *ev);
};

#endif
