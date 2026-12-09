#include "alignmentdlg.h"
#include "ui_alignmentdlg.h"

#include "../mecha/mecha.h"
#include "../utils/utils.h"
#include "../utils/alignmentdb.h"
#include "toastwidget.h"
#include <QTreeView>
#include <QFileSystemModel>

bool isWaitingChuckCatched;

AlignmentDlg::AlignmentDlg(const QString& objName, QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::AlignmentDlg)
{
    ui->setupUi(this);

    if (objName == "lbl_self_calib_travel") {
        actionType = "Travel";
        ui->lbl_status->setText(QStringLiteral("この機能はまだ実装していません"));
    } else if (objName == "lbl_self_calib_lmu") {
        actionType = "LMU";
        ui->lbl_status->setText(QStringLiteral("トレースアームのキャリブレーションを行います\nジグをセットしてから「OK」ボタンを押してください"));
    } else if (objName == "lbl_self_calib_tools") {
        actionType = "Tools";
        ui->lbl_status->setText(QStringLiteral("メカの原点復帰とパラメータの初期化をします"));
    } else {
        actionType = objName;
        ui->lbl_status->setText(objName + QStringLiteral(" のキャリブレーションを行います\nジグをセットしてから「OK」ボタンを押してください"));
    }
    setWindowTitle("Alignment for " + actionType);
}

