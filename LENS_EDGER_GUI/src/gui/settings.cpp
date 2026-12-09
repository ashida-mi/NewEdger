
#include <QRadioButton>
#include <QSettings>
#include <QWidget>
#include <QPushButton>
#include <QStackedWidget>
#include "../gui/mainwindow.h"
#include "../utils/utils.h"
#include "../utils/settingdb.h"
#include "../utils/lensdatahandler.h"
#include "../utils/lensdatahandler3d.h"
#include "keyboard.h"
#include "settings.h"
#include "customlabel.h"
#include "alignmentdlg.h"
#include "../mecha/mecha.h"
//#include "../mecha/parameter.h"
#include "../gui/toastwidget.h"
#include "../utils//alignmentdb.h"

extern MainWindow* g_mainWindow;


SettingWidget::SettingWidget(QWidget *parent)
    : QWidget{parent}
{
    ui = new Ui::SettingsWidget();
    ui->setupUi(this);

    initUi();
    QString tmpstr;
    //アプリの変数を保存するインスタンスを生成
    tpSetting = new QSettings("Fujipixi", "LensEdger");
    //設定ファイルの実際の格納場所
    qDebug() << "tpSetting Filepath:" << tpSetting->fileName();

    ui->comboBox_RoughCount->addItem ( "Auto" );
    //粗削り回数 1..ROUGH_COUNT_MAX（インデックス = 回数 になるように順番に追加する）
    for (int n = 1; n <= ROUGH_COUNT_MAX; ++n) {
        ui->comboBox_RoughCount->addItem ( QString::number(n) );
    }
    int tmpi;
    double tmpd;

    //ラインエディタに数値しかはいらないようにする 1から9999までの整数のみ許可
    QIntValidator *validator = new QIntValidator(1, 99999, this);
    ui->lineEditRough1CutAmount->setValidator(validator);
    ui->lineEditRoughIntoTimeEffect_GL->setValidator(validator);
    ui->lineEditRoughIntoTimeEffect_PL->setValidator(validator);
    ui->lineEditRoughIntoTimeEffect_PC->setValidator(validator);
    ui->lineEditRoughIntoTimeEffect_TR->setValidator(validator);
    ui->lineEditRoughIntoTimeEffect_HI->setValidator(validator);
    ui->lineEditRoughCutTimeEffect_GL->setValidator(validator);
    ui->lineEditRoughCutTimeEffect_PL->setValidator(validator);
    ui->lineEditRoughCutTimeEffect_PC->setValidator(validator);
    ui->lineEditRoughCutTimeEffect_TR->setValidator(validator);
    ui->lineEditRoughCutTimeEffect_HI->setValidator(validator);
    ui->lineEditRoughCutTimeThre_GL->setValidator(validator); //粗削り回数の閾値
    ui->lineEditRoughCutTimeThre_PL->setValidator(validator); //粗削り回数の閾値
    ui->lineEditRoughCutTimeThre_PC->setValidator(validator); //粗削り回数の閾値
    ui->lineEditRoughCutTimeThre_TR->setValidator(validator); //粗削り回数の閾値
    ui->lineEditRoughCutTimeThre_HI->setValidator(validator); //粗削り回数の閾値
    ui->lineEditFinishCutTime_PL->setValidator(validator); //仕上げ速度

    QDoubleValidator *validatorD = new QDoubleValidator(0.30, 2.00, 2, this);
    ui->lineEditRoughCutTimeEffect2_PL->setValidator(validatorD);

    ///////各現在設定値を反映＆デフォルト設定/////////
    //粗削り回数
    tmpstr = tpSetting->value("RoughCount", "Auto").toString();
    ui->comboBox_RoughCount->setCurrentIndex(tmpstr.toInt());   //現在設定値を反映
//  ui->comboBox_RoughCount->setCurrentIndex(0);                //デフォルトをAutoにする場合
    //粗削１の削り代
    tmpi = tpSetting->value("Rough1CutAmount", 5000).toInt();
    ui->lineEditRough1CutAmount->setText(QString::number(tmpi));

    //粗削り侵入速度
    tmpi = tpSetting->value("RoughIntoTimeEffect_GL", 100).toInt();
    ui->lineEditRoughIntoTimeEffect_GL->setText(QString::number(tmpi));
    tmpi = tpSetting->value("RoughIntoTimeEffect_PL", 100).toInt();
    ui->lineEditRoughIntoTimeEffect_PL->setText(QString::number(tmpi));
    tmpi = tpSetting->value("RoughIntoTimeEffect_PC", 100).toInt();
    ui->lineEditRoughIntoTimeEffect_PC->setText(QString::number(tmpi));
    tmpi = tpSetting->value("RoughIntoTimeEffect_TR", 100).toInt();
    ui->lineEditRoughIntoTimeEffect_TR->setText(QString::number(tmpi));
    tmpi = tpSetting->value("RoughIntoTimeEffect_HI", 100).toInt();
    ui->lineEditRoughIntoTimeEffect_HI->setText(QString::number(tmpi));
    //粗削り速度係数
    tmpi = tpSetting->value("CutTimeEffect_GL", 100).toInt();
    ui->lineEditRoughCutTimeEffect_GL->setText(QString::number(tmpi));
    tmpi = tpSetting->value("CutTimeEffect_PL", 100).toInt();
    ui->lineEditRoughCutTimeEffect_PL->setText(QString::number(tmpi));
    tmpi = tpSetting->value("CutTimeEffect_PC", 100).toInt();
    ui->lineEditRoughCutTimeEffect_PC->setText(QString::number(tmpi));
    tmpi = tpSetting->value("CutTimeEffect_TR", 100).toInt();
    ui->lineEditRoughCutTimeEffect_TR->setText(QString::number(tmpi));
    tmpi = tpSetting->value("CutTimeEffect_HI", 100).toInt();
    ui->lineEditRoughCutTimeEffect_HI->setText(QString::number(tmpi));
    //粗削り速度係数2をPLだけ追加
    tmpd = tpSetting->value("CutTimeEffect2_PL", 1.0).toDouble();
    ui->lineEditRoughCutTimeEffect2_PL->setText(QString::number(tmpd,'f',2));
    //仕上げ速度をPLだけ追加
    tmpi = tpSetting->value("FinishIntoTime_PL", 20000).toInt();
    ui->lineEditFinishCutTime_PL->setText(QString::number(tmpi));
    //粗削り回数の閾値
    tmpi = tpSetting->value("CutTimeThre_GL", 400).toInt();
    ui->lineEditRoughCutTimeThre_GL->setText(QString::number(tmpi));
    tmpi = tpSetting->value("CutTimeThre_PL", 400).toInt();
    ui->lineEditRoughCutTimeThre_PL->setText(QString::number(tmpi));
    tmpi = tpSetting->value("CutTimeThre_PC", 400).toInt();
    ui->lineEditRoughCutTimeThre_PC->setText(QString::number(tmpi));
    tmpi = tpSetting->value("CutTimeThre_TR", 400).toInt();
    ui->lineEditRoughCutTimeThre_TR->setText(QString::number(tmpi));
    tmpi = tpSetting->value("CutTimeThre_HI", 400).toInt();
    ui->lineEditRoughCutTimeThre_HI->setText(QString::number(tmpi));

    /////// テーブル設定値が変わるたびシステムに保存する//////
    //---粗削り回数
    connect(ui->comboBox_RoughCount, &QComboBox::currentTextChanged, this, [=](){
         tpSetting->setValue("RoughCount", ui->comboBox_RoughCount->currentText());
    });
    //---粗削１の削り代
    connect(ui->lineEditRough1CutAmount, &QLineEdit::textChanged, this, [=](){
        tpSetting->setValue("Rough1CutAmount", ui->lineEditRough1CutAmount->text().toInt());
    });
    //---粗削り侵入速度
    connect(ui->lineEditRoughIntoTimeEffect_GL, &QLineEdit::textChanged, this, [=](){
         tpSetting->setValue("RoughIntoTimeEffect_GL", ui->lineEditRoughIntoTimeEffect_GL->text().toInt());
    });
    connect(ui->lineEditRoughIntoTimeEffect_PL, &QLineEdit::textChanged, this, [=](){
        tpSetting->setValue("RoughIntoTimeEffect_PL", ui->lineEditRoughIntoTimeEffect_PL->text().toInt());
    });
    connect(ui->lineEditRoughIntoTimeEffect_PC, &QLineEdit::textChanged, this, [=](){
        tpSetting->setValue("RoughIntoTimeEffect_PC", ui->lineEditRoughIntoTimeEffect_PC->text().toInt());
    });
    connect(ui->lineEditRoughIntoTimeEffect_TR, &QLineEdit::textChanged, this, [=](){
        tpSetting->setValue("RoughIntoTimeEffect_TR", ui->lineEditRoughIntoTimeEffect_TR->text().toInt());
    });
    connect(ui->lineEditRoughIntoTimeEffect_HI, &QLineEdit::textChanged, this, [=](){
        tpSetting->setValue("RoughIntoTimeEffect_HI", ui->lineEditRoughIntoTimeEffect_HI->text().toInt());
    });
    //粗削り速度係数
    connect(ui->lineEditRoughCutTimeEffect_GL, &QLineEdit::textChanged, this, [=](){
        tpSetting->setValue("CutTimeEffect_GL", ui->lineEditRoughCutTimeEffect_GL->text().toInt());
    });
    connect(ui->lineEditRoughCutTimeEffect_PL, &QLineEdit::textChanged, this, [=](){
        tpSetting->setValue("CutTimeEffect_PL", ui->lineEditRoughCutTimeEffect_PL->text().toInt());
    });
    connect(ui->lineEditRoughCutTimeEffect_PC, &QLineEdit::textChanged, this, [=](){
        tpSetting->setValue("CutTimeEffect_PC", ui->lineEditRoughCutTimeEffect_PC->text().toInt());
    });
    connect(ui->lineEditRoughCutTimeEffect_TR, &QLineEdit::textChanged, this, [=](){
        tpSetting->setValue("CutTimeEffect_TR", ui->lineEditRoughCutTimeEffect_TR->text().toInt());
    });
    connect(ui->lineEditRoughCutTimeEffect_HI, &QLineEdit::textChanged, this, [=](){
        tpSetting->setValue("CutTimeEffect_HI", ui->lineEditRoughCutTimeEffect_HI->text().toInt());
    });
    connect(ui->lineEditRoughCutTimeEffect2_PL, &QLineEdit::textChanged, this, [=](){
        tpSetting->setValue("CutTimeEffect2_PL", ui->lineEditRoughCutTimeEffect2_PL->text().toDouble());
    });
    //粗削り回数の閾値(Vm)
    connect(ui->lineEditRoughCutTimeThre_GL, &QLineEdit::textChanged, this, [=](){
        tpSetting->setValue("CutTimeThre_GL", ui->lineEditRoughCutTimeThre_GL->text().toInt());
    });
    connect(ui->lineEditRoughCutTimeThre_PL, &QLineEdit::textChanged, this, [=](){
        tpSetting->setValue("CutTimeThre_PL", ui->lineEditRoughCutTimeThre_PL->text().toInt());
    });
    connect(ui->lineEditRoughCutTimeThre_PC, &QLineEdit::textChanged, this, [=](){
        tpSetting->setValue("CutTimeThre_PC", ui->lineEditRoughCutTimeThre_PC->text().toInt());
    });
    connect(ui->lineEditRoughCutTimeThre_TR, &QLineEdit::textChanged, this, [=](){
        tpSetting->setValue("CutTimeThre_TR", ui->lineEditRoughCutTimeThre_TR->text().toInt());
    });
    connect(ui->lineEditRoughCutTimeThre_HI, &QLineEdit::textChanged, this, [=](){
        tpSetting->setValue("CutTimeThre_HI", ui->lineEditRoughCutTimeThre_HI->text().toInt());
    });
    //仕上げ速度
    connect(ui->lineEditFinishCutTime_PL, &QLineEdit::textChanged, this, [=](){
        tpSetting->setValue("FinishIntoTime_PL", ui->lineEditFinishCutTime_PL->text().toInt());
    });

    //粗削り 1周の時間の範囲は ツール画面（粗のダイアログ）の Lap time に移した（2026-12-07）

    //===== 給水（材質ごと）=====
    // 粗途中 / 粗最後 / 仕上途中 / 仕上最後 のチェックボックスを GL/PL/PC/TR/HI の列に並べる
    // 初期値: PC と TR は「途中OFF・最後ON」、ほかは全部ON
    {
        static const char* mat[5] = { "GL", "PL", "PC", "TR", "HI" };
        static const int colX[5] = { 250, 320, 390, 460, 530 };
        static const char* item[4] = { "RoughMid", "RoughLast", "FinMid", "FinLast" };
        static const char* itemName[4] = { "給水 粗(途中の周回):", "給水 粗(最後の周回):",
                                           "給水 仕上げ(途中):", "給水 仕上げ(最後の周回):" };
        for (int k = 0; k < 4; ++k) {
            QLabel *lbl = new QLabel(itemName[k], ui->toolpath_setting);
            lbl->setGeometry(20, 262 + k * 26, 220, 20);
            for (int m = 0; m < 5; ++m) {
                const QString key = QString("Water_%1_%2").arg(mat[m]).arg(item[k]);
                const bool noWaterMat = (m == 2 || m == 3);         //PC, TR
                const bool isLast = (k == 1 || k == 3);
                const bool def = noWaterMat ? isLast : true;
                QCheckBox *cb = new QCheckBox(ui->toolpath_setting);
                cb->setGeometry(colX[m], 262 + k * 26, 22, 20);
                cb->setChecked(tpSetting->value(key, def).toBool());
                waterCheck[m][k] = cb;
                connect(cb, &QCheckBox::toggled, this, [=](bool on){ tpSetting->setValue(key, on); });
            }
        }
        QLabel *lblNote = new QLabel("仕上げ = 粗以外の砥石（溝・面取り・ポリッシュ含む）。仕上げ(最後の周回) は最後の砥石の最後の周回だけ",
                                     ui->toolpath_setting);
        lblNote->setGeometry(20, 262 + 4 * 26, 990, 20);
    }

    //===== 仕上げ平/V・鏡面平/V の周回数 =====
    // Toolpathタブの右側に置く。仕上げは Auto=今まで通り（コバ厚が閾値以上なら2回、それ以外1回）
    {
        static const char* key[4]  = { "PassCount_FinishFlat", "PassCount_FinishBevel",
                                       "PassCount_PolishFlat", "PassCount_PolishBevel" };
        static const char* name[4] = { "仕上げ平 回数:", "仕上げV 回数:", "鏡面平 回数:", "鏡面V 回数:" };
        static const int defIndex[4] = { 0, 0, 3, 3 };   //仕上げ=Auto、鏡面=3回（今と同じ）
        for (int k = 0; k < 4; ++k) {
            QLabel *lbl = new QLabel(name[k], ui->toolpath_setting);
            lbl->setGeometry(640, 20 + k * 30, 130, 20);
            QComboBox *cb = new QComboBox(ui->toolpath_setting);
            cb->setGeometry(780, 20 + k * 30, 80, 22);
            const bool finish = (k < 2);
            //インデックス = 回数 になるように並べる（仕上げは 0=Auto、鏡面は 0 を使わない）
            cb->addItem(finish ? "Auto" : "-");
            for (int n = 1; n <= ROUGH_COUNT_MAX; ++n) cb->addItem(QString::number(n));
            int idx = tpSetting->value(key[k], defIndex[k]).toInt();
            if (idx < 0 || idx > ROUGH_COUNT_MAX) idx = defIndex[k];
            if (!finish && idx == 0) idx = defIndex[k];
            cb->setCurrentIndex(idx);
            passCountCombo[k] = cb;
            const QString kk = key[k];
            connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [=](int i){
                if (!finish && i == 0) { cb->setCurrentIndex(1); return; }
                tpSetting->setValue(kk, i);
            });
        }
        QLabel *lblStep = new QLabel("鏡面 寄せ(um):", ui->toolpath_setting);
        lblStep->setGeometry(640, 20 + 4 * 30, 140, 20);
        polishStepEdit = new QLineEdit(ui->toolpath_setting);
        polishStepEdit->setGeometry(780, 20 + 4 * 30, 80, 22);
        polishStepEdit->setValidator(new QIntValidator(0, 1000, this));
        polishStepEdit->setText(QString::number(tpSetting->value("PolishStepUm", 0).toInt()));
        connect(polishStepEdit, &QLineEdit::textChanged, this, [=](){
            tpSetting->setValue("PolishStepUm", polishStepEdit->text().toInt());
        });
        QLabel *lblNote2 = new QLabel("仕上げの寄せ = 仕上げしろ ÷ 回数（自動）。\n最後の周回で形どおりになる", ui->toolpath_setting);
        lblNote2->setGeometry(640, 20 + 5 * 30, 360, 40);
    }

    //パラメータデータをバックアップするボタン
    connect(ui->pushBtn_pDataSave, &QPushButton::clicked, this, [=](){saveParameterData(false); });
    //最初はデフォルトパラメータデータにしておく(初期化)
    saveParameterData(true);

    //粗削り回数の設定
