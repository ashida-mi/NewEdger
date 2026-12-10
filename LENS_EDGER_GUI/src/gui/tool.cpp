#include <QPushButton>
#include <QScrollArea>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QTimer>
#include <QRadioButton>
#include <QButtonGroup>
#include <QGridLayout>
#include <QElapsedTimer>
#include <memory>
#include <vector>

#include "ui_toolproperty.h"
#include "tool.h"
#include "customlabel.h"
#include "numpadpopup.h"
#include "alignmentdlg.h"
#include "../utils/utils.h"
#include "../utils/tooldb.h"
#include "../utils/toolcutparam.h"   //ROUGH_SPEED_STEP
#include "../utils/alignmentdb.h"
#include "../mecha/cmif.h"
#include "../mecha/mecha.h"
#include "../global.h"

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

///
/// \brief 砥石の手動キャリブレーション（JOGダイヤルを使わず、画面のボタンで X/Z を合わせる）2026-12-10
///  メカとのやりとり:
///   ALGNM,n        → メカがキャリブレーション位置へ移動 → "ALGN_READY"
///   ALGNJ,X|Z,um   → X/Z を動かす → "ALGN_POS,dX,dZ"（開始位置からの移動量 mm）
///   ALGNE          → 記録（メカが Xoffset/Zoffset を VDATA で送る）→ X退避・原点復帰 → "ALGN_DONE"
///   ALGNC / 閉じる → 記録しない → "ALGN_CANCEL"
///  X+ = 砥石に近づく。開始位置ではジグと砥石の間に余白（AlgnXmagin）がある
///  記録される変化量: X = dX − 余白（Xを動かしたときだけ）、Z = dZ（平砥石は記録しない）
///
class ManualCalibDialog : public QDialog
{
public:
    ManualCalibDialog(const QString& toolName, int wheelNo, QWidget *parent)
        : QDialog(parent), m_toolName(toolName), m_wheelNo(wheelNo)
    {
        m_isFlat = (wheelNo == 1 || wheelNo == 2 || wheelNo == 4 || wheelNo == 6);
        setWindowTitle("Manual calibration - " + toolName);
        setFixedSize(620, 470);
        //詳細画面（3Dの砥石の絵）より前に出す。ラズパイのウィンドウマネージャーで後ろに隠れないように 2026-12-10
        setWindowModality(Qt::ApplicationModal);
        setWindowFlags(windowFlags() | Qt::WindowStaysOnTopHint);

        QVBoxLayout *root = new QVBoxLayout(this);
        m_status = new QLabel(this);
        m_status->setWordWrap(true);
        m_status->setStyleSheet("font-weight:bold;");
        root->addWidget(m_status);

        m_pos = new QLabel(this);
        m_pos->setStyleSheet("font-size:16pt;");
        root->addWidget(m_pos);
        m_rec = new QLabel(this);
        m_rec->setStyleSheet("color:#404040;");
        m_rec->setWordWrap(true);
        root->addWidget(m_rec);

        //1回に動かす量
        QHBoxLayout *stepL = new QHBoxLayout();
        stepL->addWidget(new QLabel("Step", this));
        m_stepGroup = new QButtonGroup(this);
        const int steps[] = { 5, 20, 100, 500 };   //um（5um = 1ステップ）
        for (int i = 0; i < 4; ++i) {
            QRadioButton *rb = new QRadioButton(QString::number(steps[i] / 1000.0, 'f', 3) + " mm", this);
            rb->setMinimumHeight(36);
            m_stepGroup->addButton(rb, steps[i]);
            stepL->addWidget(rb);
            if (steps[i] == 20) rb->setChecked(true);
        }
        stepL->addStretch();
        root->addLayout(stepL);

        //X/Z のボタン
        QGridLayout *g = new QGridLayout();
        auto mkBtn = [&](const QString& t) {
            QPushButton *b = new QPushButton(t, this);
            b->setMinimumSize(120, 60);
            QFont f = b->font(); f.setPointSize(16); b->setFont(f);
            return b;
        };
        m_xm = mkBtn("X −"); m_xp = mkBtn("X +");
        m_zm = mkBtn("Z −"); m_zp = mkBtn("Z +");
        g->addWidget(m_xm, 0, 0); g->addWidget(m_xp, 0, 1);
        g->addWidget(new QLabel("X+ : toward the wheel\nX− : away from the wheel", this), 0, 2);
        g->addWidget(m_zm, 1, 0); g->addWidget(m_zp, 1, 1);
        g->addWidget(new QLabel(m_isFlat ? "Flat wheel: Z is not used\n(not saved)" : "Z: move up / down", this), 1, 2);
        root->addLayout(g);
        root->addStretch();

        QHBoxLayout *bl = new QHBoxLayout();
        m_cancel = new QPushButton("Cancel", this);
        m_done = new QPushButton("Complete (save)", this);
        m_cancel->setMinimumSize(160, 50);
        m_done->setMinimumSize(200, 50);
        bl->addWidget(m_cancel);
        bl->addStretch();
        bl->addWidget(m_done);
        root->addLayout(bl);

        connect(m_xm, &QPushButton::clicked, this, [=]() { jog('X', -1); });
        connect(m_xp, &QPushButton::clicked, this, [=]() { jog('X', +1); });
        connect(m_zm, &QPushButton::clicked, this, [=]() { jog('Z', -1); });
        connect(m_zp, &QPushButton::clicked, this, [=]() { jog('Z', +1); });
        connect(m_done, &QPushButton::clicked, this, [=]() { finish(true); });
        connect(m_cancel, &QPushButton::clicked, this, [=]() { finish(false); });

        m_timer = new QTimer(this);
        connect(m_timer, &QTimer::timeout, this, [=]() { poll(); });
        m_timer->start(100);
        m_elapsed.start();
        updateView();
    }

