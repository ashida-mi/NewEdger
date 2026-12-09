#include <QPushButton>
#include <QScrollArea>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <memory>
#include <vector>

#include "ui_toolproperty.h"
#include "tool.h"
#include "customlabel.h"
#include "numpadpopup.h"
#include "alignmentdlg.h"
#include "../utils/utils.h"
#include "../utils/tooldb.h"
#include "../utils/alignmentdb.h"
#include "../mecha/cmif.h"
#include "../mecha/mecha.h"

#define ROW_HEIGHT 50

QPair<enum value_parameter, enum value_parameter> getAlignmentIndices(const QString& toolName);

///
/// \brief ツール名→砥石番号(1〜9)の変換。alignment.json の Wheel*_Select/Xoffset/Zoffset キーに対応する
/// \return 1〜9。不明なツール名のときは 0
///
static int wheelNoFromToolName(const QString& toolName)
{
    static const QStringList wheelNames = {
        "Plastic Roughing",  //Wheel1
        "Glass Roughing",    //Wheel2
        "Finish: V bevel",   //Wheel3
        "Finish: Flat",      //Wheel4
        "Polish: V bevel",   //Wheel5
        "Polish: Flat",      //Wheel6
        "Groove",            //Wheel7
        "Safety: Lower",     //Wheel8
        "Safety: Upper"      //Wheel9
    };
    return wheelNames.indexOf(toolName) + 1;
}

///
/// \brief 砥石を使う(true)か使わないか(false)を alignment.json の Wheel*_Select から読む
///
static bool isWheelSelected(const QString& toolName)
{
    int wheelNo = wheelNoFromToolName(toolName);
    if (wheelNo < 1) return false;
    return ALIGMENT_DB->get(Wheel1_Select + (wheelNo - 1)) != 0.0f;
}

ToolView::ToolView(QWidget *parent)
    : QWidget{parent}
{
    ui = new Ui::Tool();
    ui->setupUi(this);

    QFont font;
    font.setPointSize(10);
    ui->tools_table->setFont(font);

    QHeaderView *header = ui->tools_table->horizontalHeader();
    header->setFixedHeight(ROW_HEIGHT);
    ui->tools_table->setColumnWidth(0, 60);
    ui->tools_table->setColumnWidth(1, 450);
    ui->tools_table->setColumnWidth(2, 100);
    ui->tools_table->setColumnWidth(3, 200);
    header->setStretchLastSection(true);

    connect(ui->return_btn, &CustomLabel::mousePressed, this, &ToolView::onReturnBtnPressed);
    connect(ui->add_tool_btn, &CustomLabel::mousePressed, this, [=]() {});
    ui->add_tool_btn->setVisible(false);
    ui->tools_table->setFocusPolicy(Qt::NoFocus);

    //テーブルの行をクリックしたら詳細設定できるように仕掛け中・・・
    //connect(ui->tools_table, &QTableWidget::itemClicked, this, &ToolView::onToolChanged);

    loadToolsData();
}

//テーブルの行をクリックしたら詳細設定できるように仕掛け中・・・
// void ToolView::onToolChanged(QTableWidgetItem *item)
// {
//      int row = item->row();
//     qDebug() << "onToolChanged:" << row << item->text();;
// }