#if true
    ui->comboBox_RoughCount->setEnabled(true); //有効
#else
    ui->comboBox_RoughCount->setEnabled(false); //無効
#endif
    //粗削１の削り代の設定
    ui->lineEditRough1CutAmount->setEnabled(true);
    //Valueパラメータ
    ui->tableWidget_valueP->setColumnCount(4);
    // 行番号（一番左の列）を非表示にする
    ui->tableWidget_valueP->verticalHeader()->setVisible(false);
    // //全列を内容に合わせて自動調整する
    // ui->tableWidget_valueP->resizeColumnsToContents();
    ui->tableWidget_valueP->setColumnWidth(0, 50);
//    ui->tableWidget_valueP->setColumnWidth(1, 200);
    ui->tableWidget_valueP->setColumnWidth(2, 70);
    ui->tableWidget_valueP->setColumnWidth(3, 70);
    //ヘッダの追加
    ui->tableWidget_valueP->setHorizontalHeaderLabels({"Num", "Value Parameter Name", "Master", "History" });

    //Selectパラメータ
    ui->tableWidget_selectP->setColumnCount(4);
    // 行番号（一番左の列）を非表示にする
    ui->tableWidget_selectP->verticalHeader()->setVisible(false);
    // //全列を内容に合わせて自動調整する
    // ui->tableWidget_selectP->resizeColumnsToContents();
    ui->tableWidget_selectP->setColumnWidth(0, 50);