    //Esc / ×: 動いている間は取消しとして扱う（メカを原点に戻してから閉じる）
    void reject() override
    {
        if (m_state == Closed || m_state == Failed) { QDialog::reject(); return; }
        finish(false);
    }

protected:
    void showEvent(QShowEvent *e) override
    {
        QDialog::showEvent(e);
        raise();
        activateWindow();
    }

private:
    enum State { Clamping, Moving, Ready, Jogging, Saving, Canceling, Closed, Failed };

    void setState(State st, const QString& msg)
    {
        m_state = st;
        m_elapsed.restart();
        m_status->setText(msg);
        updateView();
    }

    void start()
    {
        Global::AlignmentStatus = 0;
        Global::ManualCalibReady = 0;
        Global::ManualCalibDx = 0.0;
        Global::ManualCalibDz = 0.0;
        MechaStart(QString("ALGNM,%1").arg(m_wheelNo));
        setState(Moving, "Moving to the calibration position...");
    }

    void jog(char axis, int sign)
    {
        if (m_state != Ready) return;
        if (axis == 'Z' && m_isFlat) return;
        int um = sign * m_stepGroup->checkedId();
        m_posSeq = Global::ManualCalibPosSeq;
        MechaStart(QString("ALGNJ,%1,%2").arg(QChar(axis)).arg(um));
        setState(Jogging, "Moving...");
    }

    void finish(bool save)
    {
        if (m_state == Saving || m_state == Canceling) return;
        if (m_state == Clamping || Global::isTestWithoutMecha) {   //まだメカに指示していない
            m_state = Closed;
            QDialog::reject();
            return;
        }
        if (save && m_state != Ready) return;
        Global::AlignmentStatus = 0;
        MechaStart(save ? "ALGNE" : "ALGNC");
        setState(save ? Saving : Canceling,
                 save ? "Saving... (X retract and homing)" : "Canceling... (X retract and homing)");
    }

    void poll()
    {
        const qint64 t = m_elapsed.elapsed();
        switch (m_state) {
        case Clamping:
            if (chuckStatus == Chuck_Catch) { start(); }
            else if (!m_chuckOrdered) { MechaOrder(ChuckClose); m_chuckOrdered = true; m_status->setText("Clamping the jig..."); }
            else if (t > MAX_CHUCK_CATCH_TIME) { setState(Failed, "Chuck close time over."); }
            break;
        case Moving:
            if (Global::ManualCalibReady) {
                setState(Ready, "Adjust X and Z with the buttons, then press [Complete (save)].");
            }
            else if (Global::AlignmentStatus == -1) { setState(Failed, "Calibration error (mecha)."); }
            else if (t > 60 * 1000) { setState(Failed, "Time over (no ALGN_READY)."); }
            break;
        case Jogging:
            if (Global::ManualCalibPosSeq != m_posSeq) {
                setState(Ready, "Adjust X and Z with the buttons, then press [Complete (save)].");
            }
            else if (t > 15 * 1000) { setState(Ready, "No answer from mecha (ALGN_POS). Try again."); }
            break;
        case Saving:
        case Canceling:
            if (Global::AlignmentStatus == 1 || Global::AlignmentStatus == 2) {
                const bool saved = (m_state == Saving && Global::AlignmentStatus == 1);
                m_state = Closed;
                m_timer->stop();
                if (saved) {
                    QMessageBox::information(this, "Manual calibration",
                        QString("Saved.\nX offset: %1 mm\nZ offset: %2 mm")
                            .arg(ALIGMENT_DB->get(Wheel1_Xoffset + (m_wheelNo - 1)), 0, 'f', 3)
                            .arg(ALIGMENT_DB->get(Wheel1_Zoffset + (m_wheelNo - 1)), 0, 'f', 3));
                    accept();
                } else {
                    QDialog::reject();
                }
            }
            else if (Global::AlignmentStatus == -1) { setState(Failed, "Calibration error (mecha)."); }
            else if (t > MAX_ALIGN_TIME) { setState(Failed, "Time over."); }
            break;
        default:
            break;
        }
        updateView();
    }

