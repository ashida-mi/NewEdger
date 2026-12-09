#ifndef NUMPADPOPUP_H
#define NUMPADPOPUP_H

#pragma once

#include <QDialog>
#include <QVBoxLayout>
#include <QLabel>
#include "numpad.h"
#include "customlabel.h"

class INumpadContext
{
public:
    virtual ~INumpadContext() {}
    virtual void removeHighlight(QWidget *) {}
    virtual void highlightInputElement(QWidget *) {}
    virtual void updatePDValues(QLabel *) {}
    virtual void updateAdjustSize(double value) { Q_UNUSED(value) }
    virtual void handleNextInput() {}
};

class NumpadPopup : public QDialog
{
    Q_OBJECT
public:
    explicit NumpadPopup(INumpadContext *context, QWidget *parent);
    void setLabel(CustomLabel *label);
    void setSizeAdjuster(QString title, double value, CustomLabel *label = nullptr);
    void onNumberChanged(const QString &str);

    CustomLabel *activeLabel;
    CustomLabel *singleLabel;
    Numpad *numpad = nullptr;

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    INumpadContext *context;
};

#endif