//    ui->tableWidget_selectP->setColumnWidth(1, 150);
    ui->tableWidget_selectP->setColumnWidth(2, 60);
    ui->tableWidget_selectP->setColumnWidth(3, 60);
    //ヘッダの追加
    ui->tableWidget_selectP->setHorizontalHeaderLabels({"Num", "Select Parameter Name", "Master", "History"});

    //Valueテーブルが書き換えられた時に発生するイベントを登録
    connect(ui->tableWidget_valueP, &QTableWidget::itemChanged, this, &SettingWidget::onValueChanged);
    //Selectテーブルが書き換えられたに発生するイベントを登録
    connect(ui->tableWidget_selectP, &QTableWidget::itemChanged, this, &SettingWidget::onSelectChanged);
}

// Selectパラメータテーブル変更スロット
void SettingWidget::onSelectChanged(QTableWidgetItem *item)
{
/*
    if (item) {                                             //item(行row, 列column)
        QTableWidgetItem *numItem = ui->tableWidget_selectP->item(item->row(), 0);
        QString dataS;
        //ENUM
        dataS= numItem->text(); // 文字列
        int enumSelect = dataS.toInt();  //数値に変換
        //Selectデータ
        dataS= item->text();
        double dataD = dataS.toDouble();
        qDebug() << "Select Enum:" << enumSelect << "Row:" << item->row() << "Columns:" << item->column() << "chenged: " << item->text();
        //mecha_select_parameter(enumSelect, dataD);  //メカに送信
        comparePatameterTable(); //マスターとスレーブを比較して違いがあれば赤にする
        ui->tableWidget_selectP->clearSelection(); //選択状態をクリア
        toast("Selectパラメータをメカに送信しました:" + QString::number(enumSelect) + "," + QString::number(dataD) , (QWidget*)(this->parent()));
    }
*/
}

// Valueパラメータテーブル変更スロット
void SettingWidget::onValueChanged(QTableWidgetItem *item)
{
    static int id = 0; //2回続けてここを通るのでその対策としてstaticにする
    static float val = 0.0;
    if (item) {
        QTableWidgetItem *numItem = ui->tableWidget_valueP->item(item->row(), 0);
        //ENUM
        QString dataS = numItem->text(); //IDを文字列として取得
        int enumValue = dataS.toInt();  //数値に変換
        //Selectデータ
        dataS= item->text();
        double dataD = dataS.toDouble();
        //2回続けてここを通るのでその対策
        if(id == enumValue && val == (float)dataD) return;
        id = enumValue;
        val = (float)dataD;
        qDebug() << "Value Enum:" << enumValue << "Row:" << item->row() << "Columns:" << item->column() << "chenged: " << item->text();
        SetValueData(enumValue, (float)dataD); //書き換える->jsonファイル変更->メカに転送
        comparePatameterTable();  //マスターとスレーブを比較して違いがあれば赤にする
        ui->tableWidget_valueP->clearSelection(); //選択状態をクリア
        toast("Valueパラメータをメカに送信しました:" + QString::number(enumValue) +  "," + QString::number(dataD), (QWidget*)(this->parent()));
    }
}

int SettingWidget::getRoughCount()
{
    //"Auto"をtoInt()すると０が返る n回の時=n
    return ui->comboBox_RoughCount->currentText().toInt();
}

//粗削り侵入速度をゲット
int SettingWidget::getRoughIntoTimeEffect()
{
    if (Global::materialType == "GL")
        return ui->lineEditRoughIntoTimeEffect_GL->text().toInt();
    else if (Global::materialType == "PL")
        return ui->lineEditRoughIntoTimeEffect_PL->text().toInt();
    else if (Global::materialType == "PC")
        return ui->lineEditRoughIntoTimeEffect_PC->text().toInt();
    else if (Global::materialType == "TR")
        return ui->lineEditRoughIntoTimeEffect_TR->text().toInt();
    else //if (Global::materialType == "HI")
        return ui->lineEditRoughIntoTimeEffect_HI->text().toInt();
}

