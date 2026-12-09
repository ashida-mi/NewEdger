#include "lenseditor.h"
#include "ui_lens_2d_editor.h"
#include "clickablelabel.h"
#include "../utils/lensdatahandler.h"
#include "../utils/mecha_action.h"
#include "../global.h"
#include "../utils/lensdatahandler3d.h"
#include "../gui/toastwidget.h"

// Constructor implementation
LensEditor::LensEditor(QWidget *parent) : QWidget(parent)
{
    numpadPopup = new NumpadPopup(this, this); // First arg is INumpadContext*, second is QWidget* parent
    ui = new Ui::Lens2dEditor();
    ui->setupUi(this);

    // Define the circular pattern for input elements
    input_elements = {ui->right_height_input,
                      ui->left_height_input,
                      ui->pd_input,
                      ui->right_pd_input,
                      ui->left_pd_input,
                      ui->dbl_input  };

    connect(ui->lens_types, &CustomLabel::mousePressed, this, &LensEditor::showLensTypes);

    connect(ui->lens_2d_preview, &Lens2DViewer::ftHeightUpdated, this, [=](int side, QPoint pt) {
        if(side == Side::Right) {
            ui->r_ft_h_size_adjuster_btn->move(pt.x() - ui->r_ft_h_size_adjuster_btn->width() - 10, pt.y() - ui->r_ft_h_size_adjuster_btn->height() / 2);
        } else {
            ui->l_ft_h_size_adjuster_btn->move(pt.x() + 10, pt.y() - ui->r_ft_h_size_adjuster_btn->height() / 2);
        }
    });

    connect(ui->lens_2d_preview, &Lens2DViewer::pdUpdated, this, [=](QPoint rpt, QPoint lpt, QPoint bpt) {
        //ui->rpd_size_adjuster_btn->move(rpt.x() - ui->rpd_size_adjuster_btn->width() / 2, rpt.y() - ui->rpd_size_adjuster_btn->height() - 5);
        //ui->lpd_size_adjuster_btn->move(lpt.x() - ui->lpd_size_adjuster_btn->width() / 2, lpt.y() - ui->lpd_size_adjuster_btn->height() - 5);
        //ui->pd_size_adjuster_btn->move(bpt.x() - ui->pd_size_adjuster_btn->width() / 2, bpt.y() + 5);
        //位置調整 20260107
        ui->rpd_size_adjuster_btn->move(rpt.x() - ui->rpd_size_adjuster_btn->width() / 2, rpt.y() - ui->rpd_size_adjuster_btn->height() + 15);
        ui->lpd_size_adjuster_btn->move(lpt.x() - ui->lpd_size_adjuster_btn->width() / 2, lpt.y() - ui->lpd_size_adjuster_btn->height() + 15);
        ui->pd_size_adjuster_btn->move(bpt.x() - ui->pd_size_adjuster_btn->width() / 2, bpt.y() - 2);
    });

    connect(ui->lens_2d_preview, &Lens2DViewer::dblUpdated, this, [=](QPoint dblPt) {
        ui->dbl_size_adjuster_btn->move(dblPt.x() - ui->rpd_size_adjuster_btn->width() / 2, dblPt.y() + 5);
    });

    ui->len_shape_edit_btn->setAttribute(Qt::WA_Hover);
    ui->len_shape_edit_btn->setCursor(Qt::PointingHandCursor);
    connect(ui->len_shape_edit_btn, &QPushButton::clicked, this, &LensEditor::editShapeBtnPressed);
    // //スタイルシート（StyleSheet）を使ってボタン自体に右側のマージンを持たせる
    //ui->len_shape_edit_btn->setStyleSheet("CustomLabel { margin-right: 0px;  margin-bottom: 0px;}");

    ui->switch_frame_optical_center->setAttribute(Qt::WA_Hover);
    ui->switch_frame_optical_center->setCursor(Qt::PointingHandCursor);
    connect(ui->switch_frame_optical_center, &CustomLabel::mousePressed, this, &LensEditor::onSwitchOpticalFrameCenter);

    //ui->len_pd_ep_btn->setAttribute(Qt::WA_Hover);
    //ui->len_pd_ep_btn->setCursor(Qt::PointingHandCursor);
    for (int i = 0; i < input_elements.count(); i++) {
        connect(input_elements[i], &CustomLabel::mousePressed, this, &LensEditor::showNumpad);
    }

    // Tap FTHeight->PDHeight->EPHeight->FTHeight layout
    connect(ui->lbl_r_height, &ClickableLabel::mousePressed, this, &LensEditor::switchHeightLayout);
    connect(ui->lbl_l_height, &ClickableLabel::mousePressed, this, &LensEditor::switchHeightLayout);
 }

void LensEditor::onSwitchOpticalFrameCenter()
{
    Global::isFrameCenterMode = !Global::isFrameCenterMode; sendPassiveMode();
    updateUiState();
    qDebug() << "isFrameCenterMode:" << Global::isFrameCenterMode;
    if(Global::isFrameCenterMode){
        toast("光芯に切り替えました", this);
    }
    else{
        toast("枠芯に切り替えました", this);
    }
}

