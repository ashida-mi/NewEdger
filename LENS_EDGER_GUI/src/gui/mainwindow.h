#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QtSerialPort/QSerialPort>
#include "ui_mainform.h" // Equivalent to from ui.ui_main import Ui_Form as Ui_MainWindow
#include "loadingscreen.h"
#include "pixmapdropdown.h"

#include "lenseditor.h"
#include "lenseditor3d.h"

#include "keyboard.h"
#include "jobtable.h"
#include "../utils/jobdb.h"
#include "../mecha/mecha.h"
#include "../utils/utoolpath.h"   //20260105

class FolderMonitorWorker;
class MCUCommandHandler;
class MCUWorker;
class VCATracerDataHandler;
class ToolView;
class SettingWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private:
    void AskWhetherToInitialize();
    void updateExecutionUI();
    // Integration with mecha
    void executeStart();
    void executeClamp();
    void executePause();
    void executeStop();
    void cancelWaitingChuck();
    void processSizeNotEnough();
    void handleError();
    bool isTpathSendComlpeted(); //ツールパス１回目送信完了
//  bool isSizeNotEnough();
    bool isShaveMonitorTriggered();
    // Integration with door
    void inspectDoor();
    void restartApp();
    static void logHandler(QtMsgType type, const QMessageLogContext &context, const QString &msg); //stataicにしないとあかん

public:
    //nomecha   void onMechaStatusChanged(mecha_status_change changed_status);
    void commandSendMainWindow(QString str);
    void loadSavedParameters();
    bool toolPathMake();    //ツールパス作成
    bool toolPathSend(); //ツールパスをメカに送信
//  bool toolPathSelect();    //ツールパス選択のメイン（旧）
    void SetStartButtonAttribute(bool att);
    QTimer *TimerCommandResponce;
    void onCheckThickBased_m(bool);
    void bevelSettingDefault(const QString &rowOverride = QString());

public slots:
    void showJobTable();
    void showDropdown(QWidget *obj);
    void saveOMAFile(const QByteArray &data);
    void onCurrentWedget(); //20260305
    void onReceivedJobFromJobTable(const QVariantMap &payload);
    void onTextInputReceived(const QString &text);
    void onSelectedJob();
    void onShapeEditPressed();
    void onFrameEditPressed();
    void onOptionSelected(const Option &);
    void onJobSelected(const QString &jobNumber);
    void onNewVcaFileFound(const QString &filePath);
    void materialSizeCheckAndDialog(bool mode);
    void materialDataGetSlot();

signals:
    void bevelTypeUpdated(const QString &);
    void safetyBevelTypeUpdated(const int, const QString&);
    void polishTypeUpdated();
    void operationTypeChanged();
    void softTypeChanged();
    void startWorker(QString port, int boudrate);
    void materialSizeCheckSignal();
    void materialDataGet();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

public:
    Ui::MainForm *ui;

    Keyboard *keyboardWidget = nullptr;
    ToolView *toolViewWidget;
    SettingWidget *settingWidget;

    LensEditor *lens2DEditor = nullptr;
    LensEditor3D *lens3DEditor = nullptr;

    QString jobNum;
    JobDB *jobDb = nullptr;
    JobTable *jobsTableWidget = nullptr;

    //フォルダー監視
    FolderMonitorWorker *folderMonitor = nullptr;

    bool firstPocessingNewJob = false;
    QString curJobNumber = "";

    //メカ通信
    MCUCommandHandler *mcuHandler = nullptr;
    MCUWorker *mcuWorker = nullptr;

    //トレーサー通信
    VCATracerDataHandler *vcaHandler = nullptr;

    QTimer inspectDoorStatusTimer;
    bool isWaitingChuckCatched = false; //チャック閉待ちしているとき:true、じゃないとき:false

   // shave_error prevShaveError = ShaveError_Normal;

    toolPath *toolPathInstance = nullptr;   //20260113

//  QString currentWedget;  //20260305
    QWidget *returnWeget;  //20260305
};

#endif // MAINWINDOW_H