//粗削り加工速度係数(A)をゲット
int SettingWidget::getRoughCutTimeEffect()
{
    if (Global::materialType == "GL")
        return ui->lineEditRoughCutTimeEffect_GL->text().toInt();
    else if (Global::materialType == "PL")
        return ui->lineEditRoughCutTimeEffect_PL->text().toInt();
    else if (Global::materialType == "PC")
        return ui->lineEditRoughCutTimeEffect_PC->text().toInt();
    else if (Global::materialType == "TR")
        return ui->lineEditRoughCutTimeEffect_TR->text().toInt();
    else //if (Global::materialType == "HI")
        return ui->lineEditRoughCutTimeEffect_HI->text().toInt();
}

//粗削り加工速度係数(B)をゲット
double SettingWidget::getRoughCutTimeEffect2()
{
    if (Global::materialType == "PL")
        return ui->lineEditRoughCutTimeEffect2_PL->text().toDouble();
    else
        return 1.0;
}

//仕上げ速度をゲット
int SettingWidget::getFinishCutTime()
{
    if (Global::materialType == "PL")
        return ui->lineEditFinishCutTime_PL->text().toInt();
    else
        return 20000;
}

//材質 → 0:GL 1:PL 2:PC 3:TR 4:HI
int SettingWidget::materialIndex()
{
    if (Global::materialType == "GL") return 0;
    if (Global::materialType == "PL") return 1;
    if (Global::materialType == "PC") return 2;
    if (Global::materialType == "TR") return 3;
    return 4; //HI
}

//給水モード（材質ごと）を返す: bit0 = 最後以外の周回で給水、bit1 = 最後の周回で給水
// rough=true: 粗削り / false: 粗以外。lastWheel=true: 最後の砥石（このときだけ「仕上げ(最後の周回)」を使う）
int SettingWidget::getWaterMode(bool rough, bool lastWheel)
{
    int m = materialIndex();
    auto on = [&](int k) { return waterCheck[m][k] ? waterCheck[m][k]->isChecked() : true; };
    bool mid, last;
    if (rough) {
        mid = on(0);
        last = on(1);
    } else {
        mid = on(2);
        last = lastWheel ? on(3) : on(2);
    }
    return (mid ? 1 : 0) | (last ? 2 : 0);
}

//仕上げ平/V・鏡面平/V の周回数（0=Auto 仕上げのみ）
int SettingWidget::getWheelPassCount(int wheel)
{
    int k;
    if      (wheel == WheelFinishFlat)  k = 0;
    else if (wheel == WheelFinishBevel) k = 1;
    else if (wheel == WheelPolishFlat)  k = 2;
    else if (wheel == WheelPolishBevel) k = 3;
    else return 1;
    if (!passCountCombo[k]) return (k < 2) ? 0 : 3;
    return passCountCombo[k]->currentIndex();
}

//鏡面 1周ごとに寄せる量(um)
int SettingWidget::getPolishStepUm()
{
    return polishStepEdit ? polishStepEdit->text().toInt() : 0;
}

//粗削り回数の閾値をゲット
int SettingWidget::getRoughCutTimeThreshold()
{
    if (Global::materialType == "GL")
        return ui->lineEditRoughCutTimeThre_GL->text().toInt();
    else if (Global::materialType == "PL")
        return ui->lineEditRoughCutTimeThre_PL->text().toInt();
    else if (Global::materialType == "PC")
        return ui->lineEditRoughCutTimeThre_PL->text().toInt();
    else if (Global::materialType == "TR")
        return ui->lineEditRoughCutTimeThre_TR->text().toInt();
    else //if (Global::materialType == "HI")
        return ui->lineEditRoughCutTimeThre_HI->text().toInt();
}

//パラメータデータをヒストリーにコピーする
void SettingWidget::saveParameterData( bool init)
{
#if true
    //マスターをコピー
    for(int i = SelectTemp; i < SelectParameterCount; ++ i){
        selectParameterHistory[i] = 0; //select_parameter[i];
    }
    for(int id = ValueTemp; id < ValueParameterCount; ++ id){
        float val = ALIGMENT_DB->get(id);
        valueParameterHistory[id] = val;
    }
    toast( "パラメータデータを記録しました",(QWidget*)(this->parent()));
#endif
    this->updateData();  //これは必須!
}

int SettingWidget::getRough1CutAmount()
{
    return ui->lineEditRough1CutAmount->text().toInt();
}

void SettingWidget::setLanguage(const QString &language)
{
    ui->current_lang->setText(language);
    emit languageChanged(language);
}

void SettingWidget::setVolume(int volume)
{
    volume = qBound(0, volume, 100);

    QString command = QString("amixer set Master %1%").arg(volume);

    QProcess process;
    process.start("sh", QStringList() << "-c" << command);
    process.waitForFinished();
}

void SettingWidget::setBrightness(int brightness)
{
    QFile file("/sys/class/backlight/rpi_backlight/brightness");
    if (!file.open(QIODevice::WriteOnly)) {
        qWarning() << "Failed to write brightness. Try running as root.";
        return;
    }
    file.write(QByteArray::number(brightness));
    file.close();
}

void SettingWidget::onChangeDateTime(const QDateTime &dateTime)
{
    QString command = QString("sudo /bin/date -s \"%1\"").arg(dateTime.toString("yyyy-MM-dd hh:mm"));
    system(command.toStdString().c_str());
}

void SettingWidget::updateAdjustSize(double value)
{
    CustomLabel *label = ui->tabWidget->findChild<CustomLabel *>(curSelectedLabel);
    QString objName = label->objectName();
    QString sValue = (label->property("offset").toString() == "true" && value > 0 ? "+" : "") + STRF1(value); //下一桁にした
    label->setText(sValue);

    qDebug() << "Changed value of" << objName << "as" << value;

    if (objName.endsWith("_bevelPosition") || objName.endsWith("_maxPosition") || objName.endsWith("_centerBevel") ||
        objName.endsWith("_centerBevelThinest") || objName.endsWith("_centerGrooveAll")) {
        applyBevelParamToPreview(objName, STRF1(value)); //下一桁にした
    }
}

void SettingWidget::applyBevelParamToPreview(const QString& type, const QString& value)
{
    qDebug() << "Updated bevel parameter" << "as" << value << "from" << type ;

    // TODO: regenerate 3D data regarding to change in bevel parameter value.
    // if (type.endsWith("_cmb")) { // if ratio for bevel curve is changed
    //    QStringList items = value.split(":");
//      DATA_3D->updateBevel(items[0].toDouble(), 0/*mm*/);
    //    ui->perspective_3d_view->updatePreviewData();
    //}
}

void SettingWidget::sendDefaultData()
{
#if false
    value_parameter[ValueFrameSize_PLA] = ui->offset_plBevel->text().toDouble();
    value_parameter[ValueFrameSize_METAL] = ui->offset_meBevel->text().toDouble();
    value_parameter[ValueFrameSize_Groove] = ui->offset_groove->text().toDouble();
    value_parameter[ValueChuck_PLA] = ui->clamp_plasticPressure->text().toDouble();
    value_parameter[ValueChuck_PC] = ui->clamp_polycarbonatePressure->text().toDouble();
    value_parameter[ValueChuck_HI] = ui->clamp_hiIndexPressure->text().toDouble();
    value_parameter[ValueChuck_TRI] = ui->clamp_trivexPressure->text().toDouble();
    value_parameter[ValueChuck_Glass] = ui->clamp_glassPressure->text().toDouble();
#endif
}

