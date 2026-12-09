#include <QRandomGenerator>
#include <QJsonObject>
#include <QMessageBox>

#include "addnewjobdlg.h"
#include "ui_addnewjobdlg.h"
#include "jobtable.h"

AddNewJobDlg::AddNewJobDlg(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::AddNewJobDlg)
{
    setWindowFlags(Qt::FramelessWindowHint);
    ui->setupUi(this);
}

AddNewJobDlg::~AddNewJobDlg()
{
    delete ui;
}

void AddNewJobDlg::on_btn_add_clicked()
{
    QString jobNumber = ui->edit_job_number->text().trimmed();
    if (jobNumber == "") {
        QMessageBox::information(this, "Notice", "Please input the valid job number.");
        return;
    }

    QString data = ui->edit_vca_data->toPlainText().trimmed();
    if (data == "" || !data.startsWith("REQ=")) {
        QMessageBox::information(this, "Notice", "Please input the valid VCA data.");
        return;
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

    JobTable* jobTable = (JobTable*)parent();
    jobTable->addJob(record);
    close();
}

void AddNewJobDlg::on_btn_trace_clicked()
{

}

void AddNewJobDlg::on_btn_cancel_clicked()
{
    close();
}



