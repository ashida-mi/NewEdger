#ifndef JSONFILEHANDLER_H
#define JSONFILEHANDLER_H

#include <QtCore>
#define JSON_FILE JsonFileHandler::instance()

class JsonFileHandler
{
    JsonFileHandler();
public:
    static JsonFileHandler* instance();

    QJsonArray readFile(QString filePath, QString item, QStringList headers);

    void writeFile(QString filePath, QString item, QJsonArray data, QStringList headers);

    QJsonArray getRecord();
};

#endif // JSONFILEHANDLER_H
