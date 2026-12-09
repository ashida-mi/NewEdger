#ifndef LENSEDITOR_H
#define LENSEDITOR_H

#include "../global.h"
#include "numpadpopup.h"
#include "pixmapdropdown.h"

namespace Ui
{
    class Lens2dEditor;
}

class LensEditor : public QWidget, public INumpadContext
{
    Q_OBJECT

    static const bool SHOW_NUMPAD = 1;
    static const bool PL_BORDER = 0;

public:
    // Constructor with default parent and vca_text parameters
    explicit LensEditor(QWidget *parent);
    NumpadPopup *numpadPopup;

    // Slot for handling click on edit mode inner frame arrow with optional center_x and image_width parameters
    void onClickEditModeInnerFrameArrow(const QString &caller_id = "", int center_x = 0, int image_width = 0);

    void updateUiState();
    // Method to initialize components
    void showFrameParams();

    // Method to update PD (pupillary distance) values
    void updatePDValues();

    // Method to update the total PD
    void updateTotalPDValue();

    void highlightInputElement(QWidget*) override;
    void removeHighlight(QWidget *) override;
    void updatePDValues(QLabel *) override;
    void handleNextInput() override;

    // Method to show a numpad popup
    void showNumpad();

    // Method to handle numpad input with provided text
    void handle_numpad_input(const QString &text);


    void onSwitchOpticalFrameCenter();

    void setDisplayMode(ShowMode mode, Side sides = Side::RightAndLeft);

    void initData(const QString &vcaText, ShowMode mode);
    void showLensTypes();
    void onOptionSelected(const Option &option);

    void switchHeightLayout();

private:
    Ui::Lens2dEditor *ui;
    QVector<CustomLabel *> input_elements;

    int displaySides = 0;
    int displayMode = 0;

signals:
Q_SIGNALS:
    void editShapeBtnPressed();
};

#endif // LENSEDITOR_H
