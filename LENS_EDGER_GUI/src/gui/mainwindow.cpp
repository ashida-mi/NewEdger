#include "mainwindow.h"

#include <QFontDatabase>
#include <QDir>

#ifdef Q_OS_WIN // For Windows-specific code
    #include <windows.h>
    #include <shellapi.h>
#else // Ubuntu
    #include <wiringPi.h>
#endif

#include "../global.h"
#include "../utils/utils.h"
//#include "../utils/lensdatahandler.h"
#include "../utils/lensdatahandler3d.h"
#include "../utils/settingdb.h"
//#include "../utils/alignmentdb.h"
#include "../utils/mecha_action.h"
#include "../comm/mcucommandhandler.h"
#include "../comm/vcatracerhandler.h"
#include "../comm/workers.h"
#include "toastwidget.h"
#include "tool.h"
#include "settings.h"
#include "../mecha/mecha.h"
#include "../mecha/base64.h"
#include "../utils/utoolpath.h"
//#include "lens2dviewer.h"
//#include "alignmentdlg.h"
#include "../utils/alignmentdb.h"

#ifdef Q_OS_WIN // For Windows  ★COM5がなぜかOpenできない
    #define MUC_PORT "COM3"
    #define VCA_PORT ""
#else // RPi
    #define MUC_PORT "/dev/ttyAMA1"
    #define VCA_PORT "/dev/ttyAMA2"
#endif

#define FRAME_TYPE_PATH ":/images/Frame Types"
#define OPERATION_TYPE_PATH ":/images/Operation Types"
#define FRONT_SAFTY_BEVEL_PATH ":/images/Front Safety Bevels"
#define REAR_SAFTY_BEVEL_PATH ":/images/Back Safety Bevels"

#pragma execution_character_set("utf-8")

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), ui(new Ui::MainForm)
{
    // 現在の作業ディレクトリを取得、デバッグ表示
    QString currentPath = QDir::currentPath();
    qDebug() << "Current Directory:" << currentPath;

    // Load default setting
    SETTING_DB->applyDefaults();

    //テストだよ、アライメント値を読んでみる
    float dat;
    dat = ReadValueData(AlgnTis);
    qDebug() << "AlgnTis: " << dat;
    dat = ReadValueData(AlignBaseZis);
    qDebug() << "AlignBaseZis: " << dat;

    // Set window title, size and icon as in Python code
#ifndef Q_OS_WIN // Not Windows
    //this->setWindowFlags(Qt::FramelessWindowHint); //ツールバーを隠す
    showFullScreen();
#endif
    this->setFixedSize(1024, 600);
    this->setWindowIcon(QIcon(QApplication::style()->standardIcon(QStyle::SP_DesktopIcon)));

    // Setup UI using the generated ui file
    QWidget *central_widget = new QWidget(this);
    ui->setupUi(central_widget);
    this->setCentralWidget(central_widget);

    // Connect returnPressed signal to on_job_number_enter_pressed slot
    connect(ui->job_number_input, &QLineEdit::returnPressed, this, &MainWindow::onSelectedJob);

    ui->footer->setVisible(false);
    ui->pause_btn->setVisible(true); // 最初から有効にしておく false->true
    ui->job_number_input->setEnabled(false);
    ui->job_number_input->installEventFilter(this);

    ui->main_area->addWidget(new QWidget());

    keyboardWidget = new Keyboard();
    ui->main_area->addWidget(keyboardWidget);
    connect(keyboardWidget, &Keyboard::textEntered, this, &MainWindow::onTextInputReceived);

    // Iterate over all QLabel children of footer and header
    QList<QLabel *> footerLabels = ui->footer->findChildren<QLabel *>();
    QList<QLabel *> headerLabels = ui->header->findChildren<QLabel *>();
    QList<QLabel *> allLabels = footerLabels + headerLabels;
    for (QLabel *label : allLabels) {
        // Check if the QLabel has the property "class" equal to "btn"
        if (label->property("class") == "btn") {
            label->setAttribute(Qt::WA_Hover, true);
            label->installEventFilter(this);
        }
    }

    //ツールパス計算のインスタンス
    toolPathInstance = new toolPath();
    toolPathInstance->InitSinCosTable();// SIN,COSテーブル初期化関数

    //------メカとコマンド＆レスポンスのタイムアウト-------20260706 20260709//
    TimerCommandResponce = new QTimer();
    TimerCommandResponce->setInterval(1000); //タイムアウトを設定しておく
    // timeout() シグナルを監視（ラムダ式で処理）
    QObject::connect(TimerCommandResponce, &QTimer::timeout, [this]() {
        // タイマーを止める
        TimerCommandResponce->stop();
        if(!IsAck){
            qDebug() << "!!!!!! No response from the Mehca !!!!!!!";
        //  QMessageBox::critical(nullptr, "Error", "メカからレスポンスがありません!", QMessageBox::Ok);
        }
    });
    //---------------------------------------//

    // UI
    jobsTableWidget = new JobTable();
    ui->main_area->addWidget(jobsTableWidget);
    connect(jobsTableWidget, &JobTable::jobSent, this, &MainWindow::onReceivedJobFromJobTable);

    lens2DEditor = new LensEditor(this);
    ui->main_area->addWidget(lens2DEditor);
    //2Dから3Dに切り替えるボタンが押された時のイベント
    connect(lens2DEditor, &LensEditor::editShapeBtnPressed, this, &MainWindow::onShapeEditPressed);

    lens3DEditor = new LensEditor3D(this);
    ui->main_area->addWidget(lens3DEditor);
    connect(this, &MainWindow::bevelTypeUpdated, lens3DEditor, &LensEditor3D::updateBevelType);
    connect(this, &MainWindow::safetyBevelTypeUpdated, lens3DEditor, &LensEditor3D::safetyBevelTypeChanged);
    connect(lens3DEditor, &LensEditor3D::frameEditBtnPressed, this, &MainWindow::onFrameEditPressed);
    connect(this, &MainWindow::polishTypeUpdated, lens3DEditor, &LensEditor3D::updateEndFaceProfile);
    connect(this, &MainWindow::operationTypeChanged, lens3DEditor, &LensEditor3D::updateOperationType);
    connect(this, &MainWindow::softTypeChanged, lens3DEditor, &LensEditor3D::updateEndFaceProfile);
    //マテリアルデータ取得のイベント
    connect(this, &MainWindow::materialDataGet, this, &MainWindow::materialDataGetSlot);
    //マテリアルサイスチェックのシグナルからとスロット実行
//  connect(this, &MainWindow::materialSizeCheckSignal, this, &MainWindow::materialSizeCheckAndDialog));
    connect(this, &MainWindow::materialSizeCheckSignal, [this]() { materialSizeCheckAndDialog(false); }); //引数があるときはラムダ式を使う

    toolViewWidget = new ToolView(this);
    ui->main_area->addWidget(toolViewWidget);
//    connect(toolViewWidget, &ToolView::onReturnBtnPressed, this, &MainWindow::showJobTable);
    connect(toolViewWidget, &ToolView::onReturnBtnPressed, this, &MainWindow::onCurrentWedget); //20260305

    settingWidget = new SettingWidget(this);
    ui->main_area->addWidget(settingWidget);
//    connect(settingWidget, &SettingWidget::onReturnBtnPressed, this, &MainWindow::showJobTable);
    connect(settingWidget, &SettingWidget::onReturnBtnPressed, this, &MainWindow::onCurrentWedget);  //20260305

    // Folder watcher for VCA files
    folderMonitor = new FolderMonitorWorker(QCoreApplication::applicationDirPath() + "/VCA-Data");
    connect(folderMonitor, SIGNAL(newVcaFileFound(QString)), this, SLOT(onNewVcaFileFound(QString)));
    folderMonitor->start();

    // Create persistent serial handler
    // ///旧実装
    // mcuHandler = new MCUCommandHandler(MUC_PORT);

    //スレッド でメカ通信のシリアルポート制御する /////
//#define THREAD_CASE2
    QThread *workerThread = new QThread;
    SerialPortWorker *serialPortWorker = new SerialPortWorker;
    // オブジェクトをスレッドに移動
    serialPortWorker->moveToThread(workerThread);

#ifdef THREAD_CASE2
    // スレッド開始時にMUC_PORTポートを開く場合
    connect(workerThread, &QThread::started, [&]() {
        serialPortWorker->doWork(MUC_PORT, 115200);
    });
#else
    if((QString )MUC_PORT != ""){
        //シグナルで MUC_PORT ポートを起動する場合
        connect(this, &MainWindow::startWorker, serialPortWorker, &SerialPortWorker::doWork);
    }
#endif
    //終了処理‽
    connect(workerThread, &QThread::finished, serialPortWorker, &QObject::deleteLater);
    connect(workerThread, &QThread::finished, workerThread, &QObject::deleteLater);

    // データを受信したときの処理をGUIスレッドで行う
    // connect(serialPortWorker, &SerialPortWorker::dataReceived, this, [this](const QByteArray &data) {
    //     qDebug() << "Received: " + QString(data);
    // });

    // エラーハンドリング
    connect(serialPortWorker, &SerialPortWorker::errorOccurred, this, [this](const QString &error) {
        QMessageBox::critical(this, "Error", "Can't open Mecha Serial Port! " MUC_PORT);
    });

    workerThread->start();

#ifdef THREAD_CASE2
    //スレッド開始時にポートを開くので何もしなくてOK
#else
    // 処理を開始するシグナルを発行
    emit startWorker(MUC_PORT, 115200);
#endif
    //周期動作 run()を起動
    mcuWorker = new MCUWorker();
    mcuWorker->start();
    connect(mcuWorker, SIGNAL(dataWriter(QByteArray)), serialPortWorker, SLOT(writeData(QByteArray)));
    // ...ここまで...スレッド でメカ通信のシリアルポート制御する

    ///VCA通信する場合
    if((QString )VCA_PORT != ""){
        vcaHandler = new VCATracerDataHandler(VCA_PORT, 38400, 10, this);
        connect(vcaHandler, &VCATracerDataHandler::messageReceived, this, &MainWindow::saveOMAFile);
    }
    // Start to check door's status
    inspectDoor();
    updateExecutionUI();
    chuckStatus = Chuck_Release; //仮）最初は開にしとく

#if false
    //起動時にメカを初期化するかを確認する @@@@@
    Global::InitialSequence = false;
    QMessageBox::StandardButton reply = QMessageBox::question(this, "メカ初期化",
        QString("メカを初期化（パラメータ設定と原点復帰）しますか?"), QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (reply == QMessageBox::Yes) {
        SendValueDataAllAndHome(); //すべてのValueDataをメカに送信して原点復帰
        int VDATA_SEND_TIMEOUT = 5000;
        waitForCondition(this,
             [=]() { return Global::InitialSequence == true;    },  //成功の条件
             [=]() { toast("Initial Sequence Done...", this);   },  /* 成功したとき */
             [=]() { QMessageBox::critical(this, "致命的エラー", "メカを初期化できませんでしたので終了します", QMessageBox::Ok);
                     QApplication::quit();                      }, //タイムアウトしたときの処理
             MECHA_CHECK_INTERVAL, VDATA_SEND_TIMEOUT, true, "Initial Sequence Done..."); // 実行時間、タイムアウト時間、処理完了時のコメント
    }
    else{
        Global::InitialSequence = true; //初期化が完了したことにする
    }
#else
    //起動時にメカを初期化するかを確認する
     if((QString )MUC_PORT != "") {
        int VDATA_SEND_TIMEOUT = 1000;
        waitForCondition(this,
                         [=]() { return 1 == 0;     },  //成功の条件
                         [=]() { ;                  },  /* 成功したとき */
                         [=]() { AskWhetherToInitialize();  }, //タイムアウトしたときの処理
                         MECHA_CHECK_INTERVAL, VDATA_SEND_TIMEOUT, true, "Initial Sequence Start..."); // 実行時間、タイムアウト時間、処理完了時のコメント
    }
#endif
    //メインの状態を初期化
    Global::MainStatus = MStatusIdle;

    //ログの書式を変更
    qSetMessagePattern("[%{time hh:mm:ss.zzz}]%{file}:%{line} - %{message}");
//  qInfo() << QString::fromUtf8("日本語のテストです");          //CTRL+Rしたら日本語になる
//  qDebug() << QString::fromLocal8Bit("日本語のテストです"); //これはF5でもCTRL+Rでもダメです
//  qWarning() << tr("日本語のテストです");  //CTRL+Rしたら日本語になる

    qInstallMessageHandler(logHandler);

    // qDebug() << "this is qDebug() LOG";
    // qWarning() << "this is qWarning() LOG";
    // qCritical() << "this is qCritical() LOG";
    // qInfo() << "this is qInfo() LOG";
    // qFatal() << "this is qFatal() LOG"; ★これを実行すると例外になるの注意★
}

///
/// \brief <ログの出力先のカスタマイズしてファイルに記録する>
/// 参考サイト: https://qiita.com/Atsushi4/items/1f6a4bc28972c78c61cf
/// main.c の  qputenv("QT_MESSAGE_PATTERN", "%{time hh:mm:ss.zzz} [%{type}] %{message}"); も参照すること
/// \param type
/// \param context
/// \param msg
///
void MainWindow::logHandler(QtMsgType type, const QMessageLogContext &context, const QString &msg) {
    // メッセージからダブルクォーテーションと改行を削除
    QString cleanMsg = msg;
    cleanMsg.remove('"');     // ダブルクォーテーションを削除
    cleanMsg.remove('\r');   // 改行を削除 ★効果なし
    cleanMsg.remove('\n');    // Windows環境用のキャリッジリターンを削除 ★効果なし
    const auto &message = qFormatLogMessage(type, context, cleanMsg);

    // qDebug()はファイル化しない
    if(type == QtDebugMsg ) {
        //qSetMessagePattern("[%{time hh:mm:ss.zzz} %{type}] %{file}:%{line} - %{message}"); //パターンを設定
        QTextStream(stdout) << message << Qt::endl;
    }
    //それ以外（qCritical, qInfo , qWarning）はファイルに書き込む
    else{
        //qSetMessagePattern("%{time hh:mm:ss.zzz} %{message}");
        QTextStream cerr(stderr);
        cerr << message << Qt::endl;
        // 現在の日時を取得
        QDateTime dateTime = QDateTime::currentDateTime();
        QString fileName = "log/mcuCom_" + dateTime.toString("yyyyMMdd") + ".txt"; // ex)mcuCom20261022.txt
        QFile file(fileName);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
            cerr << "Cannot open log file:" << file.fileName();
            return;
        }
        QTextStream(&file) << message << Qt::endl;  //ファイルに書き込む
    }
}