///
/// このページのアップデート
///
void SettingWidget::updateData()
{
    ui->generalMachinVersion->setText(mecha_version);
    //Valueテーブルが書き換えられたらイベントを削除
    disconnect(ui->tableWidget_valueP, &QTableWidget::itemChanged, this, &SettingWidget::onValueChanged);
    //Selectテーブルが書き換えられたらイベントを削除
    disconnect(ui->tableWidget_selectP, &QTableWidget::itemChanged, this, &SettingWidget::onSelectChanged);

    //フォントの設定 (例: 10pt, Arial)
    QFont font("Arial", 10);
#if false
    //Select パラメータテーブルを表示する/////
    ui->tableWidget_selectP->setFont(font); // すべてのセルのフォントを指定
    //いったん全部の行を削除
    ui->tableWidget_selectP->setRowCount(0);
    for(int i = SelectTemp, row = 0; i < SelectParameterCount; ++i){
        QString para_name = select_parameter_string[i];
        //まずパラメータ名が存在しなければスルーする
        if(para_name == "")
            continue;
        //パラメータ名が存在すれば行を追加
        ui->tableWidget_selectP->insertRow(row);

        //テーブルにENUMを表示(Col=0)
        QTableWidgetItem *itemEnum = new QTableWidgetItem();
        itemEnum->setTextAlignment( Qt::AlignCenter);
        QString enumstr = QString::number(i);
        itemEnum->setText(enumstr);
        ui->tableWidget_selectP->setItem(row, 0, itemEnum);
        itemEnum->setFlags(itemEnum->flags() & ~Qt::ItemIsEditable); //書き換え禁止
        //テーブルにパラメータ名称を表示(Col=1)
        QTableWidgetItem *itemName = new QTableWidgetItem();
        itemName->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter); //名前だけ左よせ
        itemName->setText(para_name);
        ui->tableWidget_selectP->setItem(row, 1, itemName);
        itemName->setFlags(itemName->flags() & ~Qt::ItemIsEditable); //書き換え禁止
        //テーブルに値を表示(Col=1)
        QTableWidgetItem *itemSelect = new QTableWidgetItem();
        itemSelect->setTextAlignment( Qt::AlignCenter);
        uint value = select_parameter[i];
        itemSelect->setText(QString::number(value));
        ui->tableWidget_selectP->setItem(row, 2, itemSelect);
        //バックアップデータ(Col=3)
        QTableWidgetItem *bkupSelect = new QTableWidgetItem();
        bkupSelect->setTextAlignment( Qt::AlignCenter);
        value = selectParameterHistory[i];
        bkupSelect->setText(QString::number(value));
        ui->tableWidget_selectP->setItem(row, 3, bkupSelect);
        bkupSelect->setFlags(bkupSelect->flags() & ~Qt::ItemIsEditable); //書き換え禁止
        ++row;
    //    qDebug() << "value_parameter" << i << value << para_name;
    }
    // 2列目（index 1）の幅を内容に合わせて自動調整
    ui->tableWidget_selectP->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
#endif
    //Valueパラメータテーブルを表示する/////
    ui->tableWidget_valueP->setFont(font); // すべてのセルのフォントを指定
    //いったん全部の行を削除
    ui->tableWidget_valueP->setRowCount(0);
    for(int i = ValueTemp, row = 0; i < ValueParameterCount; ++i){
    //  QString para_name = value_parameter_string[i];
        QString para_name = ALIGMENT_DB->valueDataName[i];
        //まずパラメータ名が存在しなければスルーする
        if(para_name == "")
            continue;
        //パラメータ名が存在すれば行を追加
        //int row = ui->tableWidget_valueP->rowCount();
        ui->tableWidget_valueP->insertRow(row);
        //テーブルにENUMを表示(Col=0)
        QTableWidgetItem *itemEnum = new QTableWidgetItem();
        itemEnum->setTextAlignment( Qt::AlignCenter);
        QString enumstr = QString::number(i);
        itemEnum->setText(enumstr);
        ui->tableWidget_valueP->setItem(row, 0, itemEnum);
        itemEnum->setFlags(itemEnum->flags() & ~Qt::ItemIsEditable); //書き換え禁止
        //テーブルにパラメータ名称を表示(Col=1)
        QTableWidgetItem *itemName = new QTableWidgetItem();
        itemName->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        //QString name = value_parameter_string[i];
        itemName->setText(para_name);
        ui->tableWidget_valueP->setItem(row, 1, itemName);
        itemName->setFlags(itemName->flags() & ~Qt::ItemIsEditable); //書き換え禁止
        //テーブルに値を表示(Col=2)
        QTableWidgetItem *itemValue = new QTableWidgetItem();
        itemValue->setTextAlignment( Qt::AlignCenter);
    //  float value = value_parameter[i];
        float value = ALIGMENT_DB->get(i);
        itemValue->setText(QString::number(value,'f',2)); //下2桁
        ui->tableWidget_valueP->setItem(row, 2, itemValue);
        //バックアップデータ(Col=3)
        QTableWidgetItem *bkupValue = new QTableWidgetItem();
        bkupValue->setTextAlignment( Qt::AlignCenter);
         value = valueParameterHistory[i];
        bkupValue->setText(QString::number(value,'f',2)); //下2桁
        ui->tableWidget_valueP->setItem(row, 3, bkupValue);
        bkupValue->setFlags(bkupValue->flags() & ~Qt::ItemIsEditable); //書き換え禁止
        ++row;
        //qDebug() << "value_parameter" << i << value << para_name;
    }
    // 2列目（index 1）の幅を内容に合わせて自動調整
    ui->tableWidget_valueP->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);

    //マスターとスレーブを比較して違いがあれば赤にする
    comparePatameterTable();

    //Valueテーブルが書き換えられた時に発生するイベントを登録
    connect(ui->tableWidget_valueP, &QTableWidget::itemChanged, this, &SettingWidget::onValueChanged);
    //Selectテーブルが書き換えられたに発生するイベントを登録
    connect(ui->tableWidget_selectP, &QTableWidget::itemChanged, this, &SettingWidget::onSelectChanged);
    ///ここまで//////
    updateLensData();
}

///
/// \brief Select,Valueパラメータテーブルのマスターとスレーブを比較して違いがあれば赤にする
///
void SettingWidget::comparePatameterTable()
{
    //セレクトパラメータのマスターとバックアップを比較して違うならば赤にする
    int rows = ui->tableWidget_selectP->rowCount();
    for (int r = 0; r < rows; ++r) {
        QTableWidgetItem *item1 = ui->tableWidget_selectP->item(r, 2);
        QTableWidgetItem *item2 = ui->tableWidget_selectP->item(r, 3);
        QString text1 = item1 ? item1->text() : "";
        QString text2 = item2 ? item2->text() : "";
        // 値が違うなら色をつける
        if (text1 != text2) {
            // 背景色を薄い赤に設定
            item1->setBackground(QBrush(QColor(255, 200, 200)));
        } else {
            // 同じなら色を白（デフォルト）に戻す
            if (item1) {
                item1->setBackground(QBrush(Qt::white));
            }
        }
    }
    //Valueパラメータのマスターとバックアップを比較して違うならば赤にする
    rows = ui->tableWidget_valueP->rowCount();
    for (int r = 0; r < rows; ++r) {
        QTableWidgetItem *item1 = ui->tableWidget_valueP->item(r, 2);
        QTableWidgetItem *item2 = ui->tableWidget_valueP->item(r, 3);
        QString text1 = item1 ? item1->text() : "";
        QString text2 = item2 ? item2->text() : "";
        // 値が違うなら色をつける
        if (text1 != text2) {
            // 背景色を薄い赤に設定
            item1->setBackground(QBrush(QColor(255, 200, 200)));
        } else {
            // 同じなら色を白（デフォルト）に戻す
            if (item1) {
                item1->setBackground(QBrush(Qt::white));
            }
        }
    }
}

