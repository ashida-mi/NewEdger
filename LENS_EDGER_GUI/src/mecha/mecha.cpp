// mecha.cpp
//
//	mecha communication data
//

#include <QThread>
#include <QElapsedTimer>
#include <QStack>
#include <QPair>
#include <QMessageBox>
#include "mecha.h"
#include "../utils/utoolpath.h"
#include "../gui/mainwindow.h"
#include "../gui/settings.h"
#include "../mecha/cmif.h"
#include "../mecha/base64.h"
#include "../utils/alignmentdb.h"
#include "../utils/lensdatahandler.h"
#include "../utils/lensdatahandler3d.h"
//#include "../utils/settingdb.h"

//extern toolPath *toolPathInstance;

extern MainWindow* g_mainWindow;

char serial_number[16] = "0000000";
char console_version[VersionLength] = "8507-0000-000000";
char mecha_version[VersionLength];

enum chuck_status chuckStatus; //おいとく
enum shape_status ShapeStatus; //おいとく
enum tpath_status TpassStatus;
static bool RoughNextPending = false;   //粗N回: メカから TPATH_NEXT を受けた（次の周回を送る）

//厚み測定データ
int thickness_data_rf_height[ThickDataLength];  //単位 um
int thickness_data_rr_height[ThickDataLength];  //単位 um
int thickness_data_lf_height[ThickDataLength];  //単位 um
int thickness_data_lr_height[ThickDataLength];  //単位 um
int ShapeDataFromMecha[ThickDataLength];  //単位 um
static uint64_t common_timer; // = QDateTime::currentMSecsSinceEpoch(); //現在時刻を取得(ms)

//マテリアルデータ
int material_data[ThickDataLength];

int selectData[SelectParameterCount];
//float valueData[ValueParameterCount];

// Valueデータのペア型のスタックを定義
using valueDataPair = QPair<int, float>;
QStack<valueDataPair> valueDataStack;

bool IsAck;
bool AckSendRequest;
QByteArray pathDataAsci;    //ToolPathのBASE64(ASCII)
QByteArray shapeDataAsci;   //ShapeのBASE64(ASCII)
//QByteArray thickDataAsci;   //厚みデータのBASE64(ASCII)
static uint64_t transmit_time;
static int TryCount;  //失敗時のリトライ数


///
/// \brief メカにコマンドを送信する
/// \param id
///
void MechaOrder(enum MechaOrderId id)
{
    const QStringList commanStr =
    {   "",
        "HOME",
        "CHK,OPEN",
        "CHK,CLOSE",
        "CHK,MOVE",
        "STOP",
        "INTR",
        ""
    };
    commandSend(commanStr[id]);
}

///
/// \brief メカへ切削開始コマンドを送信
/// \param start "START" or "NEXT" or "THICK"
///
//void MechaStart(QString start, int rpm)
void MechaStart(QString commandStr)
{
    //QString commandStr = start;
    // commandStr.append(",");
    // commandStr.append(QString::number(rpm));
    commandSend(commandStr);
    //qDebug() << "COMMAND SEND:" <<commandStr;
}

//ツールパス＆開始コマンド送信シーケンス
static enum
{
    TpathSendSeqIdle,   // =0
    // TpathSendSeqBegin1,
    // TpathSendSeqBegin2,
    // TpathSendSeqBegin3,
    // TpathSendSeqBegin4,
    // TpathSendSeqBegin5,
    TpathSendSeqBegin,
    TpathSendSeqAckWait1,
    TpathSendSeqContinue,
    TpathSendSeqAckWait2,
    TpathSendSeqLast,
    TpathSendSeqAckWait3,
    TpathSendSeqComplete,
    TpathSendSeqError,
} tpathSendSeq;

//Shape送信シーケンス
static enum
{
    ShapeSendSeqIdle,   // =0
    ShapeSendSeqBegin,
    ShapeSendSeqAckWait1,
    ShapeSendSeqContinue,
    ShapeSendSeqAckWait2,
    ShapeSendSeqLast,
    ShapeSendSeqAckWait3,
    ShapeSendSeqComplete,
    ShapeSendSeqError,
} shapeSendSeq;

//Valueデータ送信シーケンス
static enum
{
    ValueDataSendIdele,
    ValueDataSendBegin,
    ValueDataSendAckWait,
    ValueDataSendComlete,
    ValueDataSendError,
} valueDataSendSeq;

//全部のValueデータ送信シーケンス
static enum
{
    ValueDataAllSendIdele,
    ValueDataAllSendBegin,
    ValueDataAllSendAckWait,
    ValueDataAllSendComlete,
    ValueDataAllSendError,
} valueDataAllSendSeq;