void MainWindow::AskWhetherToInitialize(){
    //起動時にメカを初期化するかを確認する
    Global::InitialSequence = false;
    QMessageBox::StandardButton reply = QMessageBox::question(this, "メカ初期化",
                                                              QString("メカを初期化（パラメータ設定と原点復帰）しますか?"), QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (reply == QMessageBox::Yes) {
        SendValueDataAllAndHome(); //すべてのValueDataをメカに送信して原点復帰
        int VDATA_SEND_TIMEOUT = 5000;
        waitForCondition(this,
                         [=]() { return Global::InitialSequence == true;    },  //成功の条件
                         [=]() { toast("Initial Sequence Done...", this);   },  /* 成功したとき */
                         [=]() { QMessageBox::critical(this, "致命的エラー", "メカを初期化できませんでしたので終了します", QMessageBox::Ok);
                     QApplication::quit();                      }, //タイムアウトしたときの処理
                         MECHA_CHECK_INTERVAL, VDATA_SEND_TIMEOUT, true, "Initial Sequence Done..."); // 実行時間、タイムアウト時間、処理完了時のコメント
    }
    else{
        Global::InitialSequence = true; //初期化が完了したことにする
    }
}



#pragma region mecha integration

///
/// \brief commandSendMainWindow 共通で使うコマンド送信ファンクションのサブ
/// \param str
///
void MainWindow::commandSendMainWindow(QString str)
{
    QString cleanStr = str;
    cleanStr.remove('\r'); // \r削除
    cleanStr.remove('\n'); // \n削除
    qInfo() << "S:" << cleanStr.left(20);
    QByteArray ba = str.toUtf8();     //文字列をByteArrayに変換
    emit mcuWorker->dataWriter(ba);
}

// ///
// /// \brief メカとのコマンドレスポンスタイマーを起動する 20260709
// ///
// void MainWindow::StartTimerCommandResponce()
// {
//     // タイマーを開始
//     TimerCommandResponce->start(1000);
// }

///
/// \brief 起動時、及びSTART/STOP/PAUSEボタンを再描画
///
void MainWindow::updateExecutionUI()
{
    // ui->start_btn->setVisible(mechaProcess != MP_Edging || // Stopped
    //     (mechaProcess == MP_Edging && shaveSuspend == ShaveSuspend_Stop) || // Paused
    //     isShaveMonitorTriggered()); // Bevel adjustment operation;
    // ui->pause_btn->setVisible(mechaProcess == MP_Edging && shaveSuspend == ShaveSuspend_Free && !isShaveMonitorTriggered());
    // ui->stop_btn->setEnabled(mechaProcess == MP_Edging || isWaitingChuckCatched);

//  ui->clamp_btn->setEnabled(!ui->pause_btn->isVisible());
//  ui->start_btn->setEnabled(false); //最初、スタートボタンは無効 20261021 最初から有効にしておく
    //リタッチボタンにならないようにする（暫定）
    //ui->start_btn->setPixmap(QPixmap(isShaveMonitorTriggered() || firstPocessingNewJob ? ":/images/Startbtn.png" : ":/images/Retouchbtn.png"));
    
    ////// Debug //////////
    //厚みサンプルデータを読みだす
#if false
    QFile file("thickness.csv");
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&file);
        for(int i = 0; i < ThickDataLength; ++i)
        {
            bool ok;
            int data;
            QString line = in.readLine();
            QStringList parts = line.split(',');
            // partsの各要素がカンマで区切られたデータです
            QString item1 = parts.at(0); // 前面の厚み
            QString item2 = parts.at(1); // 後面の厚み
            data = item1.toInt(&ok); // okにtrueが代入される
            thickness_data_rf_height[i] = data;
            thickness_data_lf_height[i] = data;
            data = item2.toInt(&ok); // okにtrueが代入される
            thickness_data_rr_height[i] = data;
            thickness_data_lr_height[i] = data;
            //  qDebug() << i << thickness_data_rf_height[i] << thickness_data_rr_height[i];
        }
        file.close();
    }
    else{
        toast("Can not Open [thickness.csv]", this);
    }
#else
    //適度な厚みを入れておく
    for(int i = 0; i < ThickDataLength; ++i)
    {
        // 前面の厚み
        thickness_data_rf_height[i] = thickness_data_lf_height[i] = 1000;
        // 後面の厚み
        thickness_data_rr_height[i] = thickness_data_lr_height[i] = 4000;
    }
#endif
}