///
/// \brief SettingWidget::updateData()から呼ばれる。
/// このページ表示のアップデート
///
void SettingWidget::updateLensData()
{
     qDebug() << "SettingWidget::updateLensData()";
    if(Global::lensSide == Side::None){
        qDebug() << "updateLensData == 0 Error!"; //
    }

    ui->perspective_2d_view->setDisplayMode(ShowMode::SectionMode, Global::lensSide);
    DATA_3D->updateDataL3D(DATA_2D->getModifiedPoints(Global::lensSide), DATA_2D->lensFrameZ);
    ui->perspective_3d_view->updatePreviewData();
}

bool SettingWidget::eventFilter(QObject *obj, QEvent *event) {
    if(event->type() == QEvent::MouseButtonPress) {
        QString objectName = obj->objectName();
        QString numpad = obj->property("numpad").toString();

        if(numpad == "show") {
            if(ui->tabWidget->currentWidget()->objectName() == "default_setting") {
            }

            CustomLabel *label = obj->findChild<CustomLabel *>();
            QString text = label->text();
            if(text.contains("+")) {
                text.remove("+");
            }
            curSelectedLabel = label->objectName();
            numpadPopup->setSizeAdjuster(curSelectedLabel, text.toDouble());
            return true;
        }

        bool keyboard = obj->property("keyboard").toBool();
        if(keyboard) {
            Keyboard *keyboardWidget = new Keyboard();
            // keyboardWidget->setAttribute(Qt::WA_DeleteOnClose); // Optional: auto-delete on close
            keyboardWidget->show();
            connect(keyboardWidget, &Keyboard::textEntered, this, [this, objectName, keyboardWidget](const QString &text) {
                if(text == "enter") {
                    keyboardWidget->close();
                    return;
                }
                CustomLabel *label = ui->tabWidget->findChild<CustomLabel *>(objectName);
                if(label) label->setText(text);
            });
        }

        // General
        if(objectName == "information") ui->general_stack->setCurrentWidget(ui->info_view);
        else if (objectName == "software_update") ui->general_stack->setCurrentWidget(ui->swUpdate_view);
        else if (objectName == "time") ui->general_stack->setCurrentWidget(ui->time_view);
        else if (objectName == "beep_sound") ui->general_stack->setCurrentWidget(ui->bs_view);
        else if (objectName == "language") ui->general_stack->setCurrentWidget(ui->lang_view);
        else if (objectName == "brightness") ui->general_stack->setCurrentWidget(ui->bright_view);

        // Device
        if (objectName == "com1" || objectName == "com2" || objectName == "com3") {
            if (objectName == "com1") ui->stack_devices->setCurrentWidget(ui->com1_view);
            else if (objectName == "com2") ui->stack_devices->setCurrentWidget(ui->com2_view);
            else if (objectName == "com3") ui->stack_devices->setCurrentWidget(ui->com3_view);

            ui->stack_devices->setVisible(true);
            ui->stack_device_details->setVisible(false);
        }

        // Calibration
        if (objectName == "horizontalWidget_213" || objectName == "horizontalWidget_392") {
            if (objectName == "horizontalWidget_213") ui->stackedWidget_3->setCurrentWidget(ui->page_selectP);
            else if (objectName == "horizontalWidget_392") ui->stackedWidget_3->setCurrentWidget(ui->page_valueP);
            ui->stack_devices->setVisible(true);
            ui->stack_device_details->setVisible(false);
        }

        if (objectName == "com1_devicetype" || objectName == "com2_devicetype" || objectName == "com3_devicetype") {
            ui->stack_devices->setVisible(false);
            ui->stack_device_details->setVisible(true);

            if (objectName == "com1_devicetype") ui->stack_device_details->setCurrentWidget(ui->com1_devicetype_view);
            else if (objectName == "com2_devicetype") ui->stack_device_details->setCurrentWidget(ui->com2_devicetype_view);
            else if (objectName == "com3_devicetype") ui->stack_device_details->setCurrentWidget(ui->com3_devicetype_view);
        }

        // Default
        ui->stack_views->setVisible(false);
        if (objectName == "item_plastic_bevel" || objectName == "item_metal_bevel" || objectName == "item_groove") {
            if (objectName == "item_plastic_bevel") ui->stack_bevel_pos->setCurrentWidget(ui->plastic_view);
            else if (objectName == "item_metal_bevel") ui->stack_bevel_pos->setCurrentWidget(ui->metal_view);
            else if (objectName == "item_groove") ui->stack_bevel_pos->setCurrentWidget(ui->groove_view);

            ui->stack_bevel_pos->setVisible(true);
            ui->stack_bevel_pos_detail->setVisible(false);
        }

        if (objectName.startsWith("plastic_") || objectName.startsWith("metal_") || objectName.startsWith("groove_")) {
            ui->stack_bevel_pos->setVisible(false);
            ui->stack_bevel_pos_detail->setVisible(true);
            ui->stack_views->setVisible(true);

            if (objectName == "plastic_0_5") ui->stack_bevel_pos_detail->setCurrentWidget(ui->plastic_view_0_5);
            else if (objectName == "plastic_5") ui->stack_bevel_pos_detail->setCurrentWidget(ui->plastic_view_5);
            else if (objectName == "plastic_m_0_5") ui->stack_bevel_pos_detail->setCurrentWidget(ui->plastic_view_m_0_5);
            else if (objectName == "plastic_m_5") ui->stack_bevel_pos_detail->setCurrentWidget(ui->plastic_view_m_5);
            else if (objectName == "metal_0_5") ui->stack_bevel_pos_detail->setCurrentWidget(ui->metal_view_0_5);
            else if (objectName == "metal_5") ui->stack_bevel_pos_detail->setCurrentWidget(ui->metal_view_5);
            else if (objectName == "metal_m_0_5") ui->stack_bevel_pos_detail->setCurrentWidget(ui->metal_view_m_0_5);
            else if (objectName == "metal_m_5") ui->stack_bevel_pos_detail->setCurrentWidget(ui->metal_view_m_5);
            else if (objectName == "groove_0_5") ui->stack_bevel_pos_detail->setCurrentWidget(ui->groove_view_0_5);
            else if (objectName == "groove_5") ui->stack_bevel_pos_detail->setCurrentWidget(ui->groove_view_5);
            else if (objectName == "groove_m_0_5") ui->stack_bevel_pos_detail->setCurrentWidget(ui->groove_view_m_0_5);
            else if (objectName == "groove_m_5") ui->stack_bevel_pos_detail->setCurrentWidget(ui->groove_view_m_5);
            QString rowPrefix;
            if      (objectName == "plastic_0_5")   rowPrefix = "pl_plus_0";
            else if (objectName == "plastic_5")     rowPrefix = "pl_plus_5";
            else if (objectName == "plastic_m_0_5") rowPrefix = "pl_minus_0";
            else if (objectName == "plastic_m_5")   rowPrefix = "pl_minus_5";
            else if (objectName == "metal_0_5")     rowPrefix = "m_plus_0";
            else if (objectName == "metal_5")       rowPrefix = "m_plus_5";
            else if (objectName == "metal_m_0_5")   rowPrefix = "m_minus_0";
            else if (objectName == "metal_m_5")     rowPrefix = "m_minus_5";
            else if (objectName == "groove_0_5")    rowPrefix = "groove_plus_0";
            else if (objectName == "groove_5")      rowPrefix = "groove_plus_5";
            else if (objectName == "groove_m_0_5")  rowPrefix = "groove_minus_0";
            else if (objectName == "groove_m_5")    rowPrefix = "groove_minus_5";
            if (!rowPrefix.isEmpty()) {
                g_mainWindow->bevelSettingDefault(rowPrefix + "_cmb"); //行オーバーライドでシミュレーション
                updateLensData(); //このページのプレビューを再描画
            }
        }
    }
    return true;
}

