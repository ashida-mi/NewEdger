#include <QCoreApplication>

#include "settingdb.h"
#include "jsonfilehandler.h"
//#include "mecha_action.h"

SettingDB::SettingDB() {
    filePath = QCoreApplication::applicationDirPath() + "/db/settings.json";
    headers << "";
    data = JSON_FILE->readFile(filePath, "records", headers);

    heightTypes = QStringList({"Fitting Height", "PD Height", "EP Height"});
    centerModes = QStringList({"Optical Center", "Frame Center"});
    frameTypes = QStringList({"Bevel-Metal", "Bevel-PLA", "Flat", "Groove"});
    operationModes = QStringList({"Auto", "Semi", "Manual"});
    doorSafetyModes = QStringList({"Stop Processing", "Continue Processing"});
}

void SettingDB::applyDefaults()
{
    Global::operationType = defaultOperationType();
    Global::isFrameCenterMode = (SETTING_DB->get("eye_point_height_cmb") == centerModes[1]);
    Global::showHeightType = defaultHeightType();
    Global::frameType = defaultFrameType();
}

ShowHeightType SettingDB::defaultHeightType()
{
    QString value = SETTING_DB->get("eye_point_height_cmb");
    return value == heightTypes[0] ? ShowFTHeight : (value == heightTypes[1] ? ShowPDHeight : ShowEPHeight);
}

QString SettingDB::defaultFrameType()
{
    return SETTING_DB->get("frame_type_cmb");
}

QString SettingDB::defaultOperationType()
{
    return SETTING_DB->get("operation_mode_cmb");
}

double SettingDB::defaultScaleSize()
{
    double value = SETTING_DB->get("frame_scale_size_value").toDouble();
    //qDebug() << "defaultScaleSize()=" << value;
    return value;
}

SettingDB* SettingDB::instance()
{
    static SettingDB instance;
    return &instance;
}

QJsonArray SettingDB::getRecords()
{
    return data;
}

QString SettingDB::get(const QString& key)
{
    return data[0].toObject()[key].toString();
}

void SettingDB::set(const QString& key, const QString& value) {
    QString realKey = key;
    if (realKey.contains("_sub"))
        realKey.remove("_sub");
    QJsonObject record = data[0].toObject();
    record[realKey] = value;
    data[0] = record;
    JSON_FILE->writeFile(filePath, "records", data, headers);
}


