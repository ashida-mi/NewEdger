#ifndef TOOL_H
#define TOOL_H

#include "ui_tool.h"
#include "ui_detail.h"

class NumpadPopup;

class ToolView : public QWidget
{
    Q_OBJECT
public:
    explicit ToolView(QWidget *parent = nullptr);

private:
    void loadToolsData();
    void setBarClassName(QProgressBar*, int);

    void openDetails(const QString&);
    void updateDetails(Ui::Detail*, const QString&);
    void openProperties(Ui::Detail*, const QString&);

    void sendProperties(const QString&);

    //テーブルの行をクリックしたら詳細設定できるように仕掛け中・・・
    //void onToolChanged(QTableWidgetItem *item);

private:
    void showNumpad(NumpadPopup*);
    void updateDetailsUiVisible(Ui::Detail*, const QString&, bool);

private:
    Ui::Tool* ui;

    QJsonArray data;
signals:
    void onReturnBtnPressed();
};

#endif // TOOL_H