///
/// \brief  メカにツールパスを送信
/// \param pathType
/// \return
///
 bool MainWindow::toolPathSend()
{
    int asciiLen = 0;
    int binLen;     //ToolPath全データ(X,Z,速度)の長さ
    uint8_t *byteArray; // Byteバッファを定義
    static QByteArray asciAry;
    asciAry.clear(); //空に
    //データタイプ 粗1回
    if(Global::ToolPathType == toolPathType::Rough1st){
        binLen = 1001 * 4 * sizeof(uint16_t);
        byteArray = new uint8_t[binLen];
        memcpy(byteArray, Global::ToolPathAryR1, binLen); //memcpyは並びの順番に配置される
    }
    //データタイプ 粗N回（1周ずつ送る）
    else if(Global::ToolPathType == toolPathType::RoughMulti){
        int pass = Global::RoughPassSending;   //1..N
        //仕上げ/鏡面の1周目は X,Z,T だけ ("RL")
        if (pass <= 1 && Global::LapNoShape) {
            binLen = 1001 * 3 * sizeof(uint16_t);
            byteArray = new uint8_t[binLen];
            memcpy(byteArray, Global::ToolPathAryFn, binLen);
        }
        //粗の1周目は粗1回と同じ並び (S,X,Z,T)
        else if (pass <= 1) {
            binLen = 1001 * 4 * sizeof(uint16_t);
            byteArray = new uint8_t[binLen];
            memcpy(byteArray, Global::ToolPathAryR1, binLen);
        }
        //2周目以降は X,Z,T だけ（Shapeは1周目で送り済み）
        else if (pass - 2 < (int)Global::ToolPathAryRN.size()) {
            binLen = 1001 * 3 * sizeof(uint16_t);
            byteArray = new uint8_t[binLen];
            memcpy(byteArray, Global::ToolPathAryRN[pass - 2].data(), binLen);
        }
        else {
            qDebug() << "toolPathSend RoughMulti pass over:" << pass;
            return false;
        }
        qDebug() << "toolPathSend lap" << pass << "/" << Global::LapCount << "noShape:" << Global::LapNoShape;
    }
    //データタイプ 粗2回
    else if(Global::ToolPathType == toolPathType::Rough2nd){
        binLen = 1001 * 7 * sizeof(uint16_t);
        byteArray = new uint8_t[binLen];
        memcpy(byteArray, Global::ToolPathAryR2, binLen); //memcpyは並びの順番に配置される
    }
    //データタイプ 粗3回
    else if(Global::ToolPathType == toolPathType::Rough3rd){
        binLen = 1001 * 10 * sizeof(uint16_t);
        byteArray = new uint8_t[binLen];
        memcpy(byteArray, Global::ToolPathAryR3, binLen); //memcpyは並びの順番に配置される
    }
    //データタイプ 仕上げ1回 / 仕上げ2回 / ポリッシュ
    else if(Global::ToolPathType == toolPathType::Finish1st ||
            Global::ToolPathType == toolPathType::FinishMulti ||
            Global::ToolPathType == toolPathType::Finish2nd ||
            Global::ToolPathType == toolPathType::Polish ){
        binLen = 1001 * 3 * sizeof(uint16_t);
        byteArray = new uint8_t[binLen];
        memcpy(byteArray, Global::ToolPathAryFn, binLen); //memcpyは並びの順番に配置される
    }
    // //データタイプ 仕上げ2回
    // else if(Global::ToolPathType == toolPathType::Finish2nd){
    //     binLen = 1001 * 3 * sizeof(uint16_t);
    //     byteArray = new uint8_t[binLen];
    //     memcpy(byteArray, Global::ToolPathAryFn, binLen); //memcpyは並びの順番に配置される
    // }
    //データタイプ 溝
    else if(Global::ToolPathType == toolPathType::Grooveing){
        binLen = 1001 * 4 * sizeof(uint16_t);
        byteArray = new uint8_t[binLen];
        memcpy(byteArray, Global::ToolPathAryGr, binLen); //memcpyは並びの順番に配置される
    }
    else{
        binLen = 0;
        qDebug() << "toolPathSend Argument Error!";
        return false;
    }
    // for(int i = 0; i < 10; ++i){
    //     qDebug() << i << Global::ToolPathAryR1[i][0];
    // }

    //BASE64に変換する
    asciiLen = b64_bin(asciAry, byteArray , binLen);
    delete byteArray; //メモリ開放を忘れない
    qDebug() << "Size:" << asciiLen << "Len:" << asciAry.length(); //デバッグ
//  qDebug() << "//////////////\n" << asciAry << "\n/////////////////"; //デバッグ
    //ツールパスフラグを OFF
    TpassStatus = TpathNull;
    //ToolPathをメカに送信
    ToolPathDataSend(asciAry); //このファンクションを読んでいるのはここだけ
    return true;
}


/// \brief ツールパスを作成（粗、その他共通）
/// \param Global::WheelSelect
/// \return
bool  MainWindow::toolPathMake()
{
    bool okng;
    //砥石によって計算方法を分ける
    if(Global::WheelSelect == WheelPlaRough || Global::WheelSelect == WheelGlassRough){
        //粗削りツールパス計算
        okng = toolPathInstance->CalcToolPathAndCutAmount(true);
        //厚みデータなしにする
        Global::ThicknessTraceFlg = false;
    }
    else if(Global::WheelSelect == WheelGroove){ //溝
        //溝掘りツールパス計算
        okng = toolPathInstance->CalcToolPathGloove();
    }
    else if(Global::WheelSelect == WheelSafetyLower || Global::WheelSelect == WheelSafetyUpper ){ //面取り
        //面取りツールパス計算
        okng = toolPathInstance->CalcToolPathSafetyBevel();
    }
    else{ // Global::WheelSelect == WheelFinishBevel/WheelFinishFlat/WheelPolishBevel/WheelPolishFlat
        //仕上げツールパス計算
        okng = toolPathInstance->CalcToolPathGeneral();
    }
    if(!okng){
        qDebug() << "toolPathMake Error!!";
        return false;
    }
    return true;
}

///
/// \brief mecha.cppから厚み準拠モードをコールするためのお助けファンクション
///
void  MainWindow::onCheckThickBased_m(bool on_off)
{
//    lens3DEditor->onCheckThickBased(state);
    lens3DEditor->checkBoxThickBasedHelp(on_off); //厚み実測チェックボックスをONする
}

//ツールパス１回目送信完了を確認する ★いまんところ使っていない★
bool MainWindow::isTpathSendComlpeted()
{
    qDebug() << "Check TpassStatus....";
    // //下記はつかえない（例外発生する）
    // if(TpassStatus == TpathComplete) {
    //     return true;
    // }
    return TpassStatus == TpathComplete;
}


// bool MainWindow::isSizeNotEnough()
// {
//     return true;
// }

bool MainWindow::isShaveMonitorTriggered()
{
//    return shaveMonitor.action == Monitor_Suspend;
    return true;
}

///
/// \brief チャックのCLOSE待ちをキャンセルしてOPENする（安全優先）
///
void MainWindow::cancelWaitingChuck()
{
    //チャックの閉待ちしていないときは戻る
    if (!isWaitingChuckCatched) return;

    //チャックの閉待ちしているときは・・・
    isWaitingChuckCatched = false; //チャック閉待ち状態をOFFにして
    //チャックを開にする
   //mecha_action(CR_Chuck, Chuck_Release);
    waitForCondition(this,
        [=]() { return chuckStatus == Chuck_Release; },
        [=]() { },
        [=]() { if (Global::isTestWithoutMecha) chuckStatus = Chuck_Release; },
        MECHA_CHECK_INTERVAL, MAX_CHUCK_RELEASE_TIME, true, "CR_Chuck->Chuck_Release in releaseChuck");
    updateExecutionUI(); //起動時、及びSTART/STOP/PAUSEボタンを再描画
}