///
/// \brief メインの状態遷移シーケンス
///
void MainStatusSequence(void)
{
    mainStatus status = Global::MainStatus;
    QString wheelName
        ;
    switch (status)
    {
        //アイドル状態
    case MStatusIdle:
        break;

        //マテリアル測定
    case MStatusMaterial:
        commandSend("MATER"); //メカにマテリアル測定指示
        Global::MainStatus = MStatusMaterialWC; //測定待ち
        break;

        //マテリアル測定中
    case MStatusMaterialWC:
        break;

        //最初の加工開始（粗削り）
    case MStatusRounghStart:
        //砥石は砥石構成リストから
        Global::WheelSelect = Global::CurrentWheelList.at(Global::CurrentWheelIndex);
#if defined(GLOOVE_ONLY) //溝だけで終わりたい時
        MechaStart("START"); //最初の加工開始コマンドをメカに送信
        Global::MainStatus = MStatusRounghStartWC; //最初のTPATH待ち
#else
        //F/R面取りだけ実行したいとき
        if(ReadValueData(SafetyFrontOnly) || ReadValueData(SafetyRearOnly)){
            MechaStart("START"); //最初の加工開始コマンドをメカに送信
            Global::MainStatus = MStatusRounghStartWC; //最初のTPATH待ち
        }
        //通常は・・・
        else{
            //粗削りツールパス計算 時間がかかるので先に計算しておく ★ここで計算するとハングする→toast()が問題だった ★
            if(g_mainWindow->toolPathMake()){
                MechaStart("START"); //最初の加工開始コマンドをメカに送信
                Global::MainStatus = MStatusRounghStartWC; //最初のTPATH待ち
            }
            else{
                //失敗したら
                Global::MainStatus = MStatusError; //ステータスをError
            }
        }
#endif
        break;

    //最初のメカからの "TPATH_REQ"待ち
    case MStatusRounghStartWC:
        //この状態でメカから "TPATH_REQ" を受信したらステータスが "MStatusRough1" になる
        break;

    //粗削り開始
    case MStatusRough1:
#if defined(GLOOVE_ONLY)
        //溝だけで終わりたい時
        Global::WheelSelect = WheelGroove; //砥石を溝にして
        g_mainWindow->toolPathMake();      //ツールパス作成
#endif
        //面取りLower(Front)だけで終わりたい時
        if(ReadValueData(SafetyFrontOnly)){
            Global::WheelSelect = WheelSafetyLower; //砥石をFront面取りにして
            g_mainWindow->toolPathMake();      //ツールパス作成
        }
        //面取りUpper(Rear)だけで終わりたい時
        else if(ReadValueData(SafetyRearOnly)){
            Global::WheelSelect = WheelSafetyUpper; //砥石をRear面取りにして
            g_mainWindow->toolPathMake();      //ツールパス作成
        }

        g_mainWindow->toolPathSend();   //メカに粗削りツールパスを送る
        Global::MainStatus = MStatusRough1WC; //ステータスを粗完了待ち
        break;

    //粗完了待ち
    case MStatusRough1WC:
        break;

 // ここはあとで実装する
 //    case MStatusRough2:
 //        //砥石はそのまま粗2
 //        g_mainWindow->toolPathSend(2); //バッファ2番目
 //        Global::MainStatus = MStatusRough2WC; //ステータスを粗完了待ち
 //    case MStatusRough2WC:
 //        break;

    //一旦停止指示（厚み測定するときは一旦原点にもどらなければならないので）
    case MStatusPreComlete:
        commandSend("COMPLETE"); //メカに終了指示
        Global::MainStatus = MStatusPreComleteWC; //一旦停止待ち
        break;

    //一旦停止待ち
    case MStatusPreComleteWC:
        break;

    //厚み測定開始指示
    case MStatusThickness:
        //粗削り開始コマンドを送信
        MechaStart("THICK");
        Global::MainStatus = MStatusThicknessWC; //厚みデータ受信完了待ち
        break;

    //厚みデータ受信完了待ち
    case MStatusThicknessWC:
        break;

    //仕上げ切削開始
    case MStatusFinishStart:
        MechaStart("START");//加工開始コマンドを送信
        Global::MainStatus = MStatusFinishStartWC; //仕上げのTPATH待ち
        break;

    //仕上げのTPATH待ち
    case MStatusFinishStartWC:
        break;

     //マニュアル調整
    case MStatusWaitAdjust:
        break;

    //マニュアル調整中
    case MStatusWaitAdjustWC:
        break;

    //粗以外ツールパス作成＆送信
    case MStatusFinish:
        //砥石インデクスを進める
        Global::CurrentWheelIndex += 1;
        Global::WheelSelect = Global::CurrentWheelList.at(Global::CurrentWheelIndex);
        //デバッグ----------
             if(Global::WheelSelect== WheelPlaRough) wheelName = "WheelPlaRough";
        else if(Global::WheelSelect == WheelGlassRough) wheelName = "WheelGlassRough";
        else if(Global::WheelSelect == WheelFinishBevel) wheelName = "WheelFinishBevel";
        else if(Global::WheelSelect == WheelFinishFlat) wheelName = "WheelFinishFlat";
        else if(Global::WheelSelect == WheelPolishBevel) wheelName = "WheelPolishBevel";
        else if(Global::WheelSelect == WheelPolishFlat) wheelName = "WheelPolishFlat";
        else if(Global::WheelSelect == WheelGroove) wheelName = "WheelGroove";
        else if(Global::WheelSelect == WheelSafetyLower) wheelName = "WheelSafetyLower";
        else if(Global::WheelSelect == WheelSafetyUpper) wheelName = "WheelSafetyUpper";
        else wheelName = "???????";
        qDebug() << "***Next Wheel**** " << wheelName;
        //------------------

        //粗以外のツールパス計算して・・・
        if(g_mainWindow->toolPathMake()){
            //メカにツールパスを送る・・・
            g_mainWindow->toolPathSend();
            Global::MainStatus = MStatusFinishWC; //ステータスを仕上完了待ち
        }
        else{
            //失敗したら
            Global::MainStatus = MStatusError; //ステータスをError
        }
        //break; なくてもOK
    case MStatusFinishWC:
        break;

    case MStatusError:
        Global::MainStatus = MStatusEnd; //ステータスをEND
        break;

    case MStatusEnd:
        commandSend("COMPLETE"); //メカに終了指示
        //ここではまだ切削は終了していない
        qDebug() << "//Main Status End//";
        Global::MainStatus = MStatusIdle; //ステータスをアイドルにして
        //開始ボタンを有効に。 は別のとこでやっています
        break;
    default:
        break;
    }
}


///
/// \brief 全Valueパラメータを送信、原点復帰シーケンス
///
static void  ValueDataAllSendSequence(void)
{
    const uint64_t timeout = 2000;
    QString message; //static 外した 20261104
    const bool debugFLG = false; //true ならACKを待たない

    switch (valueDataAllSendSeq)
    {
        //転送開始
    case ValueDataAllSendBegin:
        //全部のValueパラメータカンマでつなげる (ex) "VADATA,0.00,1.20,45.65....."
        message.clear();
        message = "VADATA";
        for( int id = ValueTemp; id < ValueParameterCount; ++id){
            float val =  ReadValueData(id);
            QString str = QString::number(val, 'f', 2);
            message += "," + str;
        }
        commandSend(message);
        transmit_time = common_timer;
        //qDebug() << "transmit_time :" << transmit_time;

        valueDataAllSendSeq = ValueDataAllSendAckWait;
        break;
        //ACK待ち
    case ValueDataAllSendAckWait:
        if(IsAck){
            valueDataAllSendSeq = ValueDataAllSendComlete;
        }
        //タイムアウト
        else if (common_timer - transmit_time > timeout){
#if false  //タイムアウトを無視する場合
            valueDataAllSendSeq = ValueDataAllSendError;
#else      //タイムアウトでリトライする場合
            if(++TryCount > 2){
                //カウントオーバーしたらあきらめてエラーにする
                valueDataAllSendSeq = ValueDataAllSendError;
            }
            else{
                //再度トライする
                valueDataAllSendSeq = ValueDataAllSendBegin;
            }
#endif
        }
        //デバッグでACKをパス
        else if (debugFLG && common_timer - transmit_time >= 100){
            valueDataAllSendSeq = ValueDataAllSendComlete;
        }
        break;

        //パラメータ設定成功
    case ValueDataAllSendComlete:
        qDebug() << "ValueDataAllSendSeq Complete";
        valueDataAllSendSeq = ValueDataAllSendIdele;
        Global::InitialSequence = true; //初期化完了
        break;

        //エラー
    case ValueDataAllSendError:
        qDebug() << "ValueDataAllSendSeqError!!";
        valueDataAllSendSeq = ValueDataAllSendIdele;
        break;
    default:
        break;
    }
}

///
/// \brief Valueパラメータを送信するシーケンス
/// ★スタック(valueDataStack)で制御している★
///
static void  ValueDataSendSequence(void)
{
    const uint64_t timeout = 1500;
    valueDataPair data;
    static int id;
    static float value;
    QString message, idStr, valueStr;
    const bool debugFLG = false; //true ならACKを待たない
    static int tryCount;    //リトライ回数
    //static QElapsedTimer timer;
    qint64 elapsedMs;   //経過時間

    //スタックが空ならなにもしない
    if (valueDataStack.isEmpty()) {
        return;
    }
    //アイドルなら転送開始
    if(valueDataSendSeq == ValueDataSendIdele){
        tryCount = 0;
        valueDataSendSeq =  ValueDataSendBegin;
    }
    //転送開始
    switch (valueDataSendSeq)
    {
        //転送開始
    case ValueDataSendBegin:
        // 最新のデータを取得する（スタックは変化しない）
        data = valueDataStack.top();
        id = data.first;
        // //デバッグ 全パラメータ送信時間を計測する
        //if(id == ValueParameterCount - 1) timer.start(); // 計測開始
        idStr = QString::number(id);
        value = data.second;
        valueStr = QString::number(value);
        //送信メッセージを作る
        message = "VDATA," + idStr + "," + valueStr;
        commandSend(message);
        transmit_time = common_timer;
        valueDataSendSeq = ValueDataSendAckWait;
        break;
        //ACK待ち
    case ValueDataSendAckWait:
            if(IsAck){
                valueDataSendSeq = ValueDataSendComlete;
            }
            else if (common_timer - transmit_time > timeout){
                if(++tryCount > 2){
                    //リトライオーバーならエラーに
                    valueDataSendSeq = ValueDataSendError;
                }
                else{
                    //再試行
                    valueDataSendSeq = ValueDataSendBegin;
                }
            }
            //デバッグでACKをパス
            else if (debugFLG && common_timer - transmit_time >= 100){
                valueDataSendSeq = ValueDataSendComlete;
            }
            break;
        //成功
    case ValueDataSendComlete:
        valueDataStack.pop(); // データを削除
        //qDebug() << "ValueDataSendComlete ID:" << id << "value:" << value;
        // // デバッグ 全パラメータの転送時間を計測 経過時間を取得
        // if(id == ValueTemp){
        //     elapsedMs = timer.elapsed();
        //     qDebug() << "All Parameter Send Time(ms):" << elapsedMs;
        // }
        valueDataSendSeq = ValueDataSendIdele;
        break;
        //エラー
    case ValueDataSendError:
        valueDataStack.pop(); // エラーでもとりあえずデータを削除
        qDebug() << "ValueDataSendSeqError (;_;)";
        valueDataSendSeq = ValueDataSendIdele;
        break;
    default:
        break;
    }
}