///
/// \brief ToolView::自動時に１回だけ実行される（TOOL画面の初期化）
///
void ToolView::loadToolsData(){
    data = TOOL_DB->getRecords();
    ui->tools_table->setRowCount(0);  

    QStringList headerList = TOOL_DB->headers;
    for(int rowIdx = 0; rowIdx < data.size(); rowIdx++) {
        ui->tools_table->insertRow(rowIdx);

        // Auto-generate "No." column
        QTableWidgetItem *noItem = new QTableWidgetItem(QString::number(rowIdx + 1));
        noItem->setTextAlignment(Qt::AlignCenter);
        ui->tools_table->setItem(rowIdx, 0, noItem);

        QJsonObject record = data[rowIdx].toObject();
        bool isNoTool = !isWheelSelected(record["toolName"].toString());
        // Fill table with record data
        for(int keyIdx = 1; keyIdx < headerList.size(); keyIdx++) {
            QString value = record[headerList[keyIdx]].toString();
            QString subTitle = "";
            if (headerList[keyIdx] == "toolName") {
                if(value ==  "Safety: Lower"){
                    subTitle = " (Front Edge) ";
                }
                else if (value == "Safety: Upper"){
                    subTitle = " (Rear Edge) ";
                }
                QTableWidgetItem *item = new QTableWidgetItem(isNoTool ? "No" : value + subTitle);
                item->setTextAlignment(Qt::AlignCenter);
                item->setFlags(Qt::ItemIsEnabled);
                ui->tools_table->setItem(rowIdx, keyIdx, item);
            } else if (headerList[keyIdx] == "image") {
                // Handle image column
                QLabel *toolImage = new QLabel();
                value = value.replace(":", "_");
                toolImage->setPixmap(QPixmap(QString(":/images/Tools/%1.png").arg(value)).scaled(ROW_HEIGHT - 15, ROW_HEIGHT - 15, Qt::KeepAspectRatioByExpanding));
                toolImage->setAlignment(Qt::AlignHCenter);
                toolImage->setAttribute(Qt::WA_TranslucentBackground);
                ui->tools_table->setCellWidget(rowIdx, keyIdx, toolImage);
                continue;
            } else if (headerList[keyIdx] == "counts") {
                QWidget *containerWidget = new QWidget();
                containerWidget->setProperty("class", "counts");

                QVBoxLayout *layout = new QVBoxLayout(containerWidget);
                layout->setProperty("class", "counts");

                QProgressBar* countsBar = new QProgressBar();
                countsBar->setTextVisible(false);
                countsBar->setRange(0, 30000);
                countsBar->setValue(value.toInt()); // Set initial value

                QLabel *valueLabel = new QLabel(value);
                valueLabel->setAlignment(Qt::AlignCenter);
                valueLabel->setObjectName("ProgressValueLabel");

                layout->addWidget(countsBar);
                layout->addWidget(valueLabel);

                ui->tools_table->setCellWidget(rowIdx, keyIdx, containerWidget);
                setBarClassName(countsBar, value.toInt());
            } else {
                QTableWidgetItem *item = new QTableWidgetItem(value);
                item->setTextAlignment(Qt::AlignCenter);
                item->setFlags(Qt::ItemIsEnabled);
                ui->tools_table->setItem(rowIdx, keyIdx, item);
            }            
        }
        CustomLabel *detailButton = new CustomLabel();
        detailButton->setPixmap(QPixmap(QString(":/images/Tools/Details.png")).scaled(ROW_HEIGHT - 15, ROW_HEIGHT - 15, Qt::KeepAspectRatioByExpanding));
        detailButton->setAlignment(Qt::AlignCenter);
        detailButton->setAttribute(Qt::WA_TranslucentBackground);
        ui->tools_table->setCellWidget(rowIdx, 5, detailButton);
        connect(detailButton, &CustomLabel::mousePressed, this, [=]() {  openDetails(record["toolName"].toString()); });
        ui->tools_table->setRowHeight(rowIdx, ROW_HEIGHT);
    }
}

void ToolView::setBarClassName(QProgressBar* bar, int value) {
    QString color;
    if(value < 25000) {
        bar->setProperty("class", "progressBarGreen");
    } else if(value < 29000) {
        bar->setProperty("class", "progressBarYellow");
    } else {
        bar->setProperty("class", "progressBarRed");
    }
}

void ToolView::showNumpad(NumpadPopup *numpadPopup)
{
    CustomLabel *label = static_cast<CustomLabel *>(sender());
    numpadPopup->setLabel(label);
}