void MainWindow::processSizeNotEnough()
{
    QMessageBox::StandardButton reply = QMessageBox::question(this, "Confirm",
        QString("Size is not enough. Would you like to continue still?"), QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (reply == QMessageBox::Yes) {
        qDebug() << "Touched Yes in Size Not Enough";
        // Send ShaveCommand_Allow
        //mecha_action(CR_ShaveStart, ShaveCommand_Allow);
        /*
        // waitForCondition(this,
        //     [=]() { return isProcessingFinished(); },
        //     [=]() {
        //         ui->start_btn->setEnabled(true);
        //         if (shaveError == ShaveError_Normal) ; firstPocessingNewJob = false;
        //         updateExecutionUI();
        //     },
        //     [=]() {
        //         if (Global::isTestWithoutMecha) {
        //             mechaProcess = MP_Idle; shaveError = ShaveError_Size;
        //         }
        //     },
        //     200, Global::isTestWithoutMecha ? 3000: MAX_PROCESSING_COMPLETION_TIME,
        //     true, "ShaveCommand_Full for confirm in executeStart");
        */
        updateExecutionUI();
    } else { // No
        ui->pause_btn->setEnabled(false);
        //mecha_action(CR_ShaveBreak);
        /*
        waitForCondition(this,
            [=]() { return isProcessingStopped(); },
            [=]() { ui->start_btn->setEnabled(true); ui->pause_btn->setEnabled(true); updateExecutionUI(); },
            [=]() { if (Global::isTestWithoutMecha) { mechaProcess = MP_Idle; chuckStatus = Chuck_Release; } },
            MECHA_CHECK_INTERVAL, MAX_STOP_TIME, true, "CR_ShaveBreak for confirm in executeStart");
        */
    }
}

///
/// \brief スタートボタンを有効／無効にする
/// \param att
///
void MainWindow::SetStartButtonAttribute(bool att)
{
    if(att) ui->start_btn->setEnabled(true);
    else    ui->start_btn->setEnabled(false);
}

//#define PSOCESS_TEST
///
/// \brief スタートボタンが押された
///
void MainWindow::executeStart()
{
    // //切削条件をデバッグ表示
    qDebug() << "***materialType:" << Global::materialType;
    qDebug() << "***frameType:" << Global::frameType;
    qDebug() << "***polishType:" << Global::polishType;
    qDebug() << "***frontSafetyBevelType:" << DATA_3D->frontSafetyBevelType;
    qDebug() << "***rearSafetyBevelType:" << DATA_3D->rearSafetyBevelType;
    qDebug() << "Global::operationType:" << Global::operationType; //"Auto", "Semi", "Manual" が表示される
   //return;

#ifndef PSOCESS_TEST
    //クランプをチェック
    if (chuckStatus != Chuck_Catch) {
        //クランプしていなかったらメッセージを出すだけ
        toast("Please Chuck Close...", this);
        return;
    }
    //防水ドアをチェック,開ならなにもしない
    //  設定画面の Door safety（door_opens_to_cmb）2026-12-10
    //    "Stop Processing"     : ドアが開なら加工しない（ドアセンサー有効。未設定もこちら）
    //    "Continue Processing" : ドアの状態にかかわらず加工する（ドアセンサー無効）
    const bool doorSensorEnabled = !SETTING_DB->get("door_opens_to_cmb").startsWith("Continue");
    if (!doorSensorEnabled) {
        qDebug() << "Door safety: Continue Processing (door sensor disabled)";
    }
    if (doorSensorEnabled && Global::doorOpened) {
        toast("Please Door Close....", this);
        if (Global::isTestWithoutMecha)
            Global::doorOpened = false;
        else
            return;
    }
#endif

    //----切削条件からプロセスケースを抽出する----///
    //レンズ
    int lensType = 0;
    if (Global::materialType == "GL")
        lensType = lensGL;      //1
    else if (Global::materialType == "PL")
        lensType = lensPL_HI;   //2
    else if (Global::materialType == "HI")
        lensType = lensPL_HI;   //2
    else if (Global::materialType == "PC")
        lensType = lensPC_TR;   //3
    else if (Global::materialType == "TR")
        lensType = lensPC_TR;   //3
    else {
        qDebug() << "Invalid LensType!!";
        toast("Invalid LensType!!", this);
        return;
    }
    //フレーム
    int flameType = 0;
    if (Global::frameType == "Bevel-PLA") {
        flameType = FlameBevel;
    }
    else if (Global::frameType == "Bevel-Metal") {
        flameType = FlameBevel;
    }
    else if (Global::frameType == "Groove") {
        flameType = FlameGroove;
    }
    else if (Global::frameType == "Flat") {
        flameType = FlameFlat;
    }
    else{
        qDebug() << "Invalid FrameType!!";
        toast("Invalid FrameType!!", this);
        return;
    }
    //磨き
    int polishType = 0;
    if(Global::polishType == "Polish_Off")
        polishType = polishOff;
    else if(Global::polishType == "Polish_On")
        polishType = polishOn;
    else{
        qDebug() << "Invalid PolishType!!";
        toast("Invalid PolishType!!", this);
        return;
    }
    //面取り表と裏  ※それぞれ ０=なし、1=小、2=大
    int safetyFront = DATA_3D->frontSafetyBevelType;
    int safetyRear =  DATA_3D->rearSafetyBevelType;

    //プロセスケース番号を抽出
    int processCase = 0;
    for(int i = 0; ; ++i){
        if( Global::PrcsCaseByCondition[i][0]== 0) break;
        //レンズ選択
        if(lensType == Global::PrcsCaseByCondition[i][0] &&
          flameType == Global::PrcsCaseByCondition[i][1] &&
          (polishType == Global::PrcsCaseByCondition[i][2] || polishAny ==Global::PrcsCaseByCondition[i][2]) ){
            processCase = Global::PrcsCaseByCondition[i][3];
            break;
        }
    }
    qDebug() << "processCase=" << processCase;
    //使えない組み合わせの時に警告
    if(!Global::WheelOrderByCase[processCase][0]){
        QMessageBox::warning(nullptr, "Error", "その組み合わせは使えません");
        return;
    }
    //砥石組み合わせリストを作る
    Global::CurrentWheelList.clear(); //毎回クリアしておく
    for(int i =0; ; ++i){
        if(Global::WheelOrderByCase[processCase][i] != NULL) {
            int wheel = Global::WheelOrderByCase[processCase][i];
            Global::CurrentWheelList.append(wheel);
            //qDebug() << "***WHEEL " << i + 1 << "No:" << Global::CurrentWheelList.at(i);
        }
        else{
            //WheelOrderByCaseがNULLだと終わり
            break;
        }
    }
    //面取り「あり」なら砥石を追加する
    if(safetyFront != 0){
        //前（フロント）があれば追加
        Global::CurrentWheelList.append(WheelSafetyLower);
    }
    if(safetyRear != 0){
        //後ろ（バック）があれば追加
        Global::CurrentWheelList.append(WheelSafetyUpper);
    }
    //砥石リストの最後に終わりのマークを入れる
    Global::CurrentWheelList.append(NULL); //最後は0

    //デバッグ-----------
    int listN = Global::CurrentWheelList.count();
    for(int i =0; i < listN - 1; ++i){
        int wheel = Global::CurrentWheelList.at(i);
        QString wheelName;
             if(wheel == WheelPlaRough) wheelName = "WheelPlaRough";
        else if(wheel == WheelGlassRough) wheelName = "WheelGlassRough";
        else if(wheel == WheelFinishBevel) wheelName = "WheelFinishBevel";
        else if(wheel == WheelFinishFlat) wheelName = "WheelFinishFlat";
        else if(wheel == WheelPolishBevel) wheelName = "WheelPolishBevel";
        else if(wheel == WheelPolishFlat) wheelName = "WheelPolishFlat";
        else if(wheel == WheelGroove) wheelName = "WheelGroove";
        else if(wheel == WheelSafetyLower) wheelName = "WheelSafetyLower";
        else if(wheel == WheelSafetyUpper) wheelName = "WheelSafetyUpper";
        qDebug() << "***WHEEL**** " << i + 1 << wheelName;
    }
    //----------------
    //砥石番号インデクス初期化
    Global::CurrentWheelIndex = 0;
    //return;

    //開始ボタンを無効に
    SetStartButtonAttribute(false);
    ui->start_btn->update();
    QCoreApplication::processEvents(); // 再描画しないと反映しない?

    //メインの状態がアイドルなら
    if(Global::MainStatus == MStatusIdle){
        //パラメータのマテリアルトレースがON、かつ「面取りだけ」フラグがOFFのとき・・・
        if(ALIGMENT_DB->get(EnableMTrace) && !ALIGMENT_DB->get(SafetyFrontOnly) &&  !ALIGMENT_DB->get(SafetyRearOnly)){
            Global::MainStatus = MStatusMaterial;    //マテリアル測定へ（正規）
        }
        //パラメータのマテリアルトレースがOFFなら
        else{
            Global::MainStatus = MStatusRounghStart; //マテリアル測定しないで 切削開始する場合
        }
    }
    else{
        //アイドルじゃないならアイドルにする
        Global::MainStatus = MStatusIdle;
        QMessageBox::information(nullptr, "注意", "変な状態だったのでアイドルに戻しました");
    }
}

///
/// \brief クランプボタンが押された処理
///
void MainWindow::executeClamp()
{
    if(chuckStatus == Chuck_Release)
    {
        qDebug() << ">>>>Now chuck [OPEN] then order to [CLOSE]";
    }
    else //if(chuckStatus == Chuck_Catch)
    {
        qDebug() << ">>>>Now chuck [Not OPEN] then order to [OPEN]";
    }

    /*
    //チャックのCLOSE待ちしているときは・・・
    if (isWaitingChuckCatched) {
        //CLOSE待ちをキャンセルしてOPENする（安全優先）
        cancelWaitingChuck(); return;
    }
    */
    //オルタネートさせる（現在CLOSEならOPEN、OPENならCLOSE）
    chuck_status targetStatus;
    enum MechaOrderId id = ChuckOpen;
    if (chuckStatus == Chuck_Release) {
        //現在 [OPEN]なら[CLOSE]する
        targetStatus = Chuck_Catch;
        id = ChuckClose;
    } else {
        // [OPEN]以外(MOVEも)すべて[OPEN]する
        targetStatus = Chuck_Release;
        id = ChuckOpen;
    }
    //メカに送信
    MechaOrder(id);

    //ボタンを無効に
    ui->clamp_btn->setEnabled(false);

    if (targetStatus == Chuck_Release) {
        //[OPEN]要求なら
        waitForCondition(this,
            [=]() { return (chuckStatus == targetStatus || chuckStatus == Chuck_Error); },  //←チェックを終了する条件
            [=]() { ui->clamp_btn->setEnabled(true); toast("Chuck Opend", this);  },  //成功応答ならボタンを有効にする
        //  [=]() { if (Global::isTestWithoutMecha) chuckStatus = targetStatus; },
            [=]() { toast("Chuck Timeout!!", (QWidget*)(this->parent())); }, //chuckStatus = targetStatus; }, //タイムアウトしたときの処理
            MECHA_CHECK_INTERVAL, MAX_CHUCK_RELEASE_TIME, true, "CHUCK OPEN"); // チェックインターバル時間、タイムアウト時間、処理完了時のコメント
    } else {
        //[CLOSE]要求なら
        waitForCondition(this,
            [=]() { return(chuckStatus == targetStatus || chuckStatus == Chuck_Error); },
            [=]() { ui->clamp_btn->setEnabled(true); toast("Chuck Closed", this);}, //ボタンを有効に
         // [=]() { if (Global::isTestWithoutMecha) chuckStatus = targetStatus; },
            [=]() { toast("Chuck Timeout!!", (QWidget*)(this->parent())); }, //; chuckStatus = targetStatus; }, //タイムアウトしたときの処理
            MECHA_CHECK_INTERVAL, MAX_CHUCK_RELEASE_TIME, true, "CHUCK CLOSE");
    }
}

///
/// \brief [PAUSE]ボタンが押されたとき
///
void MainWindow::executePause()
{
    // if (shaveSuspend == ShaveSuspend_Stop) {
    //     qDebug() << "Machine has already been paused.";  return;
    // }
    //ui->pause_btn->setEnabled(false);
    /*
    mecha_action(CR_ShaveSuspend, ShaveSuspend_Stop);
    waitForCondition(this,
        [=]() { return shaveSuspend == ShaveSuspend_Stop; },
        [=]() { ui->pause_btn->setEnabled(true); updateExecutionUI(); },
        [=]() { if (Global::isTestWithoutMecha) shaveSuspend = ShaveSuspend_Stop; },
        MECHA_CHECK_INTERVAL, MAX_PAUSE_RESUME_TIME, true, "ShaveSuspend_Stop in executePause");
    */
   // updateExecutionUI();

    //メカの割込みを停止／開始
    MechaOrder(InterruptStop);
}

///
/// \brief STOPボタンが押された
///
void MainWindow::executeStop()
{
#if false
    // if (isWaitingChuckCatched) {
    //     cancelWaitingChuck(); return;
    // }

    if (isProcessingStopped()) {
        qDebug() << "Machine has already stopped processing.";  return;
    }
    ui->stop_btn->setEnabled(false);
    /*
    mecha_action(CR_ShaveBreak);
    waitForCondition(this,
        [=]() { return isProcessingStopped(); },
        [=]() { ui->stop_btn->setEnabled(true); updateExecutionUI(); },
        [=]() { if (Global::isTestWithoutMecha) { mechaProcess = MP_Idle; chuckStatus = Chuck_Release; } },
        MECHA_CHECK_INTERVAL, MAX_STOP_TIME, true, "CR_ShaveBreak in executeStop");
    */
    updateExecutionUI();
#endif

    //プロセスを停止
    MechaOrder(ProcessStop);
    //メインの状態遷移をアイドルに変更
    Global::MainStatus = MStatusIdle;
    //スタートボタンを有効にする
    SetStartButtonAttribute(true);

    // //test 20260723
    // QString str = SETTING_DB->get("pl_plus_0_cmb"); //,operation_mode_cmb
    // qDebug() << "pl_plus_0_cmb:" << str;

    //SendValueDataAllAndHome();
    // SetValueData(AlignBaseXis, 123.45);
    // SetValueData(AlgnBis, 222.22);
    // SetValueData(MechaTmp4, 333.33);
}

void MainWindow::handleError()
{
     //nomecha
    // if (prevShaveError != shaveError && (shaveError < ShaveError_Count && shaveError >= ShaveError_Default)) {
    //     const char *const shaveErrorMsgs[ShaveError_Count - ShaveError_Default] = {
    //         "Failed to finish a job.",	// ShaveError_Default
    //         "Failed to finish a job. Command error",	// ShaveError_Command,
    //         "Failed to finish a job. Parameter error.",	// ShaveError_Parameter,
    //         "No pattern is used.",		// ShaveError_Pattern,
    //         "Lens size is not enough. Please check PD and EP value", // ShaveError_PDDT,
    //         "Lens size is not enough.",	// ShaveError_Size,
    //         "The lens size is not enough to proceed.Please re-enter PD and EP or proceed to process with \"manual mode.\"",	// ShaveError_Inadequate,
    //         "Failed to finish a job.",	// ShaveError_Busy,
    //         "Can proceed. Please clamp lens.",	// ShaveError_Chuck,
    //         "A machine error. Failed to Process.",	// ShaveError_Mecha,
    //         "A Size measurement error. Failed to process.",	// ShaveError_Trace,
    //         "A spindle motor error. Failed to process.",	// ShaveError_ACmotor,
    //         "Failed to finish a job.",	// ShaveError_Volume,
    //     };
    //     QString msg = shaveErrorMsgs[shaveError -  ShaveError_Default];
    //     if (!msg.isEmpty()) toast(msg, this);
    //     prevShaveError = shaveError;
    // }
}

//nomecha
// void MainWindow::onMechaStatusChanged(mecha_status_change changed_status)
// {
//     switch (changed_status) {
//     case MSC_Default: break;
//     case MSC_mechaProcess: break;
//     case MSC_mechaStatus: break;
//     case MSC_chuckStatus: break;

//     //ここがプロセスシーケンスが変化したときの処理
//     case MSC_processSequence:
//         //厚み測定が完了したら・・・
//         if(processSequence == PSeq_EdgeTraced){
//             //ツールパス計算をする
//             if(toolPathInstance->CalcToolPathSafetyBevel()){
//                 //成功したら、ツールパス計算完了を通知する
//             //  toolpath_config(ToolPath_BevelFront); //表面ツールパスを用意したら
//             //  toolpath_config(ToolPath_BevelRear); //裏面ツールパスを用意したら、
//             }
//         }
//         break;

//     //切削のレスポンス
//     case MSC_shaveResponse:
//         qDebug() << "MSC_shaveResponse" << QString::number(processSequence);
//         break;

//     case MSC_shaveError: handleError(); break;
//     case MSC_shaveSuspend: break;

//     case MSC_shaveMonitor:
//         if (shaveMonitor.action == Monitor_Pass) {
//             // TODO:下記を実行すると例外が発生するので削除した
//            // lens3DEditor->update3DView(); //３Dデータの再描画
//         }
//         break;

//     case MSC_traceStatus: break;
//     case MSC_alignmentStatus: break;

//     case MSC_Count: break;
//     }
// }

void MainWindow::loadSavedParameters()
{
    // アライメント値を読み出す
    //ALIGMENT_DB->load();

    // Set default values
    settingWidget->sendDefaultData();
}

#pragma endregion // mecha integration

bool MainWindow::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress) {
        QLabel *label = qobject_cast<QLabel *>(obj);
        if (label && label->isEnabled()) {
            qDebug() << "-> " << label->objectName();

            static QList dropdownButtons = {
                ui->select_lens_material_type_btn->objectName(),
                ui->select_lens_frame_type_btn->objectName(),
                ui->select_front_safety_bevel_btn->objectName(),
                ui->select_back_safety_bevel_btn->objectName(),
                ui->select_frame_polish_type_btn->objectName(),
                ui->select_operation_type_btn->objectName(),
                ui->select_soft_type_btn->objectName(),
            };

            //会社のアイコンがクリックされたとき
            if (label->objectName() == ui->brand->objectName()) { // Brand
                //restartApp();
                QMessageBox::StandardButton reply = QMessageBox::question(this, "QUIT",
                  QString("Do you want to close the application?"), QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
                if (reply == QMessageBox::Yes) {
                    QApplication::quit();
                }
            } else if (label->objectName() == ui->clamp_btn->objectName()) { // Clamp
                executeClamp();
            } else if (label->objectName() == ui->stop_btn->objectName()) { // Stop
                executeStop();
            } else if (label->objectName() == ui->start_btn->objectName()) { // Start
                executeStart();
            } else if (label->objectName() == ui->pause_btn->objectName()) { // Pause
                executePause();
            } else if (label->objectName() == ui->db_btn->objectName()) {
                showJobTable();
            } else if (dropdownButtons.contains(label->objectName())) {
                showDropdown(label);
            //メイン画面で工具のアイコンをクリックされたとき
            } else if (label->objectName() == ui->tool_btn->objectName()) {
                ui->header->setVisible(false);
                ui->footer->setVisible(false);
                ui->main_area->setCurrentWidget(toolViewWidget);
            //メイン画面でギアのアイコンをクリックされたとき
            } else if (label->objectName() == ui->settings_btn->objectName()) {
                ui->header->setVisible(false);
                ui->footer->setVisible(false);
                ui->main_area->setCurrentWidget(settingWidget);
                settingWidget->updateData();
            }
        } else if (qobject_cast<QLineEdit *>(obj) == ui->job_number_input) {
            // Show job dropdown instead of keyboard
            if (ui->job_number_input->text() != "") {
                jobNum = ui->job_number_input->text();
                //画面切り替えはオルターネートにする
                if(this->keyboardWidget != ui->main_area->currentWidget()){
                    ui->main_area->setCurrentWidget(this->keyboardWidget);
                    returnWeget = this->keyboardWidget;
                    this->keyboardWidget->setText(ui->job_number_input->text());
                }
                else{
                    ui->main_area->setCurrentWidget(lens2DEditor);
                }
            }
        } else {
            return false;
        }
        return true;
    }
    return QObject::eventFilter(obj, event);
}


