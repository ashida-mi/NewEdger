#ifndef SETTINGS_H
#define SETTINGS_H

#include <QSettings>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include "ui_settings.h"
#include "numpadpopup.h"
#include "../mecha/cmif.h"

class SettingWidget : public QWidget, public INumpadContext
{
    Q_OBJECT
public:
    explicit SettingWidget(QWidget *parent = nullptr);


    void updateAdjustSize(double value) override;
    void updateData();
    void updateLensData();
    void sendDefaultData();

    int getRoughCount();                //粗削り回数
    int getRoughIntoTimeEffect();       //粗削り切込み時間
    int getRoughCutTimeEffect();        //粗削り速度係数(A)
    double getRoughCutTimeEffect2();    //粗削り速度係数(B)
    int getRoughCutTimeThreshold();     //粗削り回数の閾値
    int getWaterMode(bool rough, bool lastWheel);   //給水モード bit0:途中の周回 bit1:最後の周回（材質ごと）
    int getWheelPassCount(int wheel);   //仕上げ平/V・鏡面平/V の周回数 0=Auto(仕上げのみ: 今まで通り1か2)
    int getPolishStepUm();              //鏡面 1周ごとに寄せる量(um)
    int getRough1CutAmount();           //粗削1回目の切込み量(mm)
    int getFinishCutTime();            //仕上げ速度(ms)
    void mySetTextWedget(const QString& key, const QString& text);

private:
    void initUi();
    void setLanguage(const QString &language);
    void onChangeDateTime(const QDateTime &dateTime);
    void setVolume(int volume);
    void setBrightness(int brightness);

    void setupDeviceTypeRadios(QWidget* container, QString deviceType, const QString settingKey);
    void applyBevelParamToPreview(const QString& type, const QString& value);

    void applyValue(const QString&, double);
    void applySelection(const QString&, const QString&);

    QString getDefaultValue(const QString& key);

    void saveParameterData(bool init);

    void onSelectChanged(QTableWidgetItem *item);
    void onValueChanged(QTableWidgetItem *item);
    void comparePatameterTable();
signals:
    void onReturnBtnPressed();
    void languageChanged(const QString &language);

protected:
    bool eventFilter(QObject*, QEvent*) override;

private:
    Ui::SettingsWidget* ui;
    QCheckBox* waterCheck[5][4] = {};    //給水 [材質][粗途中, 粗最後, 仕上途中, 仕上最後]
    QComboBox* passCountCombo[4] = {};   //周回数 [仕上げ平, 仕上げV, 鏡面平, 鏡面V]
    QLineEdit* polishStepEdit = nullptr; //鏡面 1周ごとに寄せる量(um)
    static int materialIndex();          //Global::materialType → 0..4
    NumpadPopup *numpadPopup;
    QString curSelectedLabel;

    QString language;
    QString com1DeviceType;
    QString com2DeviceType;
    QString com3DeviceType;

    QSettings *tpSetting;

    int selectParameterHistory[SelectParameterCount];
    float valueParameterHistory[ValueParameterCount];

};

#endif // SETTINGS_H
