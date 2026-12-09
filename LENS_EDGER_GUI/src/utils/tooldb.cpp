#include "tooldb.h"
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include "jsonfilehandler.h"

ToolDB::ToolDB() {
    filePath = QCoreApplication::applicationDirPath() + "/db/tools.json";
    headers << "no" << "toolName" << "image" << "counts" << "t.life" << "details";
    data = JSON_FILE->readFile(filePath, "records", headers);
}

ToolDB* ToolDB::instance()
{
    static ToolDB instance;
    return &instance;
}

QJsonObject ToolDB::getToolDetails(const QString& toolName)
{
    for (int i = 0; i < data.size(); i++) {
        QJsonObject obj = data[i].toObject();
        if (obj.value("toolName").toString() == toolName) {
            return obj["details"].toObject();
        }
    }
    return QJsonObject();
}

void ToolDB::updateToolDetails(const QString& toolName, const QJsonObject& details, bool store/* = false*/) {

    for (int i = 0; i < data.size(); i++) {
        QJsonObject obj = data[i].toObject();
        if (obj.value("toolName").toString() == toolName) {
            obj["details"] = details;
            data.replace(i, obj);
            if (store) {
                JSON_FILE->writeFile(filePath, "records", data, headers);
            }
            break;
        }
    }
}

QJsonArray ToolDB::getRecords()
{
    return data;
}