///
/// \brief ドロップダウン式の選択アイコンが変更された時に実行される
/// \param option
///
void MainWindow::onOptionSelected(const Option &option)
{
    PixmapDropdown *curDropDown = qobject_cast<PixmapDropdown *>(sender());
    QString name = curDropDown->getInitiatorName();
    if (name == ui->select_lens_material_type_btn->objectName()) {
        qDebug() << "Lens material type selected:" << option.name;
        Global::materialType = option.name; sendMaterialType();
    } else if (name == ui->select_soft_type_btn->objectName()) {
        qDebug() << "Lens soft type selected:" << option.name;
        Global::softType = option.name; sendSoftType();
        emit softTypeChanged();
    } else if (name == ui->select_frame_polish_type_btn->objectName()) {
        qDebug() << "Frame polish type selected: " << option.name;
        Global::polishType = option.name; sendPolishType();
        emit polishTypeUpdated();
    } else if (name == ui->select_operation_type_btn->objectName()) {
        //オート、セミ、マニュアルを切り替えるとここが実行される
        qDebug() << "Operation type selected: " << option.name;
        JOB_DB->updateRecord(ui->job_number_input->text(), "operation_type", option.name);
        Global::operationType = option.name; sendOperationType();
        emit operationTypeChanged();
    } else if (name == ui->select_lens_frame_type_btn->objectName()) {
        qDebug() << "Frame Type selected: " << option.name;
        JOB_DB->updateRecord(ui->job_number_input->text(), "frame_type", option.name);
        emit bevelTypeUpdated(option.name);
        Global::frameType = option.name; sendFrameType();
    } else if (name == ui->select_front_safety_bevel_btn->objectName()) {
        qDebug() << "Front safety bevel type selected: " << option.name;
        emit safetyBevelTypeUpdated(1, option.name);
    } else if (name == ui->select_back_safety_bevel_btn->objectName()) {
        qDebug() << "Back safety bevel type selected: " << option.name;
        emit safetyBevelTypeUpdated(2, option.name);
    }
    //onShapeEditPressed();// 20260806 削除
}

void MainWindow::showDropdown(QWidget *obj)
{
    QMap<QString, QString> directoryMap = {
       {ui->select_soft_type_btn->objectName(), ":/images/Soft Types"},
       {ui->select_lens_material_type_btn->objectName(), ":/images/Material Types"},
       {ui->select_lens_frame_type_btn->objectName(), FRAME_TYPE_PATH},
       {ui->select_front_safety_bevel_btn->objectName(), FRONT_SAFTY_BEVEL_PATH},
       {ui->select_back_safety_bevel_btn->objectName(), REAR_SAFTY_BEVEL_PATH},
       {ui->select_frame_polish_type_btn->objectName(), ":/images/Frame Polish Types"},
       {ui->select_operation_type_btn->objectName(), OPERATION_TYPE_PATH}};

    QString directoryPath = directoryMap.value(obj->objectName(), "");
    if (directoryPath.isEmpty())
        return;

    QDir dir(directoryPath);
    QStringList fileList = dir.entryList(QDir::Files);
    QVector<Option> options;

    for (const QString &fileName : fileList) {
        Option item;
        item.name = fileName.section('.', 0, 0);
        item.image = dir.filePath(fileName);
        options.append(item);
    }

    PixmapDropdown *dropdown = new PixmapDropdown(obj, this, options);
    QPoint buttonPos = obj->mapToGlobal(QPoint(0, 0));
    QSize buttonSize = obj->size();
    dropdown->adjustPosition(buttonPos, buttonSize, this);
    connect(dropdown, &PixmapDropdown::optionSelected, this, &MainWindow::onOptionSelected);
    dropdown->exec();
}

void MainWindow::showJobTable()
{
    ui->footer->setVisible(false);
    ui->header->setVisible(true);
    ui->job_number_input->setEnabled(false);
    ui->job_number_input->setText("");
    jobsTableWidget->loadData();
    ui->main_area->setCurrentWidget(jobsTableWidget);
    // DBボタンを非表示にする
    ui->db_btn->hide();
}

void MainWindow::onTextInputReceived(const QString &text)
{
    if (text == "enter") {
        QString curJobNum = ui->job_number_input->text();
        JOB_DB->updateRecord(jobNum, "job_number", curJobNum);
        onSelectedJob();
        return;
    }
    ui->job_number_input->setText(text);
}

///
/// \brief 2D画面の時に「画面切り替えボタン」が押された時に実行される->3D画面に切り替える
///
void MainWindow::onShapeEditPressed()
{
     ui->footer->setVisible(true);
    ui->header->setVisible(true);

    //レンズRLが選択されていないとき(DB選択時)は右をデフォルトにする
    if(Global::lensSide == Side::None){
        Global::lensSide = DEFAULT_LENS_SIDE;
    }
    lens3DEditor->changeSide(Global::lensSide);

    lens3DEditor->updateBevelType(JOB_DB->getFieldValue(ui->job_number_input->text(), "frame_type"));
    ui->main_area->setCurrentWidget(lens3DEditor);
    // DBボタン表示する
    ui->db_btn->show();
//  currentWedget = "lens3DEditor";
    returnWeget = ui->main_area->currentWidget();
//  ui->start_btn->setEnabled(true); //3D表示されたらスタートボタン有効  20261021 3D表示されなくても有効にしてみる

    //ヤゲン位置のデフォルト設定
    bevelSettingDefault(); //settings.cppでも呼ばれる
#if false //下記の２つをbevelSettingUpdate()の中に入れた
   //  //とりあえずやってみよう 20260724 ★lensFrameZ[]は使わない★
   //  DATA_3D->updateDataL3D(DATA_2D->getModifiedPoints(Global::lensSide), DATA_2D->lensFrameZ);
   // // TODO:下記実行すると例外が発生するかも？  20260723 20260724
   // lens3DEditor->update3DView(); //３Dデータの再描画
#endif
      //切り替えごとにサイズをチェックする
      //マテリアルサイズのチェックとサイズ不足時のダイアログを表示
      materialSizeCheckAndDialog(false);

    // //切削条件をデバッグ表示
    // qDebug() << "***frameType:" << Global::frameType;
    // qDebug() << "***polishType:" << Global::polishType;
    // qDebug() << "***frontSafetyBevelType:" << DATA_3D->frontSafetyBevelType;
    // qDebug() << "***rearSafetyBevelType:" << DATA_3D->rearSafetyBevelType;
}