void LensEditor::switchHeightLayout() {
    if (displayMode != ShowMode::FrameEditMode) return;

    Global::showHeightType = (ShowHeightType)((Global::showHeightType + 1) % 3);

    updateUiState();
}

void LensEditor::showLensTypes() {

    static QVector<Option> options;
    if (options.size() == 0) {
        QDir dir(":/images/Lens Types");
        QStringList fileList = dir.entryList(QDir::Files);
        //QVector<Option> options; バグなので削除
        for (const QString &fileName : fileList) {
            Option item;
            item.name = fileName.section('.', 0, 0);
            item.image = dir.filePath(fileName);
            options.append(item);
        }
    }

    PixmapDropdown *dropdown = new PixmapDropdown(ui->lens_types, this, options);
    QPoint buttonPos = ui->lens_types->mapToGlobal(QPoint(0, 0));
    dropdown->adjustPosition(buttonPos, ui->lens_types->size(), this);
    connect(dropdown, &PixmapDropdown::optionSelected, this, &LensEditor::onOptionSelected);
    dropdown->exec();
}

void LensEditor::onOptionSelected(const Option &option)
{
    PixmapDropdown *curDropDown = qobject_cast<PixmapDropdown *>(sender());
    if(curDropDown->getInitiatorName() == ui->lens_types->objectName()) {
        qDebug() << "Lens type selected:" << option.name;
        Global::isFrameCenterMode = (option.name != "1"); sendPassiveMode();
        updateUiState();
        ui->switch_frame_optical_center->setDisabled(Global::isFrameCenterMode);
    //    ui->len_pd_ep_btn->setDisabled(Global::isFrameCenterMode);
    }
}

///
/// \brief Shapeデータのインスタンスを生成する
/// DBからShapeデータ を選択したときに MainWindow::onSelectedJob()から１回呼ばれる
/// \param vcaText
/// \param mode
///
void LensEditor::initData(const QString &vcaText, ShowMode mode)
{
    qDebug() << "LensEditor::initData()";
    LensDataHandler::loadNewData(vcaText);
    showFrameParams();
    setDisplayMode(mode);
}

void LensEditor::setDisplayMode(ShowMode mode, Side sides)
{
    displayMode = mode;
    displaySides = sides;
    ui->lens_2d_preview->setDisplayMode(mode, sides);
    updateUiState();
}

///
/// \brief Shapeデータを選択したとき＆2Dの設定を変更したときここを実行
///
void LensEditor::updateUiState()
{
//    try {
        ui->lens_2d_preview->drawView();
        if (displayMode != ShowMode::PreviewMode) {
            bool isShapeEditMode = (displayMode == ShowMode::ShapeEditMode);
            ui->len_shape_edit_btn->setVisible(true);
            ui->switch_frame_optical_center->setDisabled(isShapeEditMode);
            ui->len_shape_edit_btn->setDisabled(isShapeEditMode);
        }

        for (QLabel *input_label : this->input_elements) {
            QWidget *parent_widget = input_label->parentWidget()->parentWidget();
            parent_widget->setVisible(displayMode == ShowMode::FrameEditMode);
        }

        //ui->len_pd_ep_btn->setEnabled(Global::isFrameCenterMode && displayMode == ShowMode::FrameEditMode);
        //ui->len_pd_ep_btn->setText(ui->len_pd_ep_btn->isEnabled() ? "PD/EP" : "");

        if (displayMode == ShowMode::FrameEditMode) {
            ui->switch_frame_optical_center->setPixmap(
                QPixmap(!Global::isFrameCenterMode ? ":/images/lens_switch_optical_center.png" : ":/images/lens_switch_frame_center.png"));

            //表示の更新と同時に★★メカに送信★★
            for (int side = Side::Right; side <= Side::Left; side++) {
                //右と左を実行
                QLabel *inputLabel = ((side == Side::Right) ? ui->right_height_input : ui->left_height_input);
                QLabel *titleLabel = ((side == Side::Right) ? ui->lbl_r_height : ui->lbl_l_height);

                switch (Global::showHeightType) {
                case ShowFTHeight:
                    inputLabel->setText(STRF1(DATA_2D->ftHeights[side]));
                    sendFtHeight((Side)side);   //メカに送信
                    qDebug() << "FTHeight:" << STRF1(DATA_2D->ftHeights[side]) <<  ((side == Side::Right) ? "(R)" : "(L)");
                    titleLabel->setText("FTHeight");
                    break;
                case ShowPDHeight:
                    inputLabel->setText(STRF1(DATA_2D->pdHeights[side]));
                    sendPdHeight((Side)side);   //メカに送信
                    qDebug() << "PDHeight:" << STRF1(DATA_2D->pdHeights[side]) <<  ((side == Side::Right) ? "(R)" : "(L");
                    titleLabel->setText("PDHeight");
                    break;
                case ShowEPHeight:
                    inputLabel->setText(STRF1(DATA_2D->epHeights[side]));
                    sendEpHeight((Side)side);   //メカに送信
                    qDebug() << "EPHeight(DT):" << STRF1(DATA_2D->epHeights[side]) <<  ((side == Side::Right) ? "(R)" : "(L)");
                    titleLabel->setText("EPHeight");
                    break;
                }
                //mecha_value_parameter(side == Side::Right ? ValueR_PD : ValueL_PD,  DATA_2D->pupilDistances[side]);
                //mecha_value_parameter(side == Side::Right ? ValueR_EPD : ValueL_EPD,  DATA_2D->pupilDistances[side]);
                qDebug() << "(E)PD:" << STRF1(DATA_2D->pupilDistances[side]) << ((side == Side::Right) ? "(R)" : "(L)");
            }
        }
    // } catch (int e) {
    //     qDebug() << "updateUiState Error!!!";
    // }
    //  qDebug() << "-------------------------------";
    //  qDebug() << "FittingHt:" << STRF1(DATA_2D->ftHeights[Side::Right]) << STRF1(DATA_2D->ftHeights[Side::Left]);
    //  qDebug() << "PDHeight :" << STRF1(DATA_2D->pdHeights[Side::Right]) << STRF1(DATA_2D->pdHeights[Side::Left]);
    //  qDebug() << "dDT(epHt):" << STRF1(DATA_2D->epHeights[Side::Right]) << STRF1(DATA_2D->epHeights[Side::Left]);
    //  qDebug() << "HBOX     :" << STRF1(DATA_2D->lensOrgArea[Side::Right].width() / 100) << STRF1(DATA_2D->lensOrgArea[Side::Left].width() / 100);
    //  qDebug() << "VBOX     :" << STRF1(DATA_2D->lensOrgArea[Side::Right].height() / 100) << STRF1(DATA_2D->lensOrgArea[Side::Left].height() / 100);
    //  qDebug() << "FPD      :" << STRF1(DATA_2D->FPD);
    //  qDebug() << "DBL      :" << STRF1(DATA_2D->DBL);
    //  qDebug() << "--------------------------------";
        // ui->shape_edit_frame->setVisible(true);
        // ui->len_shape_edit_btn->setVisible(true);
        // ui->shape_edit_frame->move(50,400);

}

