#include <QThread>
#include <QDir>
#include <QSet>
#include <QDebug>
#include <QString>
#include "workers.h"


FolderMonitorWorker::FolderMonitorWorker(const QString &path, QObject *parent)
    : QThread(parent), watchPath(path), running(true)
{
    // Track existing files
    QDir dir(path);
    auto files = dir.entryList(QDir::Files);
    knownFiles = QSet<QString>(files.begin(), files.end());
}

void FolderMonitorWorker::run()
{
    while (1)  {
        QDir dir(watchPath);
        auto files = dir.entryList(QDir::Files);
        QSet<QString> current_files = QSet<QString>(files.begin(), files.end());
        QSet<QString> new_files = current_files;
        // Subtract known_files to get new files
        for (const QString &file : knownFiles) {
            new_files.remove(file);
        }
        // print(f"current_files = ",len(current_files))
        for (const QString &file : new_files) {
            if (file.endsWith(".oma", Qt::CaseInsensitive)) { // Check filename pattern
                QString filePath = QDir(watchPath).absoluteFilePath(file);
                emit newVcaFileFound(filePath);
            }
        }
        knownFiles = current_files; // Update the known files list
        QThread::sleep(1);           // Poll every 1 seconds
    }
}

void FolderMonitorWorker::stop()
{
    running = false;
    wait();
}

