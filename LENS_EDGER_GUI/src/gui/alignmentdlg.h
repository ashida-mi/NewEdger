#ifndef ALIGNMENTDLG_H
#define ALIGNMENTDLG_H

#include <QDialog>

namespace Ui {
class AlignmentDlg;
}

class AlignmentDlg : public QDialog
{
    Q_OBJECT

public:
    explicit AlignmentDlg(const QString& objName, QWidget *parent = nullptr);
    ~AlignmentDlg();

private slots:
    void on_btn_cancel_clicked();

    void on_btn_ok_clicked();

private:
    void execAlignment();

private:
    Ui::AlignmentDlg *ui;

    QString actionType;
    bool isChuckCatching = false;
    bool isAlignmentEnd = false;
};

#endif // ALIGNMENTDLG_H