///
/// \brief キャリブレーション開始ボタンでこれが実行
///
void AlignmentDlg::execAlignment()
{
#if false
    //クランプをチェック
    if (actionType == "LMU" && chuckStatus != Chuck_Catch) {
        /*
        if (Global::doorOpened) { ドアをチェック
            toast("Please close the door first.", (QWidget*)(this->parent()));
            if (Global::isTestWithoutMecha) Global::doorOpened = false;
            close();
            return;
        }
        ui->lbl_status->setText("Catching chuck...");
        //mecha_action(CR_Chuck, Chuck_Catch);
        isChuckCatching = true;
        waitForCondition(this,
             [=]() { return chuckStatus == Chuck_Catch; },
             [=]() {
                 isChuckCatching = false;
                 if (chuckStatus == Chuck_Catch) {
                     execAlignment();
                 }
             },
             [=]() {
                if (Global::isTestWithoutMecha) chuckStatus = Chuck_Catch;
                ui->lbl_status->setText("");
             },
             200, MAX_CHUCK_CATCH_TIME, Global::isTestWithoutMecha, "CR_Chuck->Chuck_Catch in startAlignment");
        return;
        */
        //クランプしていなかったらメッセージを出して終わり
        toast("Please Close the Chuck first....", (QWidget*)(this->parent()));
        close();
        return;
    }
#else
    //クランプが閉じゃないなら閉にする
//  if(actionType == "LMU" && chuckStatus != Chuck_Catch){
    if(chuckStatus != Chuck_Catch){
        MechaOrder(ChuckClose); //メカにCLOSE指示
        ui->lbl_status->setText(QStringLiteral("チャックしています・・・"));
        isChuckCatching = true;
        waitForCondition(this,
            [=]() { return chuckStatus == Chuck_Catch;
                   },   //動作が終了する条件
            [=]() { isChuckCatching = false;
                        if (chuckStatus == Chuck_Catch) {
                            execAlignment();  //この関数に戻ってくる（再帰関数）
                        }
                   },   //上記の条件がTRUEになったときの処理
            [=]() {  if (Global::isTestWithoutMecha) chuckStatus = Chuck_Catch;
                      ui->lbl_status->setText("");
                    },  //タイムアウトしたときの処理
            200, MAX_CHUCK_CATCH_TIME, Global::isTestWithoutMecha, "Chuck_Catch Time Over!!");
        return;
    }
    //
#endif
   // ui->lbl_status->setText("Aligning " + actionType + "...");
    ui->btn_ok->setEnabled(false); ui->btn_cancel->setEnabled(false);
    QString stoneMes = "\nAdjust to jog dial\nLong push to complete"; //砥石のキャリブレーションのコメント

    if (actionType == "Travel") {
        close();    //閉じる
        //toast(" This feature is not available.", (QWidget*)(this->parent()));
    } else if (actionType == "LMU") {
        //とりあえず トレースキャリブレーションにする
        ui->lbl_status->setText(QStringLiteral("トレースアームキャリブレーション中です・・・"));
        Global::AlignmentStatus = 0; //アライメント未に
        MechaStart("ALGNT"); //メカに指示
    } else if (actionType == "Tools") {
        //ここでメカの原点復帰をする
        SendValueDataAllAndHome(); //すべてのValueDataをメカに送信して原点復帰
        //toast("この機能はまだ実装していません", (QWidget*)(this->parent()));
        close();    //すぐ閉じる

    //---ここから各砥石のキャリブレーション--------
    } else if (actionType == "Plastic Roughing") {  //Wheel1
        Global::AlignmentStatus = 0; //アライメント未に
        ui->lbl_status->setText("[" + actionType + "] Calibration..." + stoneMes);
        MechaStart("ALGNW,1"); //メカに指示
    } else if (actionType == "Glass Roughing") {    //Wheel2
        Global::AlignmentStatus = 0; //アライメント未に
        ui->lbl_status->setText("[" + actionType + "] Calibration..." + stoneMes);
        MechaStart("ALGNW,2"); //メカに指示
    } else if (actionType == "Finish: V bevel") {   //Wheel3
        Global::AlignmentStatus = 0; //アライメント未に
        ui->lbl_status->setText("[" + actionType + "] Calibration..." + stoneMes);
        MechaStart("ALGNW,3"); //メカに指示
    } else if (actionType == "Finish: Flat") {      //Wheel4
        Global::AlignmentStatus = 0; //アライメント未に
        ui->lbl_status->setText("[" + actionType + "] Calibration..." + stoneMes);
        MechaStart("ALGNW,4"); //メカに指示
    } else if (actionType == "Polish: V bevel") {   //Wheel5
        Global::AlignmentStatus = 0; //アライメント未に
        ui->lbl_status->setText("[" + actionType + "] Calibration..." + stoneMes);
        MechaStart("ALGNW,5"); //メカに指示
    } else if (actionType == "Polish: Flat") {      //Wheel6
        Global::AlignmentStatus = 0; //アライメント未に
        ui->lbl_status->setText("[" + actionType + "] Calibration..." + stoneMes);
        MechaStart("ALGNW,6"); //メカに指示
    } else if (actionType == "Groove") {            //Wheel7
        Global::AlignmentStatus = 0; //アライメント未に
        ui->lbl_status->setText("[" + actionType + "] Calibration..." + stoneMes);
        MechaStart("ALGNW,7"); //メカに指示
    } else if (actionType == "Safety: Lower") {     //Wheel8
        Global::AlignmentStatus = 0; //アライメント未に
        ui->lbl_status->setText("[" + actionType + "] Calibration..." + stoneMes);
        MechaStart("ALGNW,8"); //メカに指示
    } else if (actionType == "Safety: Upper") {     //Wheel9
        Global::AlignmentStatus = 0; //アライメント未に
        ui->lbl_status->setText("[" + actionType + "] Calibration..." + stoneMes);
        MechaStart("ALGNW,9"); //メカに指示
    }

    // if (Global::isTestWithoutMecha) {
    //   mechaProcess = MP_Alignning;
    // }

    waitForCondition(this,
        [=]() { return Global::AlignmentStatus != 0; },   //終わりの条件
        [=]() { //toast("Calibration Done...", this); /* 終わったときの処理 */
            if(Global::AlignmentStatus == 1){
                ui->lbl_status->setText(QStringLiteral("キャリブレーションが完了しました"));
            }
            else{
                ui->lbl_status->setText(QStringLiteral("キャリブレーションが失敗しました"));
            }
            isAlignmentEnd = true;
            ui->btn_ok->setEnabled(true); ui->btn_cancel->setEnabled(true);
            /* close(); ダイアログを閉じたいとき */                                  },
        [=]() { ui->lbl_status->setText(""); }, //タイムアウトしたときの処理
        200, Global::isTestWithoutMecha ? (2 * 60 * 10000) : MAX_ALIGN_TIME, //2min待つ
        true, "Calibration startAlignment");
}

///
/// \brief キャリブレーション開始ボタンが押されたとき
///
void AlignmentDlg::on_btn_ok_clicked()
{
    if (!isAlignmentEnd) {
        execAlignment();
        return;
    }
//  if (alignmentStatus != AlignmentStatus_Normal) return;

    //アライメント値を書き出す
    //ALIGMENT_DB->save();
    close();
}

void AlignmentDlg::on_btn_cancel_clicked()
{
    if (isChuckCatching) {
        //mecha_action(CR_Chuck, Chuck_Release);
    }
    close();
}

AlignmentDlg::~AlignmentDlg()
{
    delete ui;
}



