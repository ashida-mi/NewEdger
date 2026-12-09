#ifndef TOOLDB_H
#define TOOLDB_H

#include <QJsonArray>
#define TOOL_DB ToolDB::instance()

class ToolDB
{
    ToolDB();
public:
    static ToolDB* instance();

    void addTool();

    QJsonObject getToolDetails(const QString&);
    void updateToolDetails(const QString&, const QJsonObject&, bool store = false);

    QJsonArray getRecords();

public:
    QStringList headers;
private:
    QJsonArray data;
    QString filePath;
};

#endif // TOOLDB_H