    void updateView()
    {
        const bool ready = (m_state == Ready);
        m_xm->setEnabled(ready); m_xp->setEnabled(ready);
        m_zm->setEnabled(ready && !m_isFlat); m_zp->setEnabled(ready && !m_isFlat);
        m_done->setEnabled(ready);
        m_cancel->setEnabled(m_state != Saving && m_state != Canceling);
        if (m_state == Failed || m_state == Closed) m_cancel->setText("Close");
        const double dx = Global::ManualCalibDx, dz = Global::ManualCalibDz;
        const double margin = ALIGMENT_DB->get(AlgnXmagin);
        m_pos->setText(QString("X: %1 mm    Z: %2 mm   (from start)")
                           .arg(dx, 0, 'f', 3).arg(dz, 0, 'f', 3));
        QString rx = (dx != 0.0) ? QString::number(dx - margin, 'f', 3) + " mm" : QString("no change");
        QString rz = m_isFlat ? QString("not used") : ((dz != 0.0) ? QString::number(dz, 'f', 3) + " mm" : QString("no change"));
        m_rec->setText(QString("Change to save:  X offset %1 (= X − gap %2 mm),  Z offset %3")
                           .arg(rx).arg(margin, 0, 'f', 2).arg(rz));
    }

    QString m_toolName;
    int m_wheelNo;
    bool m_isFlat = false;
    State m_state = Clamping;
    bool m_chuckOrdered = false;
    int m_posSeq = 0;
    QElapsedTimer m_elapsed;
    QTimer *m_timer = nullptr;
    QLabel *m_status, *m_pos, *m_rec;
    QButtonGroup *m_stepGroup;
    QPushButton *m_xm, *m_xp, *m_zm, *m_zp, *m_done, *m_cancel;
};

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
///  粗砥石      : 周回ごとの行（Feed mm/cycle / Volume max mm3 / Soft）。＋−で行を増減 → 行数が周回数
///                B軸速度は材質ごと: Speed level(1-10) と 式のパラメータ a / b / m（2026-12-09）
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
        dlg->setFixedSize(820, 440);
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
        root->addSpacing(6);

        //B軸速度（材質ごと）: 1点の時間 T(ms) = a × 1.15^(10−level) × (vm × (r/25mm)^m)^b
        //  level 1=一番遅い 10=一番速い(=a)、a=0: 設定画面の速度係数(A)(B)から、b=0: 1、m=0: モーメントなし
        CustomLabel *lvIn = makeInput(material["speed_level"].toDouble());
        CustomLabel *aIn  = makeInput(material["speed_a"].toDouble());
        CustomLabel *bIn  = makeInput(material["speed_b"].toDouble());
        CustomLabel *mIn  = makeInput(material["speed_m"].toDouble());
        QHBoxLayout *sp = new QHBoxLayout();
        sp->addWidget(new QLabel("B-axis speed  level", dlg));
        sp->addWidget(lvIn);
        sp->addWidget(new QLabel("(1 slow - 10 fast)", dlg));
        sp->addSpacing(20);
        sp->addWidget(new QLabel("a", dlg));
        sp->addWidget(aIn);
        sp->addWidget(new QLabel("ms/mm³", dlg));
        sp->addSpacing(10);
        sp->addWidget(new QLabel("b", dlg));
        sp->addWidget(bIn);
        sp->addSpacing(10);
        sp->addWidget(new QLabel("m", dlg));
        sp->addWidget(mIn);
        sp->addStretch();
        root->addLayout(sp);
        QLabel *spHint = new QLabel(
            QString("T(ms) = a × %1^(10 − level) × (vm × (r / 25mm)^m)^b      a = 0: Settings A/B,  b = 0: 1,  m = 0: off")
                .arg(ROUGH_SPEED_STEP), dlg);
        spHint->setStyleSheet("color:#606060;");
        root->addWidget(spHint);
        root->addSpacing(8);

        QLabel *h2 = new QLabel("Feed mm/cycle", dlg);
        QLabel *h3 = new QLabel("Volume max mm³", dlg);
        QLabel *h4 = new QLabel("Soft: Feed", dlg);
        QLabel *h5 = new QLabel("Soft: Volume max", dlg);
        for (QLabel *h : {h2, h3, h4, h5}) h->setAlignment(Qt::AlignCenter);
        QPushButton *minusBtn = new QPushButton("−", dlg);
        QPushButton *plusBtn  = new QPushButton("+", dlg);
        minusBtn->setFixedSize(30, 30);
        plusBtn->setFixedSize(30, 30);
        QHBoxLayout *hb = new QHBoxLayout();
        hb->addSpacing(30);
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

        //行 = { 行ウィジェット, feed, volume, ソフトの feed, volume }（最大 ROUGH_COUNT_MAX 行）
        struct LapRow { QWidget *w; CustomLabel *feed, *vol, *feedSoft, *volSoft; };
        auto rows = std::make_shared<std::vector<LapRow>>();
        auto addRow = [=](double feed, double vol, double feedSoft, double volSoft) {
            if ((int)rows->size() >= lapMax) return;
            QWidget *w = new QWidget(rowsW);
            QHBoxLayout *l = new QHBoxLayout(w);
            l->setContentsMargins(0, 2, 0, 2);
            QLabel *no = new QLabel(QString::number(rows->size() + 1), w);
            no->setFixedWidth(26);
            no->setAlignment(Qt::AlignCenter);
            LapRow r { w, makeInput(feed), makeInput(vol), makeInput(feedSoft), makeInput(volSoft) };
            l->addWidget(no);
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
            addRow(0, 0, 0, 0);       //未設定: 1行（全部0 = 自動）
        } else {
            for (const QJsonValue &v : laps) {
                QJsonObject o = v.toObject();
                addRow(o["feed"].toDouble(), o["volume_max"].toDouble(),
                       o["feed_soft"].toDouble(), o["volume_max_soft"].toDouble());
            }
        }
        connect(plusBtn, &QPushButton::clicked, dlg, [=]() {
            //新しい行は最後の行の値をコピー
            const LapRow &last = rows->back();
            addRow(last.feed->text().toDouble(), last.vol->text().toDouble(),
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
            //B軸速度（材質ごと）。level は 0-10 の整数（0 = 10 あつかい）、ほかは 0 以上
            int lv = (int)(lvIn->text().toDouble() + 0.5);
            if (lv < 0) lv = 0;
            if (lv > 10) lv = 10;
            m["speed_level"] = lv;
            m["speed_a"] = qMax(0.0, aIn->text().toDouble());
            m["speed_b"] = qMax(0.0, bIn->text().toDouble());
            m["speed_m"] = qMax(0.0, mIn->text().toDouble());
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
        //自動（STALL）か手動（画面のボタンで X/Z を合わせる）を選ぶ 2026-12-10
        //親は詳細画面（detailWidget）にする。ツール画面(this)だとラズパイで詳細画面の後ろに隠れる 2026-12-10
        QMessageBox box(QMessageBox::Question, "Calibration",
                        "[" + toolName + "]\nSelect the calibration method.", QMessageBox::NoButton, detailWidget);
        QPushButton *autoBtn   = box.addButton("Auto (stall)", QMessageBox::AcceptRole);
        QPushButton *manualBtn = box.addButton("Manual", QMessageBox::AcceptRole);
        box.addButton(QMessageBox::Cancel);
        box.exec();
        if (box.clickedButton() == manualBtn) {
            const int wheelNo = wheelNoFromToolName(toolName);
            if (wheelNo < 1) return;
            ManualCalibDialog mdlg(toolName, wheelNo, detailWidget);
            mdlg.exec();
        }
        else if (box.clickedButton() == autoBtn) {
            AlignmentDlg dlg(toolName, this);
            dlg.exec();
        }
        else {
            return;
        }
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