///
/// \brief Tool Pathデータを送信するシーケンス
///
static void TpathSendSequence(QByteArray b64Data)
{
    const int RECORD_LEN = 1000;	//1回の長さ
    const uint64_t timeout = 2000;
    static int alllen, sendlen, lastLen;
    static int pos;
     QByteArray binArray; //static 外した 20261104
     QString message; //static 外した 20261104
     QString command = "TPATH";  //static 外した 20261104
    const bool debugFLG = false; //true ならACKを待たない
    static QElapsedTimer timer;
    qint64 elapsedMs;     //経過時間
    static int wheel;
    // ラムダ式をその場で実行して、内部領域をn文字分確保したQStringを1度だけ生成する 20261104
    thread_local QString startChar = []() {
        QString str;
        str.reserve(3); // 💡 あらかじめn文字分のメモリを確保
        return str;
    }(); // 末尾の () で即時実行

    switch (tpathSendSeq)
    {
        //ツールパス・最初のレコード送信
    // case TpathSendSeqBegin1:
    //     startChar = ",S,";  //シングル
    //     tpathSendSeq = TpathSendSeqBegin;
    //     break;
    // case TpathSendSeqBegin2:
    //     startChar = ",G,";  //溝
    //     tpathSendSeq = TpathSendSeqBegin;
    //     break;
    // case TpathSendSeqBegin3:
    //     startChar = ",W,";  //粗２回
    //     tpathSendSeq = TpathSendSeqBegin;
    //     break;
    // case TpathSendSeqBegin4:
    //     startChar = ",F,";  //仕上げ2回(Finish)
    //     tpathSendSeq = TpathSendSeqBegin;
    //     break;
    // case TpathSendSeqBegin5:
    //     startChar = ",T,";  //粗３回(トリプル)
    //     tpathSendSeq = TpathSendSeqBegin;
    //     break;

    case TpathSendSeqBegin:
        if(Global::ToolPathType == toolPathType::Rough1st){
            startChar = ",R1,";  //粗１回
        }
        else if(Global::ToolPathType == toolPathType::Rough2nd){
            startChar = ",R2,";  //粗2回
        }
        else if(Global::ToolPathType == toolPathType::Rough3rd){
            startChar = ",R3,";  //粗3回
        }
        else if(Global::ToolPathType == toolPathType::Finish1st){
            startChar = ",F1,";  //仕上げ1回
        }
        else if(Global::ToolPathType == toolPathType::Finish2nd){
            startChar = ",F2,";  //仕上げ1回
        }
        else if(Global::ToolPathType == toolPathType::Grooveing){
            startChar = ",G1,";  //溝
        }
        else if(Global::ToolPathType == toolPathType::Polish){
            startChar = ",P,";  //ポリッシュ
        }
        else if(Global::ToolPathType == toolPathType::RoughMulti){
            //1周ずつ送る: 1周目 "TPATH,RM,砥石,N,データ"(粗, Shapeあり) / "TPATH,RL,砥石,N,データ"(仕上げ/鏡面)
            //             2周目以降 "TPATH,RN,砥石,k,データ"
            startChar = (Global::RoughPassSending > 1) ? ",RN," : (Global::LapNoShape ? ",RL," : ",RM,");
        }
        else if(Global::ToolPathType == toolPathType::FinishMulti){
            //仕上げ/鏡面N回: "TPATH,FN,砥石,N,d,データ" / "TPATH,PN,砥石,N,d,データ"
            const bool polish = (Global::WheelSelect == WheelPolishBevel || Global::WheelSelect == WheelPolishFlat);
            startChar = polish ? ",PN," : ",FN,";
        }
        else{
            startChar = ",??,"; //エラー
        }
        //給水モード "W<n>" をモードの後ろに付ける（例 ",F1W3,"）。粗N回の2周目以降(RN)は不要
        //  bit0: 最後以外の周回で給水  bit1: 最後の周回で給水（材質ごとの設定）
        //  ※旧ファームはモードの先頭2文字しか見ないので、付いていても今まで通り動く
        if (startChar != ",RN," && startChar != ",??,") {
            const toolPathType tp = Global::ToolPathType;
            const bool rough = (tp == toolPathType::Rough1st || tp == toolPathType::Rough2nd ||
                                tp == toolPathType::Rough3rd ||
                                (tp == toolPathType::RoughMulti && !Global::LapNoShape));
            const int next = Global::CurrentWheelIndex + 1;
            const bool lastWheel = (next >= Global::CurrentWheelList.size() ||
                                    Global::CurrentWheelList.at(next) == 0);
            const int wm = g_mainWindow->settingWidget->getWaterMode(rough, lastWheel);
            startChar = startChar.left(startChar.length() - 1) + "W" + QString::number(wm) + ",";
            qDebug() << "Water mode:" << wm << "rough:" << rough << "lastWheel:" << lastWheel;
        }

        timer.start(); // 計測開始
        wheel = Global::WheelSelect; //砥石番号
        alllen = b64Data.length();
        pos = 0;
        sendlen = 0;
        binArray = b64Data.mid(pos, RECORD_LEN);
        message = command + startChar + QString::number(wheel) + ",";
        if(Global::ToolPathType == toolPathType::RoughMulti){
            //RM は総周回数N、RN は周回番号k
            message += QString::number((Global::RoughPassSending <= 1) ? Global::LapCount : Global::RoughPassSending) + ",";
        }
        else if(Global::ToolPathType == toolPathType::FinishMulti){
            //N と d(um)
            message += QString::number(Global::FinishPassCount) + "," + QString::number(Global::FinishPassStepUm) + ",";
        }
        message += QString::fromUtf8(binArray);
        commandSend(message);
        sendlen += RECORD_LEN;
        transmit_time = common_timer;
        tpathSendSeq = TpathSendSeqAckWait1;
        break;

        //ACK待ち1
    case TpathSendSeqAckWait1:
        if(IsAck){
            tpathSendSeq = TpathSendSeqContinue;
        }
        //タイムアウト
        else if (common_timer - transmit_time > timeout){
            if(++TryCount > 2){
                //カウントオーバーしたらあきらめてエラーにする
                tpathSendSeq = TpathSendSeqError;
            }
            else{
                //再度トライする
                tpathSendSeq = TpathSendSeqBegin;
            }
        }
        //デバッグでACKをパス
        else if (debugFLG && common_timer - transmit_time >= 100){
            tpathSendSeq = TpathSendSeqContinue;
        }
        break;

        //継続レコード送信
    case TpathSendSeqContinue:
        //最後の1000バイトかどうか?
        if(sendlen >= alllen - RECORD_LEN){
            tpathSendSeq = TpathSendSeqLast;
            break;
        }
        pos += RECORD_LEN;
        binArray = b64Data.mid(pos, RECORD_LEN);
        message = command + ",C," + QString::fromUtf8(binArray);
        commandSend(message);
        sendlen += RECORD_LEN;
        transmit_time = common_timer;
        tpathSendSeq = TpathSendSeqAckWait2;
        break;

        //ACK待ち2
    case TpathSendSeqAckWait2:
        if(IsAck){
            tpathSendSeq = TpathSendSeqContinue;
        }
        //タイムアウト
        else if (common_timer - transmit_time > timeout){
            if(++TryCount > 2){
                //カウントオーバーしたらあきらめてエラーにする
                tpathSendSeq = TpathSendSeqError;
            }
            else{
                //再度トライする
                tpathSendSeq = TpathSendSeqContinue;
            }
        }
        //デバッグでACKをパス
        else if (debugFLG && common_timer - transmit_time >= 100){
            tpathSendSeq = TpathSendSeqContinue;
        }
        break;

        //最後のレコード送信
    case TpathSendSeqLast:
        pos += RECORD_LEN;
        lastLen = alllen - sendlen;
        binArray = b64Data.mid(pos, lastLen);
        message = command + ",E," + QString::fromUtf8(binArray);
        commandSend(message);
        sendlen += lastLen;
        transmit_time = common_timer;
        tpathSendSeq = TpathSendSeqAckWait3;
        break;

    case TpathSendSeqAckWait3:
        if(IsAck){
            tpathSendSeq = TpathSendSeqComplete;
        }
        //タイムアウト
        else if (common_timer - transmit_time > timeout){
            if(++TryCount > 2){
                //カウントオーバーしたらあきらめてエラーにする
                tpathSendSeq = TpathSendSeqError;
            }
            else{
                //再度トライする
                tpathSendSeq = TpathSendSeqLast;
            }
        }
        //デバッグでACKをパス
        else if (debugFLG && common_timer - transmit_time >= 100){
            tpathSendSeq = TpathSendSeqComplete;
        }
        break;

    case TpathSendSeqComplete:
        // 経過時間を取得
        elapsedMs = timer.elapsed();
        qDebug() << "TpathSendSeqComplete" << "RECORD_LEN:" << sendlen << "elapsed time(ms):" << elapsedMs;
        tpathSendSeq = TpathSendSeqIdle;
        break;

    case TpathSendSeqError:
        qDebug() << "TpathSendSeqError!!";
        tpathSendSeq = TpathSendSeqIdle;
        break;
    default:
        break;
    }
}

