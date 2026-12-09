#ifndef PIXMAPDROPDOWN_H
#define PIXMAPDROPDOWN_H

#include <QDialog>
#include <QLabel>
#include <QVBoxLayout>
#include <QMouseEvent>

struct Option
{
    QString name;
    QString image;
};

class PixmapDropdown : public QDialog
{
    Q_OBJECT

public:
    explicit PixmapDropdown(QWidget *initiator, QWidget *parent = nullptr, const QVector<Option> &options = {});
    void adjustPosition(const QPoint &buttonPos, const QSize &buttonSize, const QWidget *mainWindow);
    QString getInitiatorName();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override; // Add this declaration

signals:
    void optionSelected(const Option &option);

private:
    QWidget *initiator;
    QWidget *parent;
    QVector<Option> options;

    void setupUI();
    void makeOptionWidget(const Option &option, QVBoxLayout *layout);
    void setOption(const Option &option);
};

#endif // PIXMAPDROPDOWN_H
