#include "jsonfilehandler.h"

JsonFileHandler::JsonFileHandler() {}

JsonFileHandler* JsonFileHandler::instance() {
    static JsonFileHandler instance;
    return &instance;
}

QJsonArray JsonFileHandler::readFile(QString path, QString item, QStringList headers)
{
    // Check if file exists and can be opened
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        qDebug() << "Cannot open file:" << path;
        return QJsonArray();
    }

    // Parse JSON data
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    file.close();

    if (parseError.error != QJsonParseError::NoError) {
        qDebug() << "JSON parse error:" << parseError.errorString();
        return QJsonArray();
    }

    const QJsonObject &obj = doc.object();

    // Validate headers (using contains check and reference to avoid copying)
    if (!obj.contains("headers")) {
        qDebug() << "Missing 'headers' in JSON";
        return QJsonArray();
    }

    const QJsonArray &jsonHeaders = obj["headers"].toArray();
    QSet<QString> headerSet;

    // Convert JSON headers to a set for faster lookup
    for (const QJsonValue &value : jsonHeaders) {
        headerSet.insert(value.toString());
    }

    // Check all required headers exist
    for (const QString &header : headers) {
        if (!headerSet.contains(header)) {
            throw std::runtime_error("Missing required header: " + header.toStdString());
        }
    }

    // Return records or empty array if not found
//  return obj.contains("records") ? obj["records"].toArray() : QJsonArray();
    return obj.contains(item) ? obj[item].toArray() : QJsonArray();
}

void JsonFileHandler::writeFile(QString path, QString item, QJsonArray data, QStringList headers)
{
    // Save the current data to the JSON file.
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QJsonObject obj;
        QJsonArray headerArray;
        for (const QString &header : headers) {
            headerArray.append(header);
        }
        obj.insert("headers", headerArray);
//      obj.insert("records", data);
        obj.insert(item, data);

        QJsonDocument doc(obj);
        file.write(doc.toJson(QJsonDocument::Indented));
        file.close();
    }
}
