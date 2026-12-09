#include "numpadpopup.h"
#include "../utils/lensdatahandler.h"
#include "../utils/mecha_action.h"
#include "numpad.h"
#include "customlabel.h"

NumpadPopup::NumpadPopup(INumpadContext *context, QWidget *parent)
    : QDialog(parent), context(context), activeLabel(nullptr), singleLabel(nullptr)
{
    setWindowFlags(windowFlags());
    setWindowModality(Qt::ApplicationModal);

    const int w = 300, h = 200;
    resize(w, h);
    setFixedSize(w, h);

    numpad = new Numpad(this);
    QVBoxLayout *layout = new QVBoxLayout();
    layout->addWidget(numpad);
    setLayout(layout);

    connect(numpad, &Numpad::nextInput, this, [context]() { if (context) context->handleNextInput(); });
    connect(numpad, &Numpad::numberChanged, this, &NumpadPopup::onNumberChanged);

    setWindowTitle("Numpad");
}

void NumpadPopup::closeEvent(QCloseEvent *event)
{
    if (activeLabel) {
        if (context) context->removeHighlight(activeLabel);
        activeLabel = nullptr;
    }

    if(singleLabel) {
        if (context) context->removeHighlight(singleLabel);
        singleLabel = nullptr;
    }
    QDialog::closeEvent(event);
}

void NumpadPopup::setLabel(CustomLabel *label)
{
    if (activeLabel)
        if (context) context->removeHighlight(activeLabel);

    //setWindowTitle(label->objectName());
    activeLabel = label;
    if (context) context->highlightInputElement(label);
    numpad->setCurrentText("");
    //numpad->setCurrentText(activeLabel->text());

    setFocus();
    exec();
}

void NumpadPopup::setSizeAdjuster(QString title, double value, CustomLabel *label)
{
    activeLabel = nullptr;
    singleLabel = label;
    if (context) context->highlightInputElement(label);
    numpad->setCurrentText("");

    setFocus();
    exec();
}

void NumpadPopup::onNumberChanged(const QString &numStr)
{
    if (activeLabel) {
        activeLabel->setText(numStr.isEmpty() ? "0" : numStr);
        double newVal = numStr.toDouble();
        QString targetInputName = activeLabel->objectName();
        Side side = targetInputName.startsWith("right") ? Side::Right : Side::Left;

        if (targetInputName == "right_height_input" || targetInputName == "left_height_input") {
            if (Global::showHeightType == ShowFTHeight || Global::showHeightType == ShowPDHeight) {
                DATA_2D->ftHeights[side] = newVal; sendFtHeight(side);
            } else  { // Global::showHeightType == EPHeight
                double change = newVal - DATA_2D->epHeights[side];
                DATA_2D->epHeights[side] = newVal; sendEpHeight(side);
                DATA_2D->ftHeights[side] += change; sendFtHeight(side);
            }
        } else if (targetInputName == "right_pd_input" || targetInputName == "left_pd_input") {
            DATA_2D->pupilDistances[side] = newVal; sendPupilDistance(side);
        } else if (targetInputName == "pd_input") {
            DATA_2D->pupilTotalDistance = newVal;
            DATA_2D->pupilDistances[Side::Right] = DATA_2D->pupilDistances[Side::Left] = newVal / 2; sendPupilDistance(side);
        } else if (targetInputName == "dbl_input") {
            DATA_2D->DBL = newVal;
        }

        if (context) context->updatePDValues(activeLabel);
    } else {
        if (context) context->updateAdjustSize(numStr.toDouble());
    }
}

void NumpadPopup::focusOutEvent(QFocusEvent *)
{
    //QDialog::close();
}

void NumpadPopup::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        close();
    }
}

void NumpadPopup::changeEvent(QEvent *event) {
    if (!isActiveWindow()) {
        return;
    }

    QDialog::changeEvent(event); // Call base class implementation}
}
