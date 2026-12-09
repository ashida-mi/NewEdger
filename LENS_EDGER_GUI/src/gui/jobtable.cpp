#include "jobtable.h"
#include "ui_table.h"

#include <QFont>
#include <QHeaderView>
#include <QTableWidgetItem>
#include <QIcon>

#include "lens2dviewer.h"
#include "addnewjobdlg.h"
#include "../utils/lensdatahandler.h"
#include "../utils/jobdb.h"

#define ROW_HEIGHT 50

JobTable::JobTable(QWidget *parent)
    : QWidget(parent), ui(new Ui::Table)
{
    ui->setupUi(this);

    QFont font;
    font.setPointSize(10);
    ui->jobs_table->setFont(font);
    ui->jobs_table->setFocusPolicy(Qt::NoFocus);

    QHeaderView *header = ui->jobs_table->horizontalHeader();
    header->setSectionResizeMode(QHeaderView::Stretch);
    header->setFixedHeight(ROW_HEIGHT);

    loadData();
    connect(ui->jobs_table, &QTableWidget::cellPressed, this, &JobTable::onCellPressed);

    ui->btn_add_new_job->hide(); //JOB追加ボタンは使っていないので非表示
    ui->label_3->hide(); //これも非表示
    ui->label_4->hide(); //これも非表示
}

JobTable::~JobTable()
{
    delete ui;
}


///
/// \brief  起動時とDBボタンを押すとここが実行される
///
void JobTable::loadData()
{
    QJsonArray data = JOB_DB->records(); // Get all records
    QStringList recordKeys = {"job_number", "trace", "frame_type", "status", "time"};
   // QStringList recordKeys = {"job_number", "trace", "frame_type", "operation_type", "status", "time"};
    ui->jobs_table->setRowCount(0);

    //JOBの数だけ実行
    for (int rowIdx = 0; rowIdx < data.size(); ++rowIdx) {
        //１行追加
        ui->jobs_table->insertRow(rowIdx);
        // "No." の列を自動生成 1,2,3...
        QTableWidgetItem *noItem = new QTableWidgetItem(STR(rowIdx + 1));
        noItem->setTextAlignment(Qt::AlignCenter);
        ui->jobs_table->setItem(rowIdx, 0, noItem);
        // Shape形状描画
        QJsonObject record = data[rowIdx].toObject();
        // Fill table with record data
        for (int keyIdx = 0; keyIdx < recordKeys.size(); ++keyIdx) {
            QString value = record.value(recordKeys[keyIdx]).toString();
            //テーブルをレコードデータでうめる
            if (recordKeys[keyIdx] == "frame_type") {
                //フレームタイプ(Mode) "Bevel-Metal"など
                QLabel *lblFrameType = new QLabel();
                if (!value.isEmpty()) {
                    lblFrameType->setPixmap(QPixmap(QString(":/images/Frame Types/%1.png").arg(value)).scaled(ROW_HEIGHT - 15, ROW_HEIGHT - 15, Qt::KeepAspectRatioByExpanding));
                }
                lblFrameType->setAlignment(Qt::AlignHCenter);
                lblFrameType->setAttribute(Qt::WA_TranslucentBackground);
                ui->jobs_table->setCellWidget(rowIdx, keyIdx + 1, lblFrameType);
#if true
            } else  if (recordKeys[keyIdx] == "job_number" ||   //Job Number
                        recordKeys[keyIdx] == "status" ||       //ステータス (Status)
                        recordKeys[keyIdx] == "time"){          //時刻(Time)
                QTableWidgetItem *item = new QTableWidgetItem(value);
                item->setTextAlignment(Qt::AlignCenter);
                item->setFlags(Qt::ItemIsEnabled);
                ui->jobs_table->setItem(rowIdx, keyIdx + 1, item);
#else
            } else  if (recordKeys[keyIdx] == "job_number") {
                //Job Number
                QTableWidgetItem *item = new QTableWidgetItem(value);
                item->setTextAlignment(Qt::AlignCenter);
                item->setFlags(Qt::ItemIsEnabled);
                ui->jobs_table->setItem(rowIdx, keyIdx + 1, item);
            } else if (recordKeys[keyIdx] == "status") {
                //ステータス (Status)
                QTableWidgetItem *item = new QTableWidgetItem(value);
                item->setTextAlignment(Qt::AlignCenter);
                item->setFlags(Qt::ItemIsEnabled);
                ui->jobs_table->setItem(rowIdx, keyIdx + 1, item);
            } else if (recordKeys[keyIdx] == "time") {
                //時刻(Time)
                QTableWidgetItem *item = new QTableWidgetItem(value);
                item->setTextAlignment(Qt::AlignCenter);
                item->setFlags(Qt::ItemIsEnabled);
                ui->jobs_table->setItem(rowIdx, keyIdx + 1, item);
#endif
            }
            ui->jobs_table->setRowHeight(rowIdx, ROW_HEIGHT);
        }

        // Draw lens preview in trace
        LensDataHandler::loadNewData(record["data"].toString()); //"Shapeデータの数だけ実行する"
        Lens2DViewer lensPreview;
        QLabel *label = new QLabel();
        label->setPixmap(lensPreview.getPreview());
        label->setAttribute(Qt::WA_TranslucentBackground);
        label->setScaledContents(true);
        ui->jobs_table->setCellWidget(rowIdx, 2, label);

        // 消去ボタン(Action)
        QPushButton *deleteButton = new QPushButton;
        deleteButton->setIcon(QIcon(":/images/trash.png"));
        deleteButton->setStyleSheet("border: none; background:none");
        connect(deleteButton, &QPushButton::clicked, this, [this, record]() { deleteJob(record["job_number"].toString()); });
        ui->jobs_table->setCellWidget(rowIdx, recordKeys.size() + 1, deleteButton);

        //例外発生するので削除
        // //loadNewData()で生成したインスタンスを削除する （あると選択したJOBと別のゾンビが発生するので）
        // if (LensDataHandler::m_pInstance != nullptr) {
        //     delete LensDataHandler::m_pInstance;
        // }
    }
}

void JobTable::onCellPressed(int row, int column)
{
    if (column != 6) { // not delete button
        processJob(ui->jobs_table->item(row, 1)->text());
    }
}

void JobTable::addJob(const QJsonObject &record)
{
    JOB_DB->addRecord(record);
    loadData();
}

void JobTable::deleteJob(const QString job_number)
{
    QMessageBox::StandardButton reply = QMessageBox::question(this, "Confirm Delete",
          QString("Are you sure you want to delete job %1?").arg(job_number), QMessageBox::Yes | QMessageBox::No, QMessageBox::No);

    if (reply == QMessageBox::Yes) {
        QVariantMap dataMap;
        dataMap.insert("type", "delete_job");
        dataMap.insert("job_number", job_number);
        emit jobSent(dataMap);
        JOB_DB->deleteRecord(job_number);
        loadData();
    }
}

///
/// \brief JOBが選択されたらこれが呼ばれる
/// \param job_number 呼ばれたJOB番号
///
void JobTable::processJob(const QString job_number)
{
    QVariantMap dataMap;
    dataMap.insert("type", "process_job");
    dataMap.insert("job_number", job_number);
    emit jobSent(dataMap);
}

void JobTable::onAddNewJobClicked()
{
    AddNewJobDlg dlg(this);
    dlg.exec();
}