#if false //削除
///
/// \brief Shapeデータを送信するシーケンス
///
static void ShapeSendSequence(QByteArray b64data)
{
    const int RECORD_LEN = 1000;	//1回の長さ
    const uint64_t timeout = 2000;
    static int alllen, sendlen, lastLen;
    static int pos, count;
     QByteArray binArray; //static 外した 20261104
     QString message; //static 外した 20261104
    const bool debugFLG = false; //true ならACKを待たない
    static QElapsedTimer timer;
    qint64 elapsedMs;   //経過時間

    switch (shapeSendSeq)
    {
        //ツールパス・最初のレコード送信
    case ShapeSendSeqBegin:
        timer.start(); // 計測開始
        alllen = b64data.length();
        count = 0;
        pos = 0;
        sendlen = 0;
        binArray = b64data.mid(pos, RECORD_LEN);
        message = "SHAPE,S," + QString::fromUtf8(binArray);
        commandSend(message);
        sendlen += RECORD_LEN;
        transmit_time = common_timer;
        shapeSendSeq = ShapeSendSeqAckWait1;
        break;

        //ACK待ち1
    case ShapeSendSeqAckWait1:
        if(IsAck){
            shapeSendSeq = ShapeSendSeqContinue;
        }
        //タイムアウト
        else if (common_timer - transmit_time > timeout){
            if(++TryCount > 2){
                //カウントオーバーしたらあきらめてエラーにする
                shapeSendSeq = ShapeSendSeqError;
            }
            else{
                //再度トライする
                shapeSendSeq = ShapeSendSeqBegin;
            }
        }
        //デバッグでACKをパス
        else if (debugFLG && common_timer - transmit_time >= 100){
            shapeSendSeq = ShapeSendSeqContinue;
        }
        break;

        //継続レコード送信
    case ShapeSendSeqContinue:
        //最後の1000バイトかどうか?
        if(sendlen >= alllen - RECORD_LEN){
            shapeSendSeq = ShapeSendSeqLast;
            break;
        }
        pos += RECORD_LEN;
        binArray = b64data.mid(pos, RECORD_LEN);
        message = "SHAPE,C," + QString::fromUtf8(binArray);
        commandSend(message);
        sendlen += RECORD_LEN;
        transmit_time = common_timer;
        shapeSendSeq = ShapeSendSeqAckWait2;
        break;

        //ACK待ち2
    case ShapeSendSeqAckWait2:
        if(IsAck){
            shapeSendSeq = ShapeSendSeqLast;
        }
        //タイムアウト
        else if (common_timer - transmit_time > timeout){
            if(++TryCount > 2){
                //カウントオーバーしたらあきらめてエラーにする
                shapeSendSeq = ShapeSendSeqError;
            }
            else{
                //再度トライする
                shapeSendSeq = ShapeSendSeqContinue;
            }
        }
        //デバッグでACKをパス
        else if (debugFLG && common_timer - transmit_time >= 100){
            shapeSendSeq = ShapeSendSeqLast;
        }
        break;

        //最後のレコード送信
    case ShapeSendSeqLast:
        pos += RECORD_LEN;
        lastLen = alllen - sendlen;
        binArray = b64data.mid(pos, lastLen);
        message = "SHAPE,E," + QString::fromUtf8(binArray);
        commandSend(message);
        sendlen += lastLen;
        transmit_time = common_timer;
        shapeSendSeq = ShapeSendSeqAckWait3;
        break;

    case ShapeSendSeqAckWait3:
        if(IsAck){
            shapeSendSeq = ShapeSendSeqComplete;
        }
        //タイムアウト
        else if (common_timer - transmit_time > timeout){
            if(++TryCount > 2){
                //カウントオーバーしたらあきらめてエラーにする
                shapeSendSeq = ShapeSendSeqError;
            }
            else{
                //再度トライする
                shapeSendSeq = ShapeSendSeqLast;
            }
        }
        //デバッグでACKをパス
        else if (debugFLG && common_timer - transmit_time >= 100){
            shapeSendSeq = ShapeSendSeqComplete;
        }
        break;

    case ShapeSendSeqComplete:
        ShapeStatus = ShapeComplete;    //状態を完了へ
        // 経過時間を取得
        elapsedMs = timer.elapsed();
        qDebug() << "ShapeSendSeqComplete !(^^)!"; // << "RECORD_LEN:" << sendlen << "elapsed time(ms):" << elapsedMs;
        shapeSendSeq = ShapeSendSeqIdle;
        break;

    case ShapeSendSeqError:
        qDebug() << "ShapeSendSeqError (;_;)";
        ShapeStatus = ShapeError;    //状態をエラーへ
        shapeSendSeq = ShapeSendSeqIdle;
        break;
    default:
        break;
    }
}
#endif