///
/// \brief 材質ごとの加工条件ダイアログ（ツール画面の「Set Params」）
///  粗砥石      : 周回ごとの行（B-axis speed rpm / Feed mm/cycle / Volume max mm3）。＋−で行を増減 → 行数が周回数
///  仕上げ・溝・面取り : B-Axis Speed(rpm) / Feed(mm)/cycle
///  鏡面        : Feed(mm)/cycle / Allowance / Times
///  値は tools.json の details.materials.<材質> に保存し、ツールパス計算(utils/toolcutparam.h)で使う
///
void ToolView::openProperties(Ui::Detail* detailUi, const QString& toolName)
{
    Q_UNUSED(detailUi);
    QPushButton *btn = static_cast<QPushButton *>(sender());
    QString materialType = btn->objectName().mid(4);
    const bool isRough = (toolName == "Plastic Roughing" || toolName == "Glass Roughing");
    //仕上げ・溝・面取りは B-Axis Speed / Feed の2つ（溝に RPM / Allowance / Times は不要）
    const bool isFinish = (toolName == "Finish: V bevel" || toolName == "Finish: Flat" || toolName == "Groove" ||
                           toolName == "Safety: Lower" || toolName == "Safety: Upper");
    const int lapMax = ROUGH_COUNT_MAX;

    auto *dlg = new QDialog((QWidget*)(btn->parent()));
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle("Parameters for material " + materialType);
    NumpadPopup *numpadPopup = new NumpadPopup(nullptr, dlg);

    QJsonObject details = TOOL_DB->getToolDetails(toolName);
    QJsonObject material = details["materials"].toObject()[materialType].toObject();

    //数値入力欄（タッチでテンキー）
    auto makeInput = [=](double v) {
        CustomLabel *in = new CustomLabel(dlg);
        in->setText(STR(v));
        in->setAlignment(Qt::AlignCenter);
        in->setFixedSize(isRough ? 75 : 220, 26);
        in->setStyleSheet("background:white; border:1px solid #a0a0a0; border-radius:3px;");
        connect(in, &CustomLabel::mousePressed, this, [=]() { numpadPopup->setLabel(in); });
        return in;
    };

    QVBoxLayout *root = new QVBoxLayout(dlg);
    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, dlg);
    connect(buttons, &QDialogButtonBox::rejected, dlg, &QDialog::reject);

    if (isRough) {
        //===== 粗砥石: 周回ごとの行 =====
        dlg->setFixedSize(820, 360);
        //1周の時間の範囲(秒) 0=制限なし。回数Autoで max>0 なら全周回が max 以下になる回数にする
        //  Soft: max = ソフトモードのときの max（0 = 通常と同じ）
        CustomLabel *lapMinIn  = makeInput(material["lap_min_s"].toDouble());
        CustomLabel *lapMaxIn  = makeInput(material["lap_max_s"].toDouble());
        CustomLabel *lapSoftIn = makeInput(material["lap_max_s_soft"].toDouble());
        QHBoxLayout *lt = new QHBoxLayout();
        lt->addWidget(new QLabel("Lap time  min", dlg));
        lt->addWidget(lapMinIn);
        lt->addWidget(new QLabel("max", dlg));
        lt->addWidget(lapMaxIn);
        lt->addWidget(new QLabel("s", dlg));
        lt->addSpacing(30);
        lt->addWidget(new QLabel("Soft: max", dlg));
        lt->addWidget(lapSoftIn);
        lt->addWidget(new QLabel("s", dlg));
        lt->addStretch();
        root->addLayout(lt);
        root->addSpacing(10);

        QLabel *h1 = new QLabel("B-axis speed", dlg);
        QLabel *h2 = new QLabel("Feed mm/cycle", dlg);
        QLabel *h3 = new QLabel("Volume max mm³", dlg);
        QLabel *h4 = new QLabel("Soft: Feed", dlg);
        QLabel *h5 = new QLabel("Soft: Volume max", dlg);
        for (QLabel *h : {h1, h2, h3, h4, h5}) h->setAlignment(Qt::AlignCenter);
        QPushButton *minusBtn = new QPushButton("−", dlg);
        QPushButton *plusBtn  = new QPushButton("+", dlg);
        minusBtn->setFixedSize(30, 30);
        plusBtn->setFixedSize(30, 30);
        QHBoxLayout *hb = new QHBoxLayout();
        hb->addSpacing(30);
        hb->addWidget(h1, 1);
        hb->addWidget(h2, 1);
        hb->addWidget(h3, 1);
        hb->addWidget(h4, 1);
        hb->addWidget(h5, 1);
        hb->addWidget(minusBtn);
        hb->addWidget(plusBtn);
        root->addLayout(hb);

        QWidget *rowsW = new QWidget(dlg);
        QVBoxLayout *rowsL = new QVBoxLayout(rowsW);
        rowsL->setContentsMargins(0, 0, 0, 0);
        rowsL->addStretch();
        QScrollArea *scroll = new QScrollArea(dlg);
        scroll->setWidget(rowsW);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        root->addWidget(scroll, 1);

        //行 = { 行ウィジェット, rpm, feed, volume, ソフトの feed, volume }（最大 ROUGH_COUNT_MAX 行）
        struct LapRow { QWidget *w; CustomLabel *rpm, *feed, *vol, *feedSoft, *volSoft; };
        auto rows = std::make_shared<std::vector<LapRow>>();
        auto addRow = [=](double rpm, double feed, double vol, double feedSoft, double volSoft) {
            if ((int)rows->size() >= lapMax) return;
            QWidget *w = new QWidget(rowsW);
            QHBoxLayout *l = new QHBoxLayout(w);
            l->setContentsMargins(0, 2, 0, 2);
            QLabel *no = new QLabel(QString::number(rows->size() + 1), w);
            no->setFixedWidth(26);
            no->setAlignment(Qt::AlignCenter);
            LapRow r { w, makeInput(rpm), makeInput(feed), makeInput(vol), makeInput(feedSoft), makeInput(volSoft) };
            l->addWidget(no);
            l->addWidget(r.rpm);  l->addWidget(new QLabel("rpm", w));
            l->addWidget(r.feed); l->addWidget(new QLabel("mm/cycle", w));
            l->addWidget(r.vol);  l->addWidget(new QLabel("mm³", w));
            l->addWidget(r.feedSoft); l->addWidget(new QLabel("mm", w));
            l->addWidget(r.volSoft);  l->addWidget(new QLabel("mm³", w));
            l->addStretch();
            rowsL->insertWidget(rowsL->count() - 1, w);   //stretch の前に追加
            rows->push_back(r);
        };
        QJsonArray laps = material["laps"].toArray();
        if (laps.isEmpty()) {
            addRow(0, 0, 0, 0, 0);    //未設定: 1行（全部0 = 自動）
        } else {
            for (const QJsonValue &v : laps) {
                QJsonObject o = v.toObject();
                addRow(o["baxis_rpm"].toDouble(), o["feed"].toDouble(), o["volume_max"].toDouble(),
                       o["feed_soft"].toDouble(), o["volume_max_soft"].toDouble());
            }
        }
        connect(plusBtn, &QPushButton::clicked, dlg, [=]() {
            //新しい行は最後の行の値をコピー
            const LapRow &last = rows->back();
            addRow(last.rpm->text().toDouble(), last.feed->text().toDouble(), last.vol->text().toDouble(),
                   last.feedSoft->text().toDouble(), last.volSoft->text().toDouble());
        });
        connect(minusBtn, &QPushButton::clicked, dlg, [=]() {
            if (rows->size() <= 1) return;   //最低1周
            rows->back().w->deleteLater();
            rows->pop_back();
        });
        connect(buttons, &QDialogButtonBox::accepted, dlg, [=]() {
            QJsonArray out;
            for (const LapRow &r : *rows) {
                QJsonObject o;
                o["baxis_rpm"]  = r.rpm->text().toDouble();
                o["feed"]       = r.feed->text().toDouble();
                o["volume_max"] = r.vol->text().toDouble();
                o["feed_soft"]       = r.feedSoft->text().toDouble();
                o["volume_max_soft"] = r.volSoft->text().toDouble();
                out.append(o);
            }
            QJsonObject details = TOOL_DB->getToolDetails(toolName);
            QJsonObject materials = details["materials"].toObject();
            QJsonObject m = materials[materialType].toObject();
            m["laps"] = out;
            m["lap_min_s"]      = lapMinIn->text().toDouble();
            m["lap_max_s"]      = lapMaxIn->text().toDouble();
            m["lap_max_s_soft"] = lapSoftIn->text().toDouble();
            materials[materialType] = m;
            details["materials"] = materials;
            TOOL_DB->updateToolDetails(toolName, details, true);   //OKで保存
            dlg->accept();
        });
    } else if (isFinish) {
        //===== 仕上げ: B-Axis Speed / Feed =====
        dlg->setFixedSize(400, 230);
        QFormLayout *form = new QFormLayout();
        form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
        form->setVerticalSpacing(30);
        CustomLabel *bspd = makeInput(material["baxis_speed"].toDouble());
        CustomLabel *feed = makeInput(material["feed"].toDouble());
        form->addRow("B-Axis Speed", bspd);
        form->addRow("Feed(mm)/cycle", feed);
        root->addStretch();
        root->addLayout(form);
        root->addStretch();
        connect(buttons, &QDialogButtonBox::accepted, dlg, [=]() {
            QJsonObject details = TOOL_DB->getToolDetails(toolName);
            QJsonObject materials = details["materials"].toObject();
            QJsonObject m = materials[materialType].toObject();
            m["baxis_speed"] = bspd->text().toDouble();
            m["feed"]        = feed->text().toDouble();
            materials[materialType] = m;
            details["materials"] = materials;
            TOOL_DB->updateToolDetails(toolName, details, true);   //OKで保存
            dlg->accept();
        });
    } else {
        //===== 鏡面 =====
        dlg->setFixedSize(400, 260);
        QFormLayout *form = new QFormLayout();
        form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
        form->setVerticalSpacing(18);
        CustomLabel *feed  = makeInput(material["feed"].toDouble());
        CustomLabel *allow = makeInput(material["allowance"].toDouble());
        CustomLabel *times = makeInput(material["times"].toDouble());
        form->addRow("Feed(mm)/cycle", feed);
        form->addRow("Allowance", allow);
        form->addRow("Times", times);
        root->addLayout(form);
        root->addStretch();
        connect(buttons, &QDialogButtonBox::accepted, dlg, [=]() {
            QJsonObject details = TOOL_DB->getToolDetails(toolName);
            QJsonObject materials = details["materials"].toObject();
            QJsonObject m = materials[materialType].toObject();
            m["feed"]      = feed->text().toDouble();
            m["allowance"] = allow->text().toDouble();
            m["times"]     = (double)qRound(times->text().toDouble());
            materials[materialType] = m;
            details["materials"] = materials;
            TOOL_DB->updateToolDetails(toolName, details, true);   //OKで保存
            dlg->accept();
        });
    }
    QHBoxLayout *bb = new QHBoxLayout();
    bb->addStretch();
    bb->addWidget(buttons);
    bb->addStretch();
    root->addLayout(bb);

    dlg->exec();
}

