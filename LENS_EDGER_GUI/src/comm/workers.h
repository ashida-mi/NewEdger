#ifndef WORKERS_H
#define WORKERS_H

#include <QThread>
#include <QString>
#include <QSet>

class FolderMonitorWorker : public QThread
{
    Q_OBJECT
public:
    explicit FolderMonitorWorker(const QString &watchPath, QObject *parent = nullptr);
    void run() override;
    void stop();

    QString watchPath;
    bool running;
    QSet<QString> knownFiles; // Track existing files

signals:
    void newVcaFileFound(QString); // Signal to emit the new file path
};




#endif // WORKERS_H