///
/// \brief コマンド送信ファンクション
/// \param str
///
void commandSend(QString mes)
{
    g_mainWindow->commandSendMainWindow(mes + "\r\n"); //0x0d,0x0a  ★秀タームは0x0dがないとgetlineで受信できない
    IsAck = false;
    //qDebug() << "COMMAND Send:" << mes;
    // "OK"以外はタイムアウトを計測
    if(mes != "OK"){
        // タイマーを開始
    #if false
        g_mainWindow->TimerCommandResponce->start(1000); //これはエラーになる
    #else
        // Qtクラス以外からのタイマーを起動する方法 20260709  https://qiita.com/tchofu/items/f4fa3d37153ff5ab0a2f
        QMetaObject::invokeMethod(g_mainWindow->TimerCommandResponce, "start");
    #endif
    }
}

///
/// \brief メカに "OK" を送信
///
void AckSend(void)
{
    AckSendRequest = true;
    //上記FLGがONすると送信は McuComunication()で行われる
    IsAck = false;
}

///
/// \brief 厚みデータを受信するシーケンス
///
static bool thickDataReceiveSequence(QString message)
{
    const int THICK_DATA_LEN = 1000;
    int RECORD_LEN;  //使わないけど
    static QElapsedTimer timer;
    qint64 elapsedMs;   //経過時間(ms)
    static uint8_t out_bin[THICK_DATA_LEN * 3 * sizeof(short) + 18]; //後/前/Shape の3列(6000byte) 2026-12-05

#if false
    static QString thickDataStr; // ★ダメ★
#else
    // ラムダ式をその場で実行して、内部領域を1024文字分確保したQStringを1度だけ生成する 20261104
    thread_local  QString thickDataStr = []() {
        QString str;
        str.reserve(8500); // 💡 あらかじめn文字分のメモリを確保
        return str;
    }(); // 末尾の () で即時実行
#endif
    //受信データをカンマで分割する
    QStringList items = message.split(",");
    //コマンドをチェックする
    if(!items[0].contains("THICK")) {
        qDebug() << "thickDataReceiveSequence() Command Error1!";
        return false;
    }
    if(items[1] != "S" && items[1] != "C" && items[1] != "E" ) {
        qDebug() << "thickDataReceiveSequence() Command Error2!";
        return false;
    }
    if(items[2].length() < 1) {
        qDebug() << "thickDataReceiveSequence() Command Error3!";
        return false;
    }
    //最初のデータなら・・・
    if(items[1] =="S"){
        thickDataStr.clear(); //バッファを初期化
        thickDataStr.append(items[2]);
        //★★末尾の改行や空白をすべて削除★★
        thickDataStr = thickDataStr.trimmed();
        RECORD_LEN = items[2].length();
        //qDebug() << "thick S=" << items[2].left(20);
        timer.start(); // 時間の計測開始
        AckSend();
    }
    //続きのデータなら・・・
    else if(items[1] =="C"){
        thickDataStr.append(items[2]);
        //★★末尾の改行や空白をすべて削除★★
        thickDataStr = thickDataStr.trimmed();
        RECORD_LEN = items[2].length();
       // qDebug() << "thick C=" << items[2].left(20);
        AckSend();
    }
    //最後のデータなら・・・
    else if(items[1] =="E"){
        thickDataStr.append(items[2]);
        //★★末尾の改行や空白をすべて削除★★
        thickDataStr = thickDataStr.trimmed();
        RECORD_LEN = items[2].length();
        // //ファイルかきこみ これはエンコードされBASE64データです------
        // QFile fileW("ThickDataBASE64.txt");
        // // ファイル書き込みモードで開く (既存の内容は消える)
        // if (fileW.open(QIODevice::WriteOnly | QIODevice::Text)) {
        //     QTextStream out(&fileW);
        //     out << thickDataStr;
        // }
        // else{
        //     qDebug() << "\nCan not Open File\n";
        // }
        // fileW.close();
        //---------------------------
        QByteArray thickDataAsci = thickDataStr.toUtf8();
        int allLen = thickDataAsci.length();
        // 経過時間を取得
        elapsedMs = timer.elapsed();
        qDebug() << "thick E=" << items[2].left(20) << "Ascii LEN:" << allLen  << "Process Time(ms):" << elapsedMs;
        int binLen = bin_b64(out_bin, thickDataAsci, allLen);
        //qDebug() << "//////bin_b64()///////" << binLen;
        AckSend(); //ACK送信
        // ポインタを 2次元配列にキャスト --->「2列のint配列へのポインタ」に変換
//      int16_t(*thickDataAry)[2] = (int16_t(*)[2])out_bin; //signed short（ -32,768～32,767） なので注意
        int16_t(*thickDataAry)[3] = (int16_t(*)[3])out_bin; //厚みはint16 Shapeはuint16 20261005
        int *frontH; //前側 置き換え用ポインタ
        int *rearH;  //後側 置き換え用ポインタ
        //デフォルトのR/Lに合わせて厚みのグローバル変数に格納する サイズ(um)
        if(Global::lensSide == Side::Right){
            frontH = thickness_data_rf_height;
            rearH  = thickness_data_rr_height;
        } else { //if(Global::lensSide == Side::Left){
            frontH = thickness_data_lf_height;
            rearH  = thickness_data_lr_height;
        }
        // [後][前][Shape][後][前][Shape][後][前][Shape]・・・の順番で格納されている
        for (int i = 0; i < ThickDataLength; i++) {
            rearH[i] = (int)thickDataAry[i][0];
            frontH[i] = (int)thickDataAry[i][1];
            ShapeDataFromMecha[i] = (uint16_t)thickDataAry[i][2]; //テスト用のShapeデータ
        }
        //メインの状態遷移はヤゲン位置を再計算した後(この関数の最後)に移動 2026-12-05
        //厚みデータ受信完了!!
        qDebug() << "===Thickness Data Receive Complete===";
        //厚みデータ受信フラグをON
        Global::ThicknessTraceFlg = true;
        //ここで厚みがマイナスの時にエラーにしたいが toast("Limit over of Parameter", this);  使えない
        //デバッグ表示 単位はum
        qDebug() << "No,REAR(um),FRONT(um),SHAPE(um)" ;
        for (int i = 0; i < ThickDataLength; i+=20)
            qDebug() << i << ',' << rearH[i] << ',' << frontH[i] << ',' << ShapeDataFromMecha[i];

        //デバッグ表示するために 移動平均する前のデータを保存しておく
        QVector<int> vecF(frontH, frontH + 1000);
        QVector<int> vecR(rearH,  rearH  + 1000);
        //厚みデータの移動平均はここだけ
        toolPath::intLPF(TPATH_LEN, frontH, frontH, 16);
        toolPath::intLPF(TPATH_LEN, rearH, rearH, 16);
        //ファイルかきこみ-------------
        {
            int *orgShape = new int[DATA_LEN]; //一旦生配列を用意して
            //orgPolarCoordsをコピーする
            std::copy(DATA_2D->orgPolarCoords[Global::lensSide].cbegin(), DATA_2D->orgPolarCoords[Global::lensSide].cend(), orgShape);
            toolPath::DataReverse(orgShape);  //"orgPolarCoords"はVCA配列なので逆転&位相変換する
            QDateTime now = QDateTime::currentDateTime();
            QString datetime = now.toString("MMddhhmm");
            QFile fileW("ThickDataFromMecha(" + datetime + ").csv");
            // ファイル書き込みモードで開く (既存の内容は消える)
            if (fileW.open(QIODevice::WriteOnly | QIODevice::Text)) {
                QTextStream out(&fileW);
                out << "No,orgF,orgR,aveF,aveR,Thi,testShape,orgPolar\n" ;
                for (int i = 0; i < ThickDataLength; i += 1) {
                    out << i                 //<< DATA_3D->shapeR[i]
                        << ',' << vecF[i]
                        << ',' << vecR[i]
                        << ',' << frontH[i]
                        << ',' << rearH[i]
                        << ',' << rearH[i] - frontH[i]
                        << ',' << ShapeDataFromMecha[i]
                        << ',' << orgShape[i] * 10
                        << "\n";
                }
            }
            else{
                qDebug() << "\nCan not Open File\n";
            }
            fileW.close();
            delete[] orgShape; //メモリ開放を忘れない
        }
        //  toolPath::testest();
        //カーブ計算用 ★厚みデータは移動平均したほうがいいかもしれない★
        int *xdata_c = new int[DATA_LEN];
        int *ydata_c = new int[DATA_LEN];
        int *zdataF_c = new int[DATA_LEN];
        int *zdataR_c = new int[DATA_LEN];
        int xg,yg,zg,r;
        int maxR = 0; //いちばん大きいR
        //****カーブ計算用の座標を求める*****
        for ( int i = 0; i < DATA_LEN ;i++ ) {
            float x = (float)DATA_3D->shapeR[i] * toolPath::mySin( i );
            float y = (float)DATA_3D->shapeR[i] * toolPath::myCos( i );
            float zF = (float)frontH[i];
            float zR = (float)rearH[i] - DATA_3D->centerThickness; //中心厚みは０にして計算すること; 20260729
            xdata_c[i] = (int)x;
            ydata_c[i] = (int)y;
            zdataF_c[i] = (int)zF;
            zdataR_c[i] = (int)zR;
             //いちばん大きいRを求める
            if(maxR < DATA_3D->shapeR[i]) maxR = DATA_3D->shapeR[i];
        }
        //前カーブを求める//////
        toolPath::_CalcCurve(xdata_c,ydata_c,zdataF_c,&xg,&yg,&zg,&r);
        //結果を3Dデータに格納
        DATA_3D->frontCurve =(1.523-1) * 1000000 / (double)r;
        qDebug() << "Front Curve With Real Thickness:" << QString::number(DATA_3D->frontCurve, 'f', 2);
        //後カーブを求める//////
        toolPath::_CalcCurve(xdata_c,ydata_c,zdataR_c,&xg,&yg,&zg,&r);
        //結果を3Dデータに格納
        DATA_3D->rearCurve =(1.523-1) * 1000000 / (double)r;
        qDebug() << "Rear  Curve With Real Thickness:" << QString::number(DATA_3D->rearCurve, 'f', 2);

        //2026-12-05 ヤゲン位置ずれ修正: AIが修正
        // 以前は チェックボックスON -> stateChanged -> bevelSettingDefault() に頼っていたが、
        // 2個目以降のレンズではチェックボックスが既にONなので signal が出ず、
        // DATA_3D->bevelZ が「JOB選択時(前のレンズの厚みデータ)」のまま仕上げに使われていた。
        // ここで必ず GUIスレッド上で再計算し、終わってから仕上げ開始へ進める。
        // (このワーカースレッドから直接呼ぶと例外になるので BlockingQueuedConnection で呼ぶ)
        auto recalcBevel = []() {
            //「厚み実測」チェックボックスをチェックする(mainwindow.cpp経由で)
            g_mainWindow->onCheckThickBased_m(true);
            //チェックボックスが既にONで signal が出なかった場合も含めて、必ず実測モードにして再計算
            if(Global::lensSide == Side::Right) DATA_3D->thicknessBasedByManual_R = true;
            else                                DATA_3D->thicknessBasedByManual_L = true;
            g_mainWindow->bevelSettingDefault();
        };
        if(QThread::currentThread() == g_mainWindow->thread()) recalcBevel();
        else QMetaObject::invokeMethod(g_mainWindow, recalcBevel, Qt::BlockingQueuedConnection);
        qDebug() << "Bevel recalculated with measured thickness. bevelZ[0]:" << DATA_3D->bevelZ[0]
                 << "frontZ[0]:" << DATA_3D->frontZ[0] << "rearZ[0]:" << DATA_3D->rearZ[0];

        //メインの状態遷移   厚みデータ受信完了待ちなら仕上げ切削開始へ (ヤゲン再計算の後に移動)
        if(Global::MainStatus == MStatusThicknessWC){
            Global::MainStatus = MStatusFinishStart; //仕上げ切削開始
        }

        return true;
    }
     return false;
}