///
/// \brief 3D画面の時に「画面切り替えボタン」が押された時に実行される->2D画面に切り替える
///
void MainWindow::onFrameEditPressed()
{
    ui->header->setVisible(true);
    ui->footer->setVisible(true);
    ui->main_area->setCurrentWidget(lens2DEditor);
    // DBボタン非表示する
    ui->db_btn->show();
    returnWeget = ui->main_area->currentWidget();

//   currentWedget = "lens2DEditor";
}

///
/// \brief マテリアルデータを取得したときのスロット
///
void MainWindow::materialDataGetSlot()
{
    toast("Material Data has been Receive", this);

    //マテリアル表示する画面の再描画
    //  ui->shape_comapre_2d_view->setDisplayMode() を実行するためにとりあえずR/L選択ボタンの処理で代用
    lens3DEditor->changeSide(Global::lensSide);

    //マテリアル実測サイズのチェックとサイズ足らないときの処理
    materialSizeCheckAndDialog(true);

    /*
    //以下、失敗例
    // qDebug() << "Global::Show_Mode=" << Global::Show_Mode; // Show_Modeはあてにならないかもしれません
    // lens3DEditor->updateOperationType(); 動いたけど惜しい
    // lens2DEditor->updateUiState(); 動いたけどShowModeが違う
    // lens2DEditor->setDisplayMode(ShowMode::ShapeCompareMode, Global::lensSide); だめ、他画面がおかしくなる
    //void Lens2DViewer::drawView()
    //LENS_2D_V->drawView(); ダメだった
    */
}

///
/// \brief MainWindow::マテリアルサイズのチェックとダイアログの処理
/// \param mode false=サイズ不足自はメッセージだけ、true=サイズ不足時は処理を選択させる
///
void MainWindow::materialSizeCheckAndDialog(bool mode)
{
    //下記を改造して使ってもいいと思う
    // QString objName = "lbl_self_calib_travel";
    // AlignmentDlg dlg(objName, this); dlg.exec();
    QMessageBox::StandardButton reply;

    //実測サイズをチェックする
    bool chkFlg = toolPathInstance->CheckMaterialSize(Global::MaterialTraceFlg);
    //サイズが十分なら
    if(chkFlg) {
        //mode=true（マテリアルデータを受信したとき）
        if(mode){
            //メインの状態がマテリアルデータ受信完了待ちなら
            if(Global::MainStatus == MStatusMaterialWC){
                // //テストのためOKでもダ一時停止してイアログを表示する（その間にレンズを取り除くことができる）
                // reply = QMessageBox::question(this, "確認", "マテリアルサイズは足ります。\n切削を続けますか？", QMessageBox::Yes | QMessageBox::No);
                // // 「はい」が選ばれたときの処理
                // if (reply == QMessageBox::Yes) {
                     //切削開始
                     Global::MainStatus = MStatusRounghStart; //粗切削開始
                // }
                // // 「いいえ」が選ばれたときの処理
                // else{
                //     Global::MainStatus = MStatusIdle; //状態をアイドルにする
                //     //スタートボタンを有効にする
                //     SetStartButtonAttribute(true);
                // }
            }
            //特に期待していないとき
            else{
                //メッセージだけ
                //QMessageBox::information(this, "確認", "マテリアルデータを受信しました。サイズはサイズは足ります。");
            }
        }
    }
    //サイズ不足なら
    else{
        //とりあえずメッセージだけ QMessageBoxはカスタマイズできるので実際は見栄えよくする必要がある
        if(mode){
            //加工処理を選択させる
            reply = QMessageBox::question(this, "確認", "マテリアルサイズが足りません。\n切削を続けますか？", QMessageBox::Yes | QMessageBox::No);
            // 「はい」が選ばれたときの処理
            if (reply == QMessageBox::Yes) {
                //メインの状態がマテリアルデータ受信完了待ちなら
                if(Global::MainStatus == MStatusMaterialWC){
                    //切削開始
                    Global::MainStatus = MStatusRounghStart; //粗切削開始
                }
            }
            // 「いいえ」が選ばれたときの処理
            else {
                //無条件に・・・
                Global::MainStatus = MStatusIdle; //状態をアイドルにする
                //スタートボタンを有効にする
                SetStartButtonAttribute(true);
            }
        }
        else{
            //ワーニングだけ
            QMessageBox::warning(this, "確認", "マテリアルサイズが足りません。");
        }
    }

}

///
/// \brief 自動でさっきの画面に戻るスロット
///
void MainWindow::onCurrentWedget()
{
    if(returnWeget == lens2DEditor){
        onFrameEditPressed();
    }
    else  if(returnWeget == lens3DEditor){
        onShapeEditPressed();
    }
    else{
        showJobTable();
    }
}

//これはたぶん使っていない
void MainWindow::onJobSelected(const QString &jobNumber)
{
    ui->job_number_input->setText(jobNumber);
    onSelectedJob();
}

///
/// \brief JOBを選択するとスロットを経由してこれが呼ばれる
///
void MainWindow::onSelectedJob()
{
    QString jobNumber = ui->job_number_input->text();
    qDebug() << "Entered job number =" << jobNumber;

    QString vcaText;
    if (!jobNumber.isEmpty()) {
        try {
            vcaText = JOB_DB->getRecordByJobNum(jobNumber)["data"].toString();
            Global::operationType = JOB_DB->getFieldValue(jobNumber, "operation_type");
            Global::frameType = JOB_DB->getFieldValue(jobNumber, "frame_type");
        } catch (...) {
            QMessageBox::warning(this, "Error", "Record with this job number not found");
            return;
        }
    }
    //デフォルトJOB番号をグローバルに記録しておく
    Global::defaultJobNumber = jobNumber;

    if (vcaText.isEmpty()) {
        QFile file(QCoreApplication::applicationDirPath() + "/" + "VCA-09-026.txt");
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream in(&file);
            vcaText = in.readAll();
            file.close();
        } else {
            QMessageBox::warning(this, "Error", "Failed to open default text file");
            return;
        }
    }
//     //周長、カーブ、そり角をグローバル変数に格納する 20251020
//     Global::circumference_R = JOB_DB->getRecordByJobNum(jobNumber)["circumference_r"].toString();
//     Global::circumference_L = JOB_DB->getRecordByJobNum(jobNumber)["circumference_l"].toString();
//     Global:: base_curve_R= JOB_DB->getRecordByJobNum(jobNumber)["base_curve_r"].toString();
//     Global:: base_curve_L= JOB_DB->getRecordByJobNum(jobNumber)["base_curve_l"].toString();
//     Global:: form_angle_R= JOB_DB->getRecordByJobNum(jobNumber)["form_angle_r"].toString();
//     Global:: form_angle_L= JOB_DB->getRecordByJobNum(jobNumber)["form_angle_l"].toString();

    firstPocessingNewJob = true; //これは何をしているかわからない

#if true
    Global::lensSide = DEFAULT_LENS_SIDE;
#else
    Global::lensSide = UNKNOWN_LENS_SIDE;  //changeSide()を起動させるため最初は未定に ←ヤメ
#endif
    Global::isFrameCenterMode = true;   //false=枠芯、true=光芯
    Global::materialType == "PL";
    Global::softType = "Soft_off";
    Global::polishType = "Polish_Off";
    Global::showHeightType = SETTING_DB->defaultHeightType();
    DATA_3D->initParameters();

    ui->footer->setVisible(true);
    ui->start_btn->setPixmap(QPixmap(":/images/Startbtn.png"));
    ui->job_number_input->setEnabled(true);

    ui->select_operation_type_btn->setPixmap(QPixmap(OPERATION_TYPE_PATH + QString("/%2.png").arg(Global::operationType)));
    ui->select_lens_frame_type_btn->setPixmap(QPixmap(FRAME_TYPE_PATH + QString("/%1.png").arg(Global::frameType)));
    ui->select_front_safety_bevel_btn->setPixmap(QPixmap(FRONT_SAFTY_BEVEL_PATH + QString("/%2.png").arg(DATA_3D->frontSafetyBevelType)));
    ui->select_back_safety_bevel_btn->setPixmap(QPixmap(REAR_SAFTY_BEVEL_PATH + QString("/%2.png").arg(DATA_3D->rearSafetyBevelType)));

    lens2DEditor->initData(vcaText, ShowMode::FrameEditMode); //Shapeデータのインスタンスを生成する
    ui->main_area->setCurrentWidget(lens2DEditor);
    // DBボタン表示する
    ui->db_btn->show();
//  currentWedget = "lens2DEditor";
    returnWeget = ui->main_area->currentWidget();
    lens3DEditor->initStatus();
    //SetStartButtonAttribute(false); //JOBを選択したらスタートボタンは無効にする
    //DATA_3D->initCurveData(); //3D描画データの初期化

    //ヤゲン位置のデフォルト設定（3D表示しなくても設定するようにここでも実行する）
    bevelSettingDefault(); //引っ越し 20260729
    ////メカにShapeデータを送信する
//  ShapeDataSend();    ///削除
    //マテリアルデータはなかったことにする（仮）
    Global::MaterialTraceFlg = false;
    //厚みデータはなかったことにする（仮）
    Global::ThicknessTraceFlg = false;
}

///
/// \brief JOBを選択したらこれがコールされる
/// \param payload
///
void MainWindow::onReceivedJobFromJobTable(const QVariantMap &payload)
{
    // Check if payload is valid and contains expected keys
    if (payload.contains("type") && payload["type"].toString() == "process_job" && payload.contains("job_number")) {
        ui->job_number_input->setText(payload["job_number"].toString()); // Simulate setting text in UI
        onSelectedJob();
    }
}

///
/// \brief VCA通信が成功すると"VCA-Data"配下にファイルを作成する。
///        ファイルは削除されないのでファイルは増える一方なので要検討
/// \param data
///
void MainWindow::saveOMAFile(const QByteArray &data)
{
    QString text = QString::fromUtf8(data);
    QString jobNumber;
    // Use regex to find JOB=...
    QRegularExpression regex(R"(JOB=([0-9]+))");
    QRegularExpressionMatch match = regex.match(text);
    if (match.hasMatch()) {
        jobNumber = match.captured(1);
        qDebug() << "Found JOB number:" << jobNumber;
        // You can use jobNumber as needed here
    } else {
        qDebug() << "No JOB number!";
        jobNumber = "000000";   //JOB番号がないとき暫定で"000000"にする
    }

    QFile file(QCoreApplication::applicationDirPath() + "/VCA-Data/" + jobNumber.append(".oma"));
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&file);
        out << data;
        file.close();
    }
}

