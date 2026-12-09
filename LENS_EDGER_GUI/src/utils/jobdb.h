#ifndef JOBDB_H
#define JOBDB_H

#include <QStringList>
#include <QJsonArray>

#define JOB_DB JobDB::instance()

class JobDB
{
    JobDB();

public:
    static JobDB *instance();
    void addRecord(const QJsonObject &record);
    void updateRecord(const QString &job_number, QString field, QString value);
    void deleteRecord(const QString &job_number);

    QJsonArray records();
    QJsonObject getRecordByJobNum(const QString &job_number);
    QString getFieldValue(const QString &job_number, QString fieldName);

    void clearAll();

private:
    QString filePath;
    QStringList headers;
    QJsonArray data;
};

#endif // JOBDB_H
