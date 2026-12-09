#include <stdexcept>

#include <QFile>
#include <QJsonDocument>

#include "../global.h"
#include "jobdb.h"
#include "jsonfilehandler.h"
#include "settingdb.h"

JobDB *JobDB::instance()
{
    static JobDB instance;
    return &instance;
}

JobDB::JobDB()
{
    //Initialize the JobDB class with a JSON file.
    filePath = QCoreApplication::applicationDirPath() + "/db/jobs.json";
    headers << "no" << "job_number" << "trace" << "frame_type" << "operation_type" << "status" << "time";
    data = JSON_FILE->readFile(filePath, "records", headers);
}
/*
Add a record to the JSON file.
:param record: List of values matching the header columns.
*/
void JobDB::addRecord(const QJsonObject &record)
{
    data.insert(0, record);
    JSON_FILE->writeFile(filePath, "records", data, headers);
}
/*
Delete a record from the JSON file using jobNum.
:param jobNum: Job number of the record to delete.
*/
void JobDB::deleteRecord(const QString &jobNum)
{
    QJsonArray newData;
    for (const QJsonValue &value : data) {
        QJsonObject recordObj = value.toObject();
        if (recordObj.value("job_number").toString() != jobNum) {
            newData.append(recordObj);
        }
    }
    data = newData;
    JSON_FILE->writeFile(filePath, "records", data, headers);
}
/*
Retrieve all records.
:return: List of records as dictionaries.
*/
QJsonArray JobDB::records()
{
    return data;
}

QJsonObject JobDB::getRecordByJobNum(const QString &jobNum)
{
    for (const QJsonValue &value : data) {
        QJsonObject obj = value.toObject();
        if (obj.value("job_number").toString() == jobNum) {
            return obj;
        }
    }
    return QJsonObject();
}

QString JobDB::getFieldValue(const QString &jobNum, QString fieldName)
{
    for (const QJsonValue &value : data) {
        QJsonObject obj = value.toObject();
        if (obj.value("job_number").toString() == jobNum) {
            if (obj[fieldName].toString().length()) {
                return obj[fieldName].toString();
            } else {
                if(fieldName == "frame_type"){
                    return SETTING_DB->defaultFrameType();
                } else if (fieldName == "operation_type") {
                    return SETTING_DB->defaultOperationType();
                }
            }
        }
    }
    return "";
}

void JobDB::updateRecord(const QString &jobNum, QString field, QString value)
{
    for (int i = 0; i < data.size(); i++) {
        QJsonObject obj = data[i].toObject();
        if (obj.value("job_number").toString() == jobNum) {
            obj[field] = value;
            data.replace(i, obj);
            JSON_FILE->writeFile(filePath, "records", data, headers);
            return;
        }
    }
}

void JobDB::clearAll()
{
    // Clear all records in the JSON file.
    data = QJsonArray();
    JSON_FILE->writeFile(filePath, "records", data, headers);
}