void ToolView::updateDetailsUiVisible(Ui::Detail* detailUi, const QString& toolName, bool isNoTool)
{
    // Show/Visible materials
    toggleLayoutVisible(detailUi->hl_materials, !isNoTool);

    bool notGlassWheelInstalled = !isWheelSelected("Glass Roughing");

    // Hide Checkbox and SetParams Button for Glass material
    if (toolName == "Plastic Roughing" || toolName == "Groove" ||
        toolName == "Polish: V bevel" || toolName == "Polish: Flat" ||
        (toolName != "Glass Roughing" && notGlassWheelInstalled)) {
        toggleLayoutVisible(detailUi->vl_glass, false);
    }

    bool plasticWheelInstalled = isWheelSelected("Plastic Roughing");
    // Show Checkbox and SetParams Button for only Glass material in Glass rough wheel
    // if Plastic rough wheel is installed
    if (toolName == "Glass Roughing" && plasticWheelInstalled) {
        toggleLayoutVisible(detailUi->vl_plastic, false);
        toggleLayoutVisible(detailUi->vl_pc, false);
        toggleLayoutVisible(detailUi->vl_trivel, false);
        toggleLayoutVisible(detailUi->vl_hi_index, false);
    }
}

void ToolView::updateDetails(Ui::Detail* detailUi, const QString& toolName)
{
    QString pathDetail = toolName;
    QString imagePath = QString(":/images/Tools/Details/%1_Detail.png").arg(pathDetail.replace(":", "_"));
    QPixmap pixmap(imagePath);
    if (!pixmap.isNull()) {
        detailUi->image->setPixmap(pixmap.scaled(400, 250, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    } else {
        detailUi->image->setText("No Image");
    }
    detailUi->image->setAlignment(Qt::AlignCenter);
    detailUi->image->setAttribute(Qt::WA_TranslucentBackground);

    auto alignIndices = getAlignmentIndices(toolName);
    QJsonObject details = TOOL_DB->getToolDetails(toolName);
#if false
    double xVpa = jsonVal2Dbl(details["x_vpa"], value_parameter[alignIndices.first]);
    double zVpa = jsonVal2Dbl(details["z_vpa"], value_parameter[alignIndices.second]);
#else
    double xVpa = 0.0;
    double zVpa = 0.0;
#endif
    int wheelNo = wheelNoFromToolName(toolName);
    double xOffset = (wheelNo >= 1) ? ALIGMENT_DB->get(Wheel1_Xoffset + (wheelNo - 1)) : 0.0;
    double zOffset = (wheelNo >= 1) ? ALIGMENT_DB->get(Wheel1_Zoffset + (wheelNo - 1)) : 0.0;
    detailUi->x_input->setText(STR(xVpa - xOffset));
    detailUi->z_input->setText(STR(zVpa - zOffset));
    detailUi->xOffset_input->setText(STR(xOffset));
    detailUi->zOffset_input->setText(STR(zOffset));

    QJsonObject usedMaterials = details["used_materials"].toObject();
    detailUi->chk_plastic->setChecked(usedMaterials["plastic"].toBool());
    detailUi->chk_glass->setChecked(usedMaterials["glass"].toBool());
    detailUi->chk_pc->setChecked(usedMaterials["pc"].toBool());
    detailUi->chk_trivel->setChecked(usedMaterials["trivel"].toBool());
    detailUi->chk_hi_index->setChecked(usedMaterials["hi_index"].toBool());
    bool isNoTool = !isWheelSelected(toolName);
    detailUi->radio_tool->setText(toolName);
    detailUi->radio_tool->setChecked(!isNoTool);
    detailUi->radio_no_tool->setChecked(isNoTool);
    connect(detailUi->radio_tool, &QRadioButton::toggled, this, [=] {
        updateDetailsUiVisible(detailUi, toolName, detailUi->radio_no_tool->isChecked());
    });

    updateDetailsUiVisible(detailUi, toolName, isNoTool);
}

void ToolView::openDetails(const QString &toolName)
{
    auto *detailUi = new Ui::Detail();
    auto *detailWidget = new QDialog(this);
    detailUi->setupUi(detailWidget);
    detailWidget->setFixedSize(703, 510);
    QString subTitle = "";
    if(toolName == "Safety: Lower"){
        subTitle = " (Front Edge) ";
    }
    else if (toolName == "Safety: Upper"){
        subTitle = " (Rear Edge) ";
    }
    detailWidget->setWindowTitle("Details for " + toolName + subTitle + " Tool(Wheel)");

    detailUi->x_input->setEnabled(false);
    detailUi->z_input->setEnabled(false);

    NumpadPopup *numpadPopup = new NumpadPopup(nullptr, detailWidget);
    connect(detailUi->xOffset_input, &CustomLabel::mousePressed, this, [=]() { showNumpad(numpadPopup); });
    connect(detailUi->zOffset_input, &CustomLabel::mousePressed, this, [=]() { showNumpad(numpadPopup); });

    updateDetails(detailUi, toolName);

    connect(detailUi->save_details_btn, &CustomLabel::mousePressed, this, [=]() {
        // Save settings
        int wheelNo = wheelNoFromToolName(toolName);
        if (wheelNo >= 1) {
            ALIGMENT_DB->set(Wheel1_Select  + (wheelNo - 1), detailUi->radio_no_tool->isChecked() ? 0.0f : 1.0f);
            ALIGMENT_DB->set(Wheel1_Xoffset + (wheelNo - 1), (float)detailUi->xOffset_input->text().toDouble());
            ALIGMENT_DB->set(Wheel1_Zoffset + (wheelNo - 1), (float)detailUi->zOffset_input->text().toDouble());
        }
        QJsonObject details = TOOL_DB->getToolDetails(toolName);
        details["x_vpa"] = detailUi->x_input->text().toDouble() + detailUi->xOffset_input->text().toDouble();
        details["z_vpa"] = detailUi->z_input->text().toDouble() + detailUi->zOffset_input->text().toDouble();

        QJsonObject usedMaterials = details["used_materials"].toObject();
        usedMaterials["plastic"] = detailUi->chk_plastic->isChecked();
        usedMaterials["glass"] = detailUi->chk_glass->isChecked();
        usedMaterials["pc"] = detailUi->chk_pc->isChecked();
        usedMaterials["trivel"] = detailUi->chk_trivel->isChecked();
        usedMaterials["hi_index"] = detailUi->chk_hi_index->isChecked();
        details["used_materials"] = usedMaterials;
        TOOL_DB->updateToolDetails(toolName, details, true);

        // Send the updated parameters to mecha
        sendProperties(toolName);

        loadToolsData();
        detailWidget->close(); //保存したらダイアログを閉じることにした
    });

    // Calibrate for tool
    connect(detailUi->btn_calibration, &QPushButton::clicked, this, [=]() {
        AlignmentDlg dlg(toolName, this);
        dlg.exec();
      //  if (alignmentStatus != AlignmentStatus_Normal) return;
#if false
        auto alignIndices = getAlignmentIndices(toolName);
        double xVpa = value_parameter[alignIndices.first];
        double zVpa = value_parameter[alignIndices.second];
#else
        double xVpa = 0.0;
        double zVpa = 0.0;
#endif
        double xOffset = detailUi->xOffset_input->text().toDouble();
        double zOffset = detailUi->zOffset_input->text().toDouble();
        detailUi->x_input->setText(STR(xVpa - xOffset));
        detailUi->z_input->setText(STR(zVpa - zOffset));
    });

    connect(detailUi->btn_plastic, &QPushButton::clicked, this, [=]() { openProperties(detailUi, toolName); });
    connect(detailUi->btn_glass, &QPushButton::clicked, this, [=]() { openProperties(detailUi, toolName); });
    connect(detailUi->btn_pc, &QPushButton::clicked, this, [=]() { openProperties(detailUi, toolName); });
    connect(detailUi->btn_trivel, &QPushButton::clicked, this, [=]() { openProperties(detailUi, toolName); });
    connect(detailUi->btn_hi_index, &QPushButton::clicked, this, [=]() { openProperties(detailUi, toolName); });

    detailWidget->exec();
}

void ToolView::sendProperties(const QString& toolName)
{
    QJsonObject details = TOOL_DB->getToolDetails(toolName);

    QJsonObject usedMaterials = details["used_materials"].toObject();
    QJsonObject materials = details["materials"].toObject();

    bool isPlastic = usedMaterials["plastic"].toBool();
    bool isGlass = usedMaterials["glass"].toBool();
    bool isPc = usedMaterials["pc"].toBool();
    bool isTrivel = usedMaterials["trivel"].toBool();
    bool isHiIndex = usedMaterials["hi_index"].toBool();

    // Send the parameters to mecha    
    if (toolName == "Plastic Roughing") {
        // Volume/Cycle
        if (isPlastic) {
            //mecha_select_parameter(SelectRoughWheel_PLA, RoughWheel_Plastic);
            //mecha_value_parameter(ValueRoughShave_PLA, materials["plastic"].toObject()["volume_cycle"].toDouble());
        }
        if (isPc) {
            //mecha_select_parameter(SelectRoughWheel_PC, RoughWheel_Plastic);
            //mecha_value_parameter(ValueRoughShave_PC, materials["pc"].toObject()["volume_cycle"].toDouble());
        }
        if (isTrivel) {
            //mecha_select_parameter(SelectRoughWheel_TRI, RoughWheel_Plastic);
            //mecha_value_parameter(ValueRoughShave_TRI, materials["trivel"].toObject()["volume_cycle"].toDouble());
        }
        if (isHiIndex) {
            //mecha_select_parameter(SelectRoughWheel_HI, RoughWheel_Plastic);
            //mecha_value_parameter(ValueRoughShave_HI, materials["hi_index"].toObject()["volume_cycle"].toDouble());
        }

    } else if (toolName == "Polish: V bevel" || toolName == "Polish: Flat") {
        if (toolName == "Polish: V bevel") {
            // Times
            if (isPlastic) //mecha_value_parameter(ValueSparkoutMirrorYagen_PLA, materials["plastic"].toObject()["times"].toDouble());
            if (isPc) //mecha_value_parameter(ValueSparkoutMirrorYagen_PC, materials["pc"].toObject()["times"].toDouble());
            if (isTrivel) //mecha_value_parameter(ValueSparkoutMirrorYagen_TRI, materials["trivel"].toObject()["times"].toDouble());
            if (isHiIndex) ;//mecha_value_parameter(ValueSparkoutMirrorYagen_HI, materials["hi_index"].toObject()["times"].toDouble());
        } else { // Polish: Flat
            // Times
            if (isPlastic) //mecha_value_parameter(ValueSparkoutMirrorFlat_PLA, materials["plastic"].toObject()["times"].toDouble());
            if (isPc) //mecha_value_parameter(ValueSparkoutMirrorFlat_PC, materials["pc"].toObject()["times"].toDouble());
            if (isTrivel) //mecha_value_parameter(ValueSparkoutMirrorFlat_TRI, materials["trivel"].toObject()["times"].toDouble());
            if (isHiIndex) ;//mecha_value_parameter(ValueSparkoutMirrorFlat_HI, materials["hi_index"].toObject()["times"].toDouble());
        }
        // Volume/Cycle
        if (isPlastic) //mecha_value_parameter(ValueMirrorShave_PLA, materials["plastic"].toObject()["volume_cycle"].toDouble());
        if (isPc) //mecha_value_parameter(ValueMirrorShave_PC, materials["pc"].toObject()["volume_cycle"].toDouble());
        if (isTrivel) //mecha_value_parameter(ValueMirrorShave_TRI, materials["trivel"].toObject()["volume_cycle"].toDouble());
        if (isHiIndex) //mecha_value_parameter(ValueMirrorShave_HI, materials["hi_index"].toObject()["volume_cycle"].toDouble());
        // Allowance
        if (isPlastic) //mecha_value_parameter(ValueMirrorWidth_PLA, materials["plastic"].toObject()["allowance"].toDouble());
        if (isPc) //mecha_value_parameter(ValueMirrorWidth_PC, materials["pc"].toObject()["allowance"].toDouble());
        if (isTrivel) //mecha_value_parameter(ValueMirrorWidth_TRI, materials["trivel"].toObject()["allowance"].toDouble());
        if (isHiIndex) ; //mecha_value_parameter(ValueMirrorWidth_HI, materials["hi_index"].toObject()["allowance"].toDouble());

    } else if (toolName == "Finish: V bevel" || toolName == "Finish: Flat") {
        // Volume/Cycle
        if (isPlastic) //mecha_value_parameter(ValueFinishSpeed_PLA, materials["plastic"].toObject()["volume_cycle"].toDouble());
        if (isGlass) //mecha_value_parameter(ValueFinishSpeed_Glass, materials["glass"].toObject()["volume_cycle"].toDouble());
        if (isPc) //mecha_value_parameter(ValueFinishSpeed_PC, materials["pc"].toObject()["volume_cycle"].toDouble());
        if (isTrivel) //mecha_value_parameter(ValueFinishSpeed_TRI, materials["trivel"].toObject()["volume_cycle"].toDouble());
        if (isHiIndex) //mecha_value_parameter(ValueFinishSpeed_HI, materials["hi_index"].toObject()["volume_cycle"].toDouble());
        // B-axis Speed
        if (isPlastic) //mecha_value_parameter(ValueFinishCycle_PLA, materials["plastic"].toObject()["baxis_speed"].toDouble());
        if (isGlass) //mecha_value_parameter(ValueFinishCycle_Glass, materials["glass"].toObject()["baxis_speed"].toDouble());
        if (isPc) //mecha_value_parameter(ValueFinishCycle_PC, materials["pc"].toObject()["baxis_speed"].toDouble());
        if (isTrivel) //mecha_value_parameter(ValueFinishCycle_TRI, materials["trivel"].toObject()["baxis_speed"].toDouble());
        if (isHiIndex) ;//mecha_value_parameter(ValueFinishCycle_HI, materials["hi_index"].toObject()["baxis_speed"].toDouble());

    } else if (toolName == "Groove") {

    } else if (toolName == "Glass Roughing") {
        if (isPlastic) {
            //mecha_select_parameter(SelectRoughWheel_PLA, RoughWheel_Glass);
            //mecha_value_parameter(ValueRoughShave_PLA, materials["plastic"].toObject()["volume_cycle"].toDouble());
        }
        if (isGlass) {
            //mecha_select_parameter(SelectRoughWheel_Glass, RoughWheel_Glass);
            //mecha_value_parameter(ValueRoughShave_Glass, materials["glass"].toObject()["volume_cycle"].toDouble());
        }
        if (isPc) {
            //mecha_select_parameter(SelectRoughWheel_PC, RoughWheel_Glass);
            //mecha_value_parameter(ValueRoughShave_PC, materials["pc"].toObject()["volume_cycle"].toDouble());
        }
        if (isTrivel) {
            //mecha_select_parameter(SelectRoughWheel_TRI, RoughWheel_Glass);
            //mecha_value_parameter(ValueRoughShave_TRI, materials["trivel"].toObject()["volume_cycle"].toDouble());
        }
        if (isHiIndex) {
            //mecha_select_parameter(SelectRoughWheel_HI, RoughWheel_Glass);
            //mecha_value_parameter(ValueRoughShave_HI, materials["hi_index"].toObject()["volume_cycle"].toDouble());
        }
    }

    auto alignIndices = getAlignmentIndices(toolName);
    if (alignIndices.first != ValueTemp) {
        //mecha_value_parameter(alignIndices.first, details["x_vpa"].toDouble());
        //mecha_value_parameter(alignIndices.second, details["z_vpa"].toDouble());
    }
}

QPair<enum value_parameter, enum value_parameter> getAlignmentIndices(const QString& toolName)
{   //ここで結果を書き込めばいい @@@@
    enum value_parameter wheelSize = ValueTemp;
    enum value_parameter wheelShift = ValueTemp;
    // if (toolName == "Plastic Roughing") {
    //     wheelSize = AlignmentWheel1_Size; wheelShift = AlignmentWheel1_Shift;
    // } else if (toolName == "Polish: V bevel") {
    //     wheelSize = AlignmentWheel2_Size; wheelShift = AlignmentWheel2_Shift;
    // } else if (toolName == "Polish: Flat") {
    //     wheelSize = AlignmentWheel3_Size; wheelShift = AlignmentWheel3_Shift;
    // } else if (toolName == "Finish: V bevel") {
    //     wheelSize = AlignmentWheel4_Size; wheelShift = AlignmentWheel4_Shift;
    // } else if (toolName == "Finish: Flat") {
    //     wheelSize = AlignmentWheel5_Size; wheelShift = AlignmentWheel5_Shift;
    // } else if (toolName == "Groove") {
    //     wheelSize = AlignmentWheel6_Size; wheelShift = AlignmentWheel6_Shift;
    // } else if (toolName == "Glass Roughing") {
    //     wheelSize = AlignmentWheel7_Size; wheelShift = AlignmentWheel7_Shift;
    // }
    return {wheelSize, wheelShift};
    // wheelSize = X, wheelShift=Z の意味らしい
}
