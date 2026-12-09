#ifndef SETTINGDB_H
#define SETTINGDB_H

#include <QJsonArray>
#include "../global.h"

#define SETTING_DB SettingDB::instance()

class SettingDB
{
    SettingDB();
public:
    static SettingDB* instance();

    void applyDefaults();

    QJsonArray getRecords();

    QString get(const QString&);
    void set(const QString&, const QString&);

    ShowHeightType defaultHeightType();
    QString defaultFrameType();
    QString defaultOperationType();
    double defaultScaleSize();

public:
    QStringList heightTypes;
    QStringList centerModes;
    QStringList frameTypes;
    QStringList operationModes;
    QStringList doorSafetyModes;

private:
    QStringList headers;
    QJsonArray data;
    QString filePath;

};

#endif // SETTINGDB_H
