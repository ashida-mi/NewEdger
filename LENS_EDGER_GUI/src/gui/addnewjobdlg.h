#ifndef ADDNEWJOBDLG_H
#define ADDNEWJOBDLG_H

#include <QDialog>

namespace Ui {
class AddNewJobDlg;
}

class AddNewJobDlg : public QDialog
{
    Q_OBJECT

public:
    explicit AddNewJobDlg(QWidget *parent = nullptr);
    ~AddNewJobDlg();

private slots:
    void on_btn_add_clicked();

    void on_btn_cancel_clicked();

    void on_btn_trace_clicked();

private:
    Ui::AddNewJobDlg *ui;
};

#endif // ADDNEWJOBDLG_H