///
/// \brief マテリアルデータを受信するシーケンス ※static をやめた
///
bool materialDataReceiveSequence(QString message)
{
    const int THICK_DATA_LEN = 1000;
    int RECORD_LEN;  //使わないけど
    static QElapsedTimer timer;
    qint64 elapsedMs;   //経過時間(ms)
    static uint8_t out_bin[THICK_DATA_LEN * 2 * sizeof(short) + 18];
    //例外対策で、ラムダ式をその場で実行して、内部領域をn文字分確保したQStringを1度だけ生成する 20261104
    thread_local  QString thickDataStr = []() {
        QString str;
        str.reserve(1024); //あらかじめ1024文字分のメモリを確保
        return str;
    }(); // 末尾の () で即時実行;

    //受信データをカンマで分割する
    QStringList items = message.split(",");
    //コマンドをチェックする
    if(!items[0].contains("MATER")) {
        qDebug() << "materialDataReceiveSequence() Command Error1!";
        return false;
    }
    if(items[1] != "S" && items[1] != "C" && items[1] != "E" ) {
        qDebug() << "materialDataReceiveSequence() Command Error2!";
        return false;
    }
    if(items[2].length() < 1) {
        qDebug() << "materialDataReceiveSequence() Command Error3!";
        return false;
    }
    //最初のデータなら・・・
    if(items[1] =="S"){
        thickDataStr.clear(); //バッファを初期化
        thickDataStr.append(items[2]);
        //★★末尾の改行や空白をすべて削除★★
        thickDataStr = thickDataStr.trimmed();
        RECORD_LEN = items[2].length();
        qDebug() << "material S=" << items[2].left(20);
        timer.start(); // 時間の計測開始
        AckSend();
    }
    //続きのデータなら・・・
    else if(items[1] =="C"){
        thickDataStr.append(items[2]);
        //★★末尾の改行や空白をすべて削除★★
        thickDataStr = thickDataStr.trimmed();
        RECORD_LEN = items[2].length();
        qDebug() << "material C=" << items[2].left(20);
        AckSend();
    }
    //最後のデータなら・・・
    else if(items[1] =="E"){
        thickDataStr.append(items[2]);
        //★★末尾の改行や空白をすべて削除★★
        thickDataStr = thickDataStr.trimmed();
        RECORD_LEN = items[2].length();
        QByteArray thickDataAsci = thickDataStr.toUtf8();
        int allLen = thickDataAsci.length();
        // 経過時間を取得
        elapsedMs = timer.elapsed();
        //qDebug() << "thick E=" << items[2].left(20) << "Ascii LEN:" << allLen  << "Process Time(ms):" << elapsedMs;
        int binLen = bin_b64(out_bin, thickDataAsci, allLen);
        //qDebug() << "//////bin_b64()///////" << binLen;
        AckSend(); //ACK送信
        // charの配列をushort型ポインタにキャスト
        uint16_t* materialDataAry = (uint16_t*)out_bin; //short
        //グローバル変数に格納
        for (int i = 0; i < ThickDataLength; i++) {
            material_data[i] = (int)materialDataAry[i];
        }
        qDebug() << "===Material Data Receive Complete===";

        // //デバッグ表示 単位はum
        // for (int i = 0; i < ThickDataLength; i += 10)
        //     qDebug() << i << ',' << material_data[i];

        //Debug BASE64 ASCII ファイルかきこみ-------------
        QFile fileW("MaterialData.csv");
        // ファイル書き込みモードで開く (既存の内容は消える)
        if (fileW.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream out(&fileW);
            for (int i = 0; i < ThickDataLength; ++i)
                out << material_data[i] << "\n";
        }
        else{
            qDebug() << "\nCan not Open File\n";
        }
        fileW.close();
        //--デバッグここまで----------------------

        Global::MaterialTraceFlg = true; //マテリアルトレースデータあり
        //マテリアルトレースGetをメインに通知 ex)Qtクラスではない関数からシグナルを発行する方法
        QMetaObject::invokeMethod(g_mainWindow, "materialDataGet", Qt::QueuedConnection);
        return true;
    }
    return false;
}