void SettingWidget::initUi()
{
    numpadPopup = new NumpadPopup(this, this);

    QFile qssFile("./assets/qss/settings.qss");
    qssFile.open(QIODevice::ReadOnly);
    setStyleSheet(qssFile.readAll());

    connect(ui->return_btn, &CustomLabel::mousePressed, this, &SettingWidget::onReturnBtnPressed);

    QList<QWidget*> allWidgets = this->findChildren<QWidget*>();
    for (QWidget* w : allWidgets) {
        if (w->property("class").toString() == "submenu") {
            w->installEventFilter(this);
        }

        QString objName = w->objectName();
        if(w->property("show_popup").toBool()) {
            QString className = QString::fromUtf8(w->metaObject()->className());
            if (className == "ClickableLabel") {
                connect((CustomLabel*)w, &CustomLabel::mousePressed, this, [this, objName]() {
                    qDebug() << "objName:" << objName;
                    if (objName == "lbl_self_calib_travel" || objName == "lbl_self_calib_lmu" || objName == "lbl_self_calib_tools") {
                        AlignmentDlg dlg(objName, this); dlg.exec();
                    } else if (objName == "lbl_parameter_reset") {
                        QMessageBox::StandardButton reply = QMessageBox::warning(this, "注意", "本当にパラメータを初期化していいですか？",QMessageBox::No | QMessageBox::Yes, QMessageBox::No);
                        if (reply == QMessageBox::Yes) {
                            ALIGMENT_DB->SetDefaultParameter(); //パラメータをデフォルトで作成
                        }
                    }
                    else  if (objName == "lbl_parameter_upload") {
                        QMessageBox::warning(nullptr, "すみません", objName + "その機能はまだ実装していません");
                    }
                    else  if (objName == "lbl_parameter_download") {
                        QMessageBox::warning(nullptr, "すみません", objName + "その機能はまだ実装していません");
                    }
                    else  if (objName == "lbl_device_com1") {
                        /*
                        //実装例 ファイラーを表示する
                        QFileSystemModel *model = new QFileSystemModel;
                        model->setRootPath("");
                        model->setFilter(QDir::AllEntries);
                        QTreeView *treeView = new QTreeView;
                        treeView->setModel(model);
                        treeView->setColumnWidth(0, 250);
                        treeView->setWindowTitle("QFileSystemModel Example");
                        treeView->resize(600, 400);
                        treeView->show();
                        */
                        // ローカルファイルパスをURL形式（file:///...）に変換して開く
                        bool success = QDesktopServices::openUrl(QUrl::fromLocalFile("log"));
                        if (!success) {
                            // エラーハンドリング（フォルダが存在しない場合など）
                            QMessageBox::warning(nullptr, "エラー", "ログの4フォルダがありません");
                        }
                    }
                    else{
                        QMessageBox::warning(nullptr, "すみません", objName + "その機能はまだ実装していません");
                    }

                });
            } else if (className == "CustomLabel") {
                connect((ClickableLabel*)w, &ClickableLabel::mousePressed, this, [this, w]() {
                    QMessageBox::question(this, "Confirm", "Are you sure to apply this item?", QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok);
                });
            }
        }
    }

    // Initialize the settings for COM
    QStringList baudRates = {"2400", "4800", "9600", "14400", "19200", "38400"};
    QStringList comValues = {"0", "1", "2"};
    ui->cmb_com1_baudRate->addItems(baudRates); ui->cmb_com2_baudRate->addItems(baudRates); ui->cmb_com3_baudRate->addItems(baudRates);
    ui->cmb_com1_stopBits->addItems(comValues); ui->cmb_com2_stopBits->addItems(comValues); ui->cmb_com3_stopBits->addItems(comValues);
    ui->cmb_com1_handshake->addItems(comValues); ui->cmb_com2_handshake->addItems(comValues); ui->cmb_com3_handshake->addItems(comValues);
    ui->cmb_com1_parity->addItems(comValues); ui->cmb_com2_parity->addItems(comValues); ui->cmb_com3_parity->addItems(comValues);
    ui->cmb_com1_flow->addItems(comValues); ui->cmb_com2_flow->addItems(comValues); ui->cmb_com3_flow->addItems(comValues);

    // Initialize the settings for bevel/groove position
    QStringList bevelPositions;
    for (int i = 100; i >= 0; i -= 10) {
        bevelPositions.append(QString("%1:%2").arg(i).arg(100 - i));
    }

    QStringList bevelParamPrefixes = {"groove_minus_0", "groove_minus_5", "groove_plus_0", "groove_plus_5", "m_minus_0",
                                      "m_minus_5", "m_plus_0", "m_plus_5", "pl_minus_0", "pl_minus_5", "pl_plus_0", "pl_plus_5"};
    for (QString prefix : bevelParamPrefixes) {
        QComboBox* combo = findChild<QComboBox*>(prefix + "_cmb");
        combo->addItems(bevelPositions);
    }

    // Initialize the default settings
    ui->eye_point_height_cmb->addItems(SETTING_DB->heightTypes);
    ui->center_point_cmb->addItems(SETTING_DB->centerModes);
    ui->frame_type_cmb->addItems(SETTING_DB->frameTypes);
    ui->operation_mode_cmb->addItems(SETTING_DB->operationModes);
    ui->door_opens_to_cmb->addItems(SETTING_DB->doorSafetyModes);

    ui->stack_views->setVisible(false);

    ui->perspective_2d_view->initStatus(2);
    ui->perspective_3d_view->initStatus();
    ui->perspective_3d_view->setFOVY(7);
    connect(ui->perspective_3d_view, &Lens3DPreviewer::updateZAngle, this, [=](double angle) {
#if false  //20260725
        int refinedAngle = (((int)(angle - 90) % 360) + 360) % 360;
        ui->perspective_2d_view->setSectionIndex(int(DATA_LEN * refinedAngle / 360.0));
#else
        int sectionIdx = int(DATA_LEN * ((((int)(-angle - 90) % 360) + 360) % 360) / 360.0);
        ui->perspective_2d_view->setSectionIndex(sectionIdx);   //sectionIdxはVCA座標系
#endif
    });

    // Initialize UI from setting db
    QJsonArray records = SETTING_DB->getRecords();
    QJsonObject record = records[0].toObject();

    QList<CustomLabel *> allLabels = ui->tabWidget->findChildren<CustomLabel *>();
    QList<CustomLabel *> valueLabels;
    for(CustomLabel *label : allLabels) {
        if(label->property("settings").toBool()) valueLabels.append(label);
    }

    for(CustomLabel *label : valueLabels) {
        QString labelName = label->objectName();
        if (record.contains(labelName)) {
            label->setText(getDefaultValue(labelName));
        }

        if (labelName.contains("_sub")) {
            QString parentLabel = labelName;
            parentLabel.remove("_sub");
            label->setText(record.value(parentLabel).toString());
        }
        //設定値を変更したときのイベント設定
        connect(label, &CustomLabel::textChanged, this, [this, label](const QString &text) {
            SETTING_DB->set(label->objectName(), text); // Save the changed value.
            applyValue(label->objectName(), text.toDouble()); //設定値を変更したときに別の処理をする
        //  qDebug() << "////// Will Changed Default Value////// ";
        });
    }

    QList<QComboBox *> allComboBoxes = ui->tabWidget->findChildren<QComboBox *>();
    for(QComboBox *combo : allComboBoxes) {
        if(!combo->property("settings").toBool()) continue;
        QString comboName = combo->objectName();
        if(record.contains(comboName)) {
            QString value = record.value(comboName).toString();
            combo->setCurrentText(value);
        }

        connect(combo, &QComboBox::currentTextChanged, this, [=]() {
            qDebug() << "Changed value of" << comboName << "as" << combo->currentText();
            SETTING_DB->set(comboName, combo->currentText()); // Save the changed value.
            if (bevelParamPrefixes.contains(comboName.left(comboName.length() - 4))) {
                applyBevelParamToPreview(comboName, combo->currentText());
            }

            applySelection(comboName, combo->currentText());
        });
    }

    com1DeviceType = record.value("com1_deviceType").toString();
    com2DeviceType = record.value("com2_deviceType").toString();
    com3DeviceType = record.value("com3_deviceType").toString();
    language = record.value("generalLanguage").toString();

    QDateTime now = QDateTime::currentDateTime();
    ui->dateTimeEdit->setDateTime(now);

// #ifndef Q_OS_WIN // For Windows-specific code ashida
     int systemVolume = getSystemVolume();
     int systemBrightness = getBrightness();
// #else
//    int systemVolume = -1;
//    int systemBrightness = -1;
//#endif
    ui->sound_slider->setValue((systemVolume == -1 ) ? 0 : systemVolume);
    ui->bright_slider->setValue((systemBrightness == -1) ? 0 : systemBrightness);

    connect(ui->dateTimeEdit, &QDateTimeEdit::dateTimeChanged, this, &SettingWidget::onChangeDateTime);
    connect(ui->sound_slider, &QSlider::valueChanged, this, &SettingWidget::setVolume);
    connect(ui->bright_slider, &QSlider::valueChanged, this, &SettingWidget::setBrightness);
    // Connect language radio buttons
    QList<QRadioButton*> langButtons = ui->lang_view->findChildren<QRadioButton*>();
    for(QRadioButton* radio : langButtons) {
        if(radio->text() == language)  radio->setChecked(true);
        connect(radio, &QRadioButton::toggled, this, [this, radio](bool checked) {
            if(checked) setLanguage(radio->text());
        });
    }

    setupDeviceTypeRadios(ui->com1_deviceTypes, com1DeviceType, "com1_deviceType");
    setupDeviceTypeRadios(ui->com2_deviceTypes, com2DeviceType, "com2_deviceType");
    setupDeviceTypeRadios(ui->com3_deviceTypes, com3DeviceType, "com3_deviceType");

    ui->stack_device_details->setVisible(false);
    ui->stack_bevel_pos_detail->setVisible(false);

    ui->generalModelNum->setText("N/A");
    ui->generalSoftwareVersion->setText(console_version);
    ui->generalManufacturingDate->setText("N/A");
    int totalWheelCount = 0;
    //for (int i = 1; i <= 10; ++i) totalWheelCount += wheel_count[i];
    ui->generalTotalCount->setText(STR(totalWheelCount));
    ui->generalSerialNum->setText(serial_number);
}

