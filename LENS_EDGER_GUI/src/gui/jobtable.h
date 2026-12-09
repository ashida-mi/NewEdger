#ifndef JOBTABLE_H
#define JOBTABLE_H

#include <QWidget>
#include <QVariantMap>

namespace Ui
{
    class Table;
};

class JobTable : public QWidget
{
    Q_OBJECT
public:
    explicit JobTable(QWidget *parent = nullptr);
    ~JobTable();

    void loadData();

    void addJob(const QJsonObject &record);
signals:
    // Signal to send processed text data
    void jobSent(const QVariantMap);

public slots:
    void deleteJob(const QString);
    void processJob(const QString);
    void onCellPressed(int row, int column);
private slots:
    void onAddNewJobClicked();

private:
    Ui::Table *ui;
};

#endif // JOBTABLE_H