///
/// \brief Valueパラメータをメカから受信したときの処理
/// \param message
///
static void valueDataReceive(QString message)
{
    int id;
    float val;
    bool ok;
    //受信データをカンマで分割する
    QStringList items = message.split(",");
    //IDをチェックする
    id = items[1].toInt(&ok);
    //IDが変なら
    if(!ok) {
        qDebug() << "ID Error!";
        return;
    }
    //Valieをチェックする
    val = items[2].toFloat(&ok);
    //IDが変なら
    if(!ok) {
        qDebug() << "Value Error!";
        return;
    }
//  SetValueData(id, val);これをつかったらメカに送信するのでダメ
    ALIGMENT_DB->set(id, val);
    AckSend(); //ACK送信
}

///
/// \brief メカとMCUの通信管理 ==MCUWorker::run()で回している==
///
void McuComunication(void)
{
    //タイムアウト計測
    common_timer = QDateTime::currentMSecsSinceEpoch();

    //ACK送信要求があれば送信する
    if(AckSendRequest){
        commandSend("OK");
        AckSendRequest = false;
    }

    //メインの状態遷移シーケンス
    MainStatusSequence();

    //Valueデータを送信するシーケンス
    ValueDataSendSequence();

    //全部のValueデータを送信するシーケンス
    ValueDataAllSendSequence();

    //粗N回: 次の周回の送信要求があり、送信シーケンスが空いていれば送る
    if(RoughNextPending && tpathSendSeq == TpathSendSeqIdle){
        RoughNextPending = false;
        Global::RoughPassSending += 1;
        g_mainWindow->toolPathSend();
    }

    //ツールパスデータを送信するシーケンス
    TpathSendSequence(pathDataAsci);

    // //Shapeデータを送信するシーケンス 削除
    // ShapeSendSequence(shapeDataAsci); 削除
}

///
/// \brief メカから受信したコマンド／応答を解析
/// \param str
///
void CommandAnalysis(QString mes)
{
    if (mes.startsWith("OK")) {
        IsAck = true;
        //qDebug() << "receive ACK";
    }
    else if(mes.startsWith("CHK,CLOSE")) {
        chuckStatus = Chuck_Catch;
        //AckSend(); 応答はACK不要
        //qDebug() << "close";
    }
    else if(mes.startsWith("CHK,OPEN")) {
        chuckStatus = Chuck_Release;
    }
    else if(mes.startsWith("CHK,MOVE")) {
        chuckStatus = Chuck_Move;
    }
    else if(mes.startsWith("CHK,ERROR")) {
        chuckStatus = Chuck_Error;
    }
    else if(mes.startsWith("THICK")) {
        //厚みデータを受信するプロセス
        thickDataReceiveSequence(mes);
    }
    else if(mes.startsWith("MATER")) {
        //マテリアルデータを受信するプロセス
        materialDataReceiveSequence(mes);
    }
    //粗N回: メカが次の周回を要求（今の周回を削り始めたところ）→ 次の1周を送る
    else if(mes.startsWith("TPATH_NEXT")) {
        if(Global::ToolPathType == toolPathType::RoughMulti &&
           Global::RoughPassSending < Global::LapCount){
            RoughNextPending = true;    //送信シーケンスが空いたら送る（下の定周期処理）
        }
        else{
            qDebug() << "TPATH_NEXT ignored. type:" << Global::ToolPathType
                     << "pass:" << Global::RoughPassSending << "/" << Global::LapCount;
        }
    }
    else if(mes.startsWith("TPATH_READ")) {
        //ツールパス読み出し完了応答 ★いまんところ使っていない★
        TpassStatus = TpathComplete;
    }
    else if(mes.startsWith("VDATA,")) {
        //Valueパラメータをメカから受信したときの処理
        valueDataReceive(mes);
    }
    //砥石マニュアルキャリブレーション（ALGNM）2026-12-10
    else if(mes.startsWith("ALGN_READY")) {
        Global::ManualCalibReady = 1;       //キャリブレーション位置に着いた
    }
    else if(mes.startsWith("ALGN_POS,")) {
        //"ALGN_POS,dX,dZ" 開始位置からの移動量(mm)
        QStringList p = mes.trimmed().split(",");
        if (p.size() >= 3) {
            Global::ManualCalibDx = p[1].toDouble();
            Global::ManualCalibDz = p[2].toDouble();
        }
        Global::ManualCalibPosSeq += 1;
    }
    else if(mes.startsWith("ALGN_CANCEL")) {
        Global::AlignmentStatus = 2;        //取消し（記録なし）
    }
    else if(mes.startsWith("ALGN_DONE")) {
        //アライメント完了をメカから受信したときの処理
        Global::AlignmentStatus = 1;  //グローバル変数をOK
    }
    else if(mes.startsWith("ALGN_ERROR")) {
        //トレースアライメントErrorをメカから受信したときの処理
        Global::AlignmentStatus = -1;  //グローバル変数をerror
    }
    //"TPATH_REQ"を受信したら・・・
    else if(mes.startsWith("TPATH_REQ")) {
        //最初のTPATH待ちなら、、、
        if(Global::MainStatus == MStatusRounghStartWC){
            //粗削り1回目へ
            Global::MainStatus = MStatusRough1;
        }
        //粗完了待ちなら、、、
        else if(Global::MainStatus == MStatusRough1WC){
#if defined(ROUGH_ONLY) || defined(GLOOVE_ONLY) // || defined(SAFETY_F_ONLY)|| defined(SAFETY_R_ONLY)
            //粗 or 溝 だけの場合は終わる
            Global::MainStatus = MStatusEnd;//終わりの処理へ
#else
            //面取り だけの場合は終わる
            if(ReadValueData(SafetyFrontOnly) || ReadValueData(SafetyRearOnly)){
                Global::MainStatus = MStatusEnd;//終わりの処理へ
            }
            else{
                //厚み測定ONなら
                if(ALIGMENT_DB->get(EnableTTrace)){
                    //一旦停止して厚み測定 (通常）
                    Global::MainStatus = MStatusPreComlete; //一旦停止へ
                }
                //厚み測定OFFなら
                else{
                    //厚み測定しないときは 仕上げツールパス作成＆送信
                    Global::MainStatus = MStatusFinish;  //仕上げツールパス作成＆送信
                }
            }
#endif
        }
        //仕上げのTPATH待ちなら、、、
        else if(Global::MainStatus == MStatusFinishStartWC){
            Global::MainStatus = MStatusFinish; //仕上げツールパス作成＆送信
        }

        //仕上完了待ちなら、、、
        else if(Global::MainStatus == MStatusFinishWC){
            //次の砥石があれば・・・
            if(Global::CurrentWheelList.at(Global::CurrentWheelIndex + 1) != 0){
              //Global::MainStatus = MStatusFinishStartWC; //再度、仕上げのTPATH待ちに戻る
                Global::MainStatus = MStatusFinish; //仕上げツールパス作成＆送信
            }
            //次の砥石がなければ、終わり
            else{
                Global::MainStatus = MStatusEnd;//終わりの処理へ
            }
        }
    }
    //ここまでTPATH

    //メカの切削終了なら・・・
    else if(mes.startsWith("JOB_CUT_DONE")) {
        //一旦停止待ち
        if(Global::MainStatus == MStatusPreComleteWC){
            Global::MainStatus = MStatusThickness; //厚み測定開始指示
        }
        else{ //Global::MainStatus == MStatusEnd になってるはず
            //完全完了したらスタートボタンを有効にする
            g_mainWindow->SetStartButtonAttribute(true);
            //チャックをOPEN
             MechaOrder(ChuckOpen);
#if true //自分でチェックボックスをOFFにしたほうがいいと思う
            // //厚みデータなしにする
            // Global::ThicknessTraceFlg = false;
            // 「厚み実測」チェックボックスをOFFする(mainwindow.cpp経由で)
            g_mainWindow->onCheckThickBased_m(false);
#endif
            //QMessageBox が使えないみたい::information(nullptr, "切削", "切削が完了しました");
            qDebug() << "<<<<<Cut Program Complete>>>>>";
        }

    }
    //メカエラーなら・・・
    else if(mes.startsWith("JOB_CUT_ERROR")) {
        //カット失敗
        g_mainWindow->SetStartButtonAttribute(true);
    }
    //テスト用コマンド(メカからRPiの動作をさせる仕組み)
    else if(mes.startsWith("TEST1")) {
        g_mainWindow->toolPathInstance->CalcToolPathAndCutAmount(true); //メッセージBOXをだすと例外になるので注意
    }
    //テスト用コマンド(メカからRPiの動作をさせる仕組み)
    else if(mes.startsWith("RSTT")) {
        qDebug() << "MainStatus          :" << Global::MainStatus;
        qDebug() << "tpathSendSeq        :" << tpathSendSeq;
        qDebug() << "shapeSendSeq        :" << shapeSendSeq;
        qDebug() << "valueDataSendSeq    :" << valueDataSendSeq;
        qDebug() << "valueDataAllSendSeq :" << valueDataAllSendSeq;
    }
    else {
        //qDebug() << "Unknown Command:" ;
    }
}