void SettingWidget::setupDeviceTypeRadios(QWidget* container, QString deviceType, const QString settingKey) {
    QList<QRadioButton*> buttons = container->findChildren<QRadioButton*>();
    for (QRadioButton* radio : buttons) {
        if (radio->text() == deviceType) radio->setChecked(true);
        connect(radio, &QRadioButton::toggled, this, [this, settingKey, radio](bool checked) {
            if (checked) {
                SETTING_DB->set(settingKey, radio->text());
            }
        });
    }
}

///
/// \brief 自作関数 デフォルトヤゲンパラメータの表示を書き換える
/// \param key
/// \param dataText
///
void SettingWidget::mySetTextWedget(const QString& objectName, const QString& dataText)
{
    //☆苦労して苦労して下記の書式ができた☆彡
    CustomLabel *label = ui->tabWidget->findChild<CustomLabel *>(objectName);
    if(label) label->setText(dataText);
}

QString SettingWidget::getDefaultValue(const QString& key)
{
    QString value = SETTING_DB->get(key);
     if (!value.trimmed().isEmpty()) return value;

    if (key == "offset_plBevel") {
    //    return STR(value_initial[ValueFrameSize_PLA]);
        return STR(0.0);
    } else if (key == "offset_meBevel") {
    //    return STR(value_initial[ValueFrameSize_METAL]);
        return STR(0.0);
    } else if (key == "offset_groove") {
    //    return STR(value_initial[ValueFrameSize_Groove]);
        return STR(0.0);
    } else if (key == "clamp_plasticPressure") {
    //    return STR(value_initial[ValueChuck_PLA]);
        return STR(0.0);
    } else if (key == "clamp_polycarbonatePressure") {
    //    return STR(value_initial[ValueChuck_PC]);
        return STR(0.0);
    } else if (key == "clamp_hiIndexPressure") {
    //    return STR(value_initial[ValueChuck_HI]);
        return STR(0.0);
    } else if (key == "clamp_trivexPressure") {
    //    return STR(value_initial[ValueChuck_TRI]);
        return STR(0.0);
    } else if (key == "clamp_glassPressure") {
    //    return STR(value_initial[ValueChuck_Glass]);
        return STR(0.0);
    }
    return value;
}

///
/// \brief 設定値を変更したときに、別の処理をしたいときに記述します
/// \param objName
/// \param val
///
void SettingWidget::applyValue(const QString & objName, double val)
{
    if (objName == "offset_plBevel") {
        ;//
    } else if (objName == "offset_meBevel") {
        ;//
    } else if (objName == "offset_groove") {
        ;//
    } else if (objName == "clamp_plasticPressure") {
        ;//
    } else if (objName == "clamp_polycarbonatePressure") {
        ;//
    } else if (objName == "clamp_hiIndexPressure") {
        ;//
    } else if (objName == "clamp_trivexPressure") {
        ;//
    } else if (objName == "clamp_glassPressure") {
        ;//

    } else if (objName.startsWith("pl_")) {
        // Plastic bevel position
            // if (objName.endsWith("_bevelPosition")) ;//
            // if (objName.endsWith("_maxPosition"))  ;//
            // if (objName.endsWith("_centerBevel")) ;//
        g_mainWindow->bevelSettingDefault(objName);
        updateLensData(); 
    } else if (objName.startsWith("m_"))  {
        //Metal bevel position
            // if (objName.endsWith("_bevelPosition")) ;//
            // if (objName.endsWith("_maxPosition")) ;//
            // if (objName.endsWith("_centerBevel")) ;
        g_mainWindow->bevelSettingDefault(objName);
        updateLensData();
    } else if (objName.startsWith("groove_")) {
        // Groove position
            // if (objName.endsWith("_bevelPosition")) ;//
            // if (objName.endsWith("_maxPosition")) ;//
            // if (objName.endsWith("_centerBevelThinest")) ;//
            // if (objName.endsWith("_centerGrooveAll")) ;//
        g_mainWindow->bevelSettingDefault(objName);
        updateLensData();
    }
}

void SettingWidget::applySelection(const QString& objName, const QString& value)
{
    if (objName == "door_opens_to_cmb") { // Door safty
        ;//
    } else if (objName.startsWith("pl_")) { // Plastic bevel position ratio
        g_mainWindow->bevelSettingDefault(objName);
        updateLensData();
    } else if (objName.startsWith("m_")) { // Metal bevel position ratio
        g_mainWindow->bevelSettingDefault(objName);
        updateLensData();
    } else if (objName.startsWith("groove_")) { // Groove position ratio
        g_mainWindow->bevelSettingDefault(objName);
        updateLensData();
    }
}