///
/// \brief FolderMonitorWorker::run() がVCAフォルダを常に監視していて新しいVCAファイルが見つかればDB\jobs.jsonに追加する仕様
/// \param filePath
///
void MainWindow::onNewVcaFileFound(const QString &filePath)
{
    qDebug() << "New file detected: " << filePath;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "Failed to open file!";
        return;
    }

    QTextStream in(&file);
    QString data = in.readAll();
    file.close();

    // Extract job number using regex
    //  QRegularExpression regex(R"(JOB=\"(.*?)\")");
    QRegularExpression regex(R"(JOB=([0-9]+))");  //半角数字が1回以上連続して出現する ashida
    QRegularExpressionMatch match = regex.match(data);
    QString jobNumber = "000000";  //JOB番号がないとき"000000"に暫定する
    if (match.hasMatch()) {
        jobNumber = match.captured(1);
    }
    else{
        qWarning() << "No job number found!";
        //return;
    }
    // Create record
    QJsonObject record;
    record["job_number"] = jobNumber;
    record["data"] = data;
    record["trace"] = "";
    record["frame_type"] = "";
    record["operation_type"] = "";
    record["status"] = "New";
    record["time"] = QDateTime::currentDateTime().toString("dd MMM hh:mm AP");

    // Add record to database
    if (ui->main_area->currentWidget() == jobsTableWidget) {
        jobsTableWidget->addJob(record);
    } else {
        JOB_DB->addRecord(record);
    }
    curJobNumber = jobNumber;

//  if (!firstPocessingNewJob) {
    //常にダイアログを表示するようにした
    if (true){
        // QMessageBox::StandardButton reply = QMessageBox::question(this, "New tracer data",
        //     QString("New traced data just arrived. Would you like to show it on job screen?"), QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        // if (reply == QMessageBox::Yes) {
        //     ui->job_number_input->setEnabled(true);
        // }
       //上はよくわかないのでシンプルにした
        QMessageBox::information(this, "New tracer data",QString("New traced data just arrived. Job[") + jobNumber + "]");
    }
}

// Inspect the door's status from sensor on RPI via GPIO pin 17
void MainWindow::inspectDoor()
{
#ifndef Q_OS_WIN
    QFile rpiCheck("/sys/firmware/devicetree/base/model");
    bool isRaspberryPi = rpiCheck.exists() && rpiCheck.open(QIODevice::ReadOnly) && rpiCheck.readAll().contains("Raspberry");
    if (isRaspberryPi) {
        // Initialize wiringPi with BCM GPIO numbering
        if (wiringPiSetupGpio() == -1) {
            qDebug() << "Failed to initialize wiringPi";
        } else {
            int pin = 17; // Set GPIO pin 17 as input
            pinMode(pin, INPUT);
            connect(&inspectDoorStatusTimer, &QTimer::timeout, this, [=]() {
                bool opened = (digitalRead(pin) == 1);
                if (Global::doorOpened != opened) {
                    Global::doorOpened = opened;
                    qDebug() << (opened ? "Door was opened" : "Door was closed");
                }
            });
            inspectDoorStatusTimer.start(500);
        }
    } else {
        qDebug() << "Not running on a Raspberry Pi. GPIO functionality disabled.";
    }
#else
    Global::doorOpened = false; // true: Opened, false: Closed
#endif
}

void MainWindow::restartApp()
{
    // Restart the application
    QProcess::startDetached(QApplication::applicationFilePath(), QStringList());
    QApplication::quit();
}