extern MainWindow* g_mainWindow;

///
/// \brief ToolPathデータをメカに送信する
/// \param asciAry:
///
void ToolPathDataSend(QByteArray asciAry)
{
#if false
    int pathType = Global::ToolPathType;//1:シングル、2:溝、3:粗2回、4:仕上げ2回、5:粗3回
    pathDataAsci = asciAry;
         if(pathType == 1) tpathSendSeq = TpathSendSeqBegin1;
    else if(pathType == 2) tpathSendSeq = TpathSendSeqBegin2;
    else if(pathType == 3) tpathSendSeq = TpathSendSeqBegin3;
    else if(pathType == 4) tpathSendSeq = TpathSendSeqBegin4;
    else if(pathType == 5) tpathSendSeq = TpathSendSeqBegin5;
#else
    pathDataAsci = asciAry;
    tpathSendSeq = TpathSendSeqBegin;
#endif
}

// ///
// /// \brief Shapeデータをメカに送信する
// /// \param shape レイアウト情報が入っているShapeデータ(1000ポイント,単位um)
// ///
// void ShapeDataSend()
// {
//     QByteArray asciAry; //static 外した 20261104
//     Side lens_side = Global::lensSide;  //どっちのレンズ？
//     int* in_R = new int[ShapeDataSize];
//     //Shape値は uint16_t で作成
//     uint16_t* tmpArray = new uint16_t[ShapeDataSize];
// #if false
//     //描画データからターゲットのRを取り出す
//     for (int i = 0; i < ShapeDataSize; ++i) {   //★10倍してumにする
//         tmpArray[i] = (uint16_t)DATA_2D->orgPolarCoords[lens_side][i] * 10;
//     }
//     //VCA配列を 逆転&位相変換する
//     DataReverse(tmpArray); //★um
//     // {
//     //     int i;
//     //     uint16_t* temp = new uint16_t[ShapeDataSize];
//     //     //位相を90°遅らせる
//     //     for(i = 0; i < (ShapeDataSize * 3 / 4); ++i){
//     //         temp[i] = tmpArray[(ShapeDataSize * 1 / 4) + i];
//     //     }
//     //     for( ;i < ShapeDataSize; ++i){
//     //         temp[i] = tmpArray[i - (ShapeDataSize * 3 / 4)];
//     //     }
//     //     //方向を逆
//     //     for(i=0; i<ShapeDataSize; ++i){
//     //         tmpArray[ShapeDataSize - 1 - i] = temp[i];
//     //     }
//     // }
// #endif
// //加工するデータにはレイアウト情報が入っているので、レイアウト情報が入っていないShapeデータを送ったらダメよ
//     //サイズ調整後の形状
//     QPair<QVector<double>, QVector<double>> modifiedPoints = DATA_2D->getModifiedPoints(lens_side);
//     toolPath::DataReverse(modifiedPoints); //VCAからFUJI形式に変換
//     //X,YからRを求める ここでRは10倍している
//     toolPath::Calc_R_From_XY(modifiedPoints, in_R);
//     // int[] を uint16_t[] にキャスト
//     qDebug() << "ShapeDataSend[in_R]";
//      for ( int i = 0; i < ShapeDataSize; ++i) {
//         tmpArray[i] = (uint16_t)in_R[i];
//          qDebug() << tmpArray[i];
//     }
//     asciAry.clear(); //空に
//     //Shapeデータの長さ
//     const int binLen = 1000 * sizeof(uint16_t); //1000 * 2 byte
//     // Byteバッファを定義
//     static uint8_t byteArray[binLen];
//     // memcpyでコピーすれば並びの順番に配置される
//     memcpy(byteArray, tmpArray, binLen);
//     //BASE64に変換する
//     int asciiLen = b64_bin(asciAry, byteArray , binLen);
//     //デバッグ
//     //qDebug() << "Size:" << asciiLen << "Len:" << asciAry.length();

//     //Shapeデータ受信状態をNULLに
//     ShapeStatus = ShapeNull;
//     //共通変数にBASE64格納
//     shapeDataAsci = asciAry;
//     //Shapeデータをメカに送信するプロセスを起動
//     shapeSendSeq = ShapeSendSeqBegin;
// }

///
/// \brief Valueデータをセット
/// \param value
///
void SetValueData(int id, float value)
{
    ALIGMENT_DB->set(id, value);
    //スタックペアに積み上げる
    valueDataStack.push(valueDataPair(id, value));
}

///
/// \brief Valueデータを読み出す
/// \return
///
float ReadValueData(int id)
{
    float data = ALIGMENT_DB->get(id);
    return data;
}

///
/// \brief すべてのValueDataをメカに送信して原点復帰
///
void SendValueDataAllAndHome()
{
#if false
    for( int id = ValueTemp; id < ValueParameterCount; ++id){
        float value =  ReadValueData(id);
        //スタックペアに積み上げる
        valueDataStack.push(valueDataPair(id, value));
    }
#else
    TryCount = 0;
    valueDataAllSendSeq = ValueDataAllSendBegin;
#endif
}