void LensEditor::updatePDValues(QLabel *targetInput)
{
    if (targetInput->objectName() == ui->pd_input->objectName()) {
        this->updatePDValues(); //これが例外になっているわけではない
    }

    if (targetInput->objectName() == ui->left_pd_input->objectName() ||
        targetInput->objectName() == ui->right_pd_input->objectName()) {
        this->updateTotalPDValue();
    }

    displayMode = ShowMode::FrameEditMode;
    displaySides = Side::RightAndLeft;
    updateUiState();     //例外が発生するみたいなのでtry cath入れた
}

void LensEditor::showFrameParams()
{
    ui->dbl_input->setText(STRF1(DATA_2D->DBL));
    ui->pd_input->setText(STRF1(DATA_2D->pupilTotalDistance));
    ui->right_pd_input->setText(STRF1(DATA_2D->pupilDistances[Side::Right]));
    ui->left_pd_input->setText(STRF1(DATA_2D->pupilDistances[Side::Left]));
    ui->right_height_input->setText(STRF1(DATA_2D->ftHeights[Side::Right]));
    ui->left_height_input->setText(STRF1(DATA_2D->ftHeights[Side::Left]));
}

// Implementation of updatePDValues
void LensEditor::updatePDValues()
{
    try {
        float totalPd = ui->pd_input->text().toFloat() / 2;
        QString total_pd_str = STRF1(totalPd);
        ui->left_pd_input->setText(total_pd_str);
        ui->right_pd_input->setText(total_pd_str);
    } catch (int e) {
        qDebug() << "updatePDValues Error!!!";
    }
}

// Implementation of updateTotalPDValue
void LensEditor::updateTotalPDValue()
{
    try {
        QString leftPd = ui->left_pd_input->text();
        QString rightPd = ui->right_pd_input->text();
        QString pd = STRF1(leftPd.toDouble() + rightPd.toDouble());
        ui->pd_input->setText(pd);
    } catch (int e) {
        qDebug() << "updateTotalPDValue Error!!!";
    }
}
// Implementation of highlightInputElement
void LensEditor::highlightInputElement(QWidget *element)
{
    QWidget *parent = element->parentWidget();
    if (parent->isEnabled()) {
        parent->setStyleSheet("CustomLabel{background-color: #01C37C}");
    }
}

// Implementation of removeHighlight
void LensEditor::removeHighlight(QWidget *element)
{
    QWidget *parent = element->parentWidget();
    if (parent->isEnabled()) {
        parent->setStyleSheet("");
    }
}

// Implementation of showNumpad
void LensEditor::showNumpad()
{
    CustomLabel *label = static_cast<CustomLabel *>(sender());
    numpadPopup->setLabel(label);
}

// Implementation of switch next input
void LensEditor::handleNextInput()
{
    int idx = input_elements.indexOf(numpadPopup->activeLabel);

    // Move to the next element in a circular pattern
    idx = (idx + 1) % input_elements.length();
    numpadPopup->setLabel(input_elements[idx]);
}