///
/// \brief ヤゲンのデフォルト設定 20260722
///
void MainWindow::bevelSettingDefault(const QString &rowOverride)
{
    qDebug() << "<<<<<<<bevelSettingDefault(" << rowOverride << ")" << ">>>>>>>>>";
    //パラメータ名のリスト  [frame_type][dioptreG][0-3 or 4]からタグ名を取り出す
    QList<QList<QList<QString>>> autoBevelSettingList = {
        {//プラ
            {"pl_plus_0_cmb", "pl_plus_0_bevelPosition", "pl_plus_0_maxPosition", "pl_plus_0_centerBevel", ""},     //度数が 0 ～ 5
            {"pl_plus_5_cmb", "pl_plus_5_bevelPosition", "pl_plus_5_maxPosition", "pl_plus_5_centerBevel", ""},     //度数が 5以上
            {"pl_minus_0_cmb", "pl_minus_0_bevelPosition", "pl_minus_0_maxPosition", "pl_minus_0_centerBevel", ""}, //度数が 0 ～ -5
            {"pl_minus_5_cmb", "pl_minus_5_bevelPosition", "pl_minus_5_maxPosition", "pl_minus_5_centerBevel", ""}  //度数が -5未満
        },
        { //メタル
            {"m_plus_0_cmb", "m_plus_0_bevelPosition", "m_plus_0_maxPosition", "m_plus_0_centerBevel", ""},
            {"m_plus_5_cmb", "m_plus_5_bevelPosition", "m_plus_5_maxPosition", "m_plus_5_centerBevel", ""},
            {"m_minus_0_cmb", "m_minus_0_bevelPosition", "m_minus_0_maxPosition", "m_minus_0_centerBevel", ""},
            {"m_minus_5_cmb", "m_minus_5_bevelPosition", "m_minus_5_maxPosition", "m_minus_5_centerBevel", ""}
        },
        {//溝
         {"groove_plus_0_cmb", "groove_plus_0_bevelPosition", "groove_plus_0_maxPosition", "groove_plus_0_centerBevelThinest", "groove_plus_0_centerGrooveAll"},
         {"groove_plus_5_cmb", "groove_plus_5_bevelPosition", "groove_plus_5_maxPosition", "groove_plus_5_centerBevelThinest", "groove_plus_5_centerGrooveAll"},
         {"groove_minus_0_cmb", "groove_minus_0_bevelPosition", "groove_minus_0_maxPosition", "groove_minus_0_centerBevelThinest", "groove_minus_0_centerGrooveAll"},
         {"groove_minus_5_cmb", "groove_minus_5_bevelPosition", "groove_minus_5_maxPosition", "groove_minus_5_centerBevelThinest", "groove_minus_5_centerGrooveAll"},
         }
    };

    //最初、ヤゲンカーブはデフォルト設定に従う
    double dioptre = DATA_3D->sphericDioptre; //度数 ★ここではまだ度数が決まっていない? ★
    QStringList ratioList;
    double ratioF = 0;  //F比率 (A)
    double ratioR = 0;  //R比率 (A)
    double distance_at_thinnest = 0;    //コバが一番薄い場所の前エッジからの場所（ここにヤゲンを立てる） (B)
    double maxDistance_at_thickest = 0; //コバが一番厚い場所の前エッジからの距離の最大値（これ以上大きな位置にヤゲンを形成してはいけない） (C)
    double minDistance_at_thinnest = 0; //一番薄いコバの厚さがこの値以下になったらヤゲンはコバの中心に形成すること (D)
    double centerG = 0; //コバ厚の全体平均がこの値以下ならば、溝はコバの中心に形成すること (E)
    bool ok = false;
    int frameT = -1;
    int dioptreG = -1;
    QString operation_type = Global::operationType;
    QString frame_type = Global::frameType;
    qDebug() << "\t++++ operationType" << operation_type << "frameType" << frame_type << "dioptre" << dioptre;

    //★"Manual"は実際はありません★
    if(operation_type == "Manual") {
        // //ヤゲンカーブの初期値は、前カーブと同じにする
        // DATA_3D->bevelCurve = DATA_3D->frontCurve;
        return;
    }
    //"Auto"と"Semi"の時、デフォルト設定に従う= 常時実行する

    //プラの時
    if (frame_type == "Bevel-PLA") {
        frameT = 0;
    }
    //メタルの時
    else if (frame_type == "Bevel-Metal") {
        frameT = 1;
    }
    //溝の時
    else if (frame_type == "Groove") {
        frameT = 2;
    }
    //平の時
    else if (frame_type == "Flat") {
        frameT = -1; //対象外
    }
    //度数が 0 ～ 5
    if(dioptre >= 0.0  && dioptre <= 5.0){
        dioptreG = 0;
    }
    //度数が 5
    else if(dioptre > 5.0){
        dioptreG = 1;
    }
    //度数が 0 ～ -5
    else if(dioptre < 0.0  && dioptre >= -5.0){
        dioptreG = 2;
    }
    //度数が -5
    else if(dioptre < -5.0){
        dioptreG = 3;
    }

    if(!rowOverride.isEmpty()){
        if     (rowOverride.startsWith("pl_"))     { frameT = 0; frame_type = "Bevel-PLA"; }
        else if(rowOverride.startsWith("m_"))      { frameT = 1; frame_type = "Bevel-Metal"; }
        else if(rowOverride.startsWith("groove_")) { frameT = 2; frame_type = "Groove"; }
        if     (rowOverride.contains("_plus_0"))  dioptreG = 0;
        else if(rowOverride.contains("_plus_5"))  dioptreG = 1;
        else if(rowOverride.contains("_minus_0")) dioptreG = 2;
        else if(rowOverride.contains("_minus_5")) dioptreG = 3;
        qDebug() << "\t++++ OVERRIDE row:" << rowOverride << "-> frameT" << frameT << "dioptreG" << dioptreG;
    }
    //***上記の条件でヤゲンパラメータを取得する
    if(frameT >= 0 && dioptreG >= 0){
        //比率  ex) "70:30", "100:0"
        ratioList = SETTING_DB->get(autoBevelSettingList[frameT][dioptreG][0]).split(":");
        ratioF = ratioList.at(0).toDouble(&ok) / 100.0;
        ratioR = ratioList.at(1).toDouble(&ok) / 100.0;
        //最薄時の距離位置
        distance_at_thinnest = SETTING_DB->get(autoBevelSettingList[frameT][dioptreG][1]).toDouble(&ok);
        //最厚時の最大制限値
        maxDistance_at_thickest = SETTING_DB->get(autoBevelSettingList[frameT][dioptreG][2]).toDouble(&ok);
        //最薄時の最小値 centerB
        minDistance_at_thinnest = SETTING_DB->get(autoBevelSettingList[frameT][dioptreG][3]).toDouble(&ok);
        //溝のときだけあるやつ
        if(frameT == 2){
            centerG = SETTING_DB->get(autoBevelSettingList[frameT][dioptreG][4]).toDouble(&ok);
        }
    }
    qDebug() << "\t++++ frontCurve" << DATA_3D->frontCurve << "rearCurve" << DATA_3D->rearCurve;
    qDebug() << "\t++++ ratioF" << ratioF << "ratioR" << ratioR << "bevelP"
             << distance_at_thinnest << "maxP" << maxDistance_at_thickest << "minDistance_at_thinnest" << minDistance_at_thinnest << "centerG" << centerG;

    //ヤゲンカーブを計算する 別紙エクセル参照 (A)
    if(DATA_3D->frontCurve != 0.0 || DATA_3D->rearCurve != 0.0){
        double A = DATA_3D->rearCurve - DATA_3D->frontCurve ;
        double B = A * ratioF;
        DATA_3D->bevelCurve = DATA_3D->frontCurve + B;
        qDebug() << "\t++++ <<<bevelCurve>>>" << DATA_3D->bevelCurve;
    }
    else {
        // 0カーブ
        DATA_3D->bevelCurve = 0.0;
        qDebug() << "\t++++ bevelCurve=ZERO";
    }

    // /* //場所を変更しました
    // //====データを変更して 端面テーブル、描画に反映する=====
    // //描画用レンズパラメータのグローバル変数を更新します ★下記２つのパラメータで実際はレンズ描画されている★
    // DATA_3D->bevelPosEdge = distance_at_thinnest; //コバが最薄のときの前からのヤゲンの距離(mm)
    // DATA_3D->bevelCurveRatio = ratioF;  //前からの比率(%)（描画するときに100倍しているので0.0-1.0
    // //3D画像の更新
    // DATA_3D->modifyLensData(); //ここで初めて frameZ[] が生成される
    // //下記の２つをこの中に入れた
    // //とりあえずやってみよう 20260724 ★lensFrameZ[]は使わない★
    // DATA_3D->updateDataL3D(DATA_2D->getModifiedPoints(Global::lensSide), DATA_2D->lensFrameZ);
    // // TODO:下記実行すると例外が発生するかも？  20260723 20260724
    // lens3DEditor->update3DView(); //３Dデータの再描画
    // */

#if true
    // これがないと厚み実測フラグONのとき、frontZ,rearZ が厚み実測にならないので必要
    DATA_3D->modifyLensData();
#endif
    //コバの最薄,最厚の値とそのポイントを調べる・
    int edgeMin = 30000;    //最小コバ厚um
    int edgeMinP = 0;       //・・・の場所
    int edgeMax = 0;        //最大コバ厚um
    int edgeMaxP = 0;       //・・・の場所
    int thiTotal = 0;       //コバ厚平均計算用
    int thiAve;             //コバ厚平均
    for (int i = 0; i < DATA_LEN; i += 1) {
        int fz, rz, thi;
        fz = DATA_3D->frontZ[i];
        rz = DATA_3D->rearZ[i];
        thi = rz - fz;
        if(edgeMin > thi) {
            edgeMin = thi;
            edgeMinP = i;
        }
        if(edgeMax < thi) {
            edgeMax = thi;
            edgeMaxP = i;
        }
        thiTotal += thi;
    }
    thiAve = thiTotal / DATA_LEN; //コバ厚の平均
    if(thiAve == 0) {
        // frontZ,rearZがカラのときは何もしない
        qDebug() << "xxxx No data frontZ, rearZ xxxx";
        return;
    }
    //デバッグ表示
    qDebug() << "\t++++ Min Thickness(um):" << edgeMin << edgeMinP << "\n"
             << "\t++++ Max Thickness(um):" << edgeMax << edgeMaxP << "\n"
             << "\t++++ Average Thickness(um):" << thiAve << "\n";
    Global::MaxEdgeThickness = edgeMax; //最大コバ厚をグローバル変数にセット

    //コバ最薄の場所の前エッジから"bevelP"(mm)の場所にヤゲンを形成する (B)
    //DATA_3D->bevelZ[]を新設した ツールパス作成で使う
    int frontHeight_at_edgeMin = DATA_3D->frontZ[edgeMinP]; //最小コバ厚の場所のレンズ頂点から前エッジまでの高さ(um)
    int frameHeight_at_edgeMin = DATA_3D->frameZ[edgeMinP]; //最小コバ厚の場所のフレームの高さ(um) ☆ゼロオフセット値☆ ★★★ほぼゼロと見てよい★★★
    int bevelOffset = frontHeight_at_edgeMin + (int)(distance_at_thinnest * 1000.0) - frameHeight_at_edgeMin; //Z差分(um)
    // bevelZ をレンズ頂点からの距離に補正する
    for (int i = 0; i < DATA_LEN; ++i) {
        //                        frameZ       +  レンズ頂点からの距離
        DATA_3D->bevelZ[i] = DATA_3D->frameZ[i] + bevelOffset;
    }

    //コバが一番厚い場所の前エッジからの距離の最大値 (C)
     double maxDistance_at_thickestNow = (double)DATA_3D->bevelZ[edgeMaxP] / 1000.0 -
                                         (double)DATA_3D->frontZ[edgeMaxP] / 1000.0 ;
     qDebug() << "\t++++ bevelZ[edgeMaxP]:" << DATA_3D->bevelZ[edgeMaxP] << "\n"
              << "\t++++ DATA_3D->frontZ[edgeMaxP]:" << DATA_3D->frontZ[edgeMaxP] << "\n"
              << "\t++++ maxDistance_at_thickestNow:" << maxDistance_at_thickestNow << "\n";
    //制限値を超えているかチェック
     if(maxDistance_at_thickest < maxDistance_at_thickestNow){
        qDebug() << "\t++++ Limit over of Parameter (C)!!!!\n";
        // SETTING_DB->set(autoBevelSettingList[frameT][dioptreG][2], STRF1(maxDistance_at_thickestNow));
        // settingWidget->mySetTextWedget(autoBevelSettingList[frameT][dioptreG][2],STRF1(maxDistance_at_thickestNow));
        // toast("Limit over of Parameter (C)", this);
        //return; //あってもなくてもオーケーみたい
    }

    //一番薄いコバの厚さがこの値(minDistance_at_thinnest)以下になったらヤゲンはコバの中心に形成すること (D)
    if(minDistance_at_thinnest > (double)edgeMin / 1000.0 ||
    //または、溝の時に、コバ厚の全体平均が(centerG)以下ならば溝はコバの中心に形成すること (E)
      (frame_type == "Groove" && (centerG > (double)thiAve / 1000.0)))
    {
        // //ヤゲンを最薄コバの中心にセット
        // int bevelDistance = edgeMin / 2;  //最薄の厚さ / 2で求まる
        // DATA_3D->bevelPosEdge = (double)bevelDistance / 1000.0; //コバが最薄のときの前からのヤゲンの距離(mm)
        // //ヤゲンカーブは、前カーブと後カーブの中心にする
        // double bevel_curve = (DATA_3D->rearCurve + DATA_3D->frontCurve) / 2.0;
        //コバの中心にヤゲンを描くスイッチ bevelCurve = (-1)
        DATA_3D->bevelCurve = -1.0;
        qDebug() << "+/+/+/+/ bevelCurve:" << DATA_3D->bevelCurve;
        toast("Limit over of Parameter (D) or (E)", this);
    }
    //そうでないなら設定値に従う
    else
    {
        //描画用レンズパラメータのグローバル変数を更新します ★下記２つのパラメータで実際はレンズ描画されている ☆でもない☆ ★
        DATA_3D->bevelPosEdge = distance_at_thinnest; //コバが最薄のときの前エッジからのヤゲンの距離(mm)
        DATA_3D->bevelCurveRatio = ratioF;  //前からの比率(%)（描画するときに100倍しているので0.0-1.0
    }

    //★★★bevelCurve(ヤゲンカーブ)は現実マイナスにならない前提とし、マイナスの場合は コバの中心にヤゲンを立てる ★★★ 20260729
    if(DATA_3D->bevelCurve >= 0.0) {
        //ヤゲンカーブが有効ならヤゲンカーブに従ってframeZを生成する
        DATA_3D->calcLensHeight(DATA_3D->bevelCurve, DATA_LEN, DATA_3D->shapeR, DATA_3D->frameZ, true);
    }
    else { // DATA_3D->bevelCurve = マイナス
        //ヤゲンカーブが無効ならframeZはコバの中心にする
        int *zTmp = new int[TPATH_LEN];
        //int minZ = 8000;
        for (int i = 0; i < TPATH_LEN; i++) {
            int fh, rh;
            //前面の高さ
            fh = DATA_3D->frontZ[i];
            //後面の高さ
            rh = DATA_3D->rearZ[i];   //この値は中心厚みがすでに加算されている
            zTmp[i] = (fh + rh) / 2;  //真ん中狙は1/2
            //最小高さを探す
            //if(minZ > zTmp[i]) minZ = zTmp[i];
        }
        for (int i = 0; i < TPATH_LEN; i++) {
        //  DATA_3D->frameZ[i] = zTmp[i] - minZ;
        DATA_3D->frameZ[i] = zTmp[i]; //中心部厚みを含めた高さにする
        DATA_3D->bevelZ[i] = zTmp[i]; //・・・なのでそのままツールパスに使える
        }
    }
    //セッティングWidget表示のアップデート
    //settingWidget->updateLensData(); // 消しても問題無いみたい

    //====端面テーブル、描画に反映する====
    //下記がないとヤゲンの位置がおかしい
    lens3DEditor->update3DView(); //３Dデータの再描画
    //下記で modifyLensData がコールされる
    if(!rowOverride.isEmpty()){
        //編集中の行の種別（ヤゲン/溝）でプレビューする
        lens3DEditor->updateBevelType(frame_type);
    }
    else{
        lens3DEditor->updateBevelType(JOB_DB->getFieldValue(ui->job_number_input->text(), "frame_type"));
    }
    //===========================

    //-----デバッグ用----------------------------//
    qDebug() << "\t++++ bevelCurveRatio:" << DATA_3D->bevelCurveRatio * 100.0
             << " bevelCurve:" << DATA_3D->bevelCurve
             << " bevelPosEdge(mm):" <<  DATA_3D->bevelPosEdge
             << "++++";
    QFile fileW("ShapeFrontRearBevel.csv");
    // ファイル書き込みモードで開く (既存の内容は消える)
    if (fileW.open(QIODevice::WriteOnly | QIODevice::Text)) {
         QTextStream out(&fileW);
         out << "No,Shape,Front,Rear,frameZ,Bevel\n" ;
         for (int i = 0; i < DATA_LEN; i += 1) {
             out << i
                << ',' << DATA_3D->shapeR[i] / 10.0
                << ',' << DATA_3D->frontZ[i]
                << ',' << DATA_3D->rearZ[i]
                << ',' << DATA_3D->frameZ[i] //最小値=0。 ただしbevelCurveがマイナスなら中心部厚みを含めた高さ
                << ',' << DATA_3D->bevelZ[i] //高さを調整したあと （bevelCurveがマイナスなら frameZ と同じになる）
                << "\n";
         }
    }
    else{
        qDebug() << "\nCan not Open File\n";
    }
     fileW.close();
     //----ここまで-------------------------------//
}
