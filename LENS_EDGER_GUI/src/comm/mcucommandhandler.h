#ifndef MCUCOMMANDHANDLER_H
#define MCUCOMMANDHANDLER_H

#include <QObject>
#include <QtSerialPort/QSerialPort>
#include <QQueue>
#include <QTimer>
#include <QThread>


class SerialPortWorker : public QObject
{
    Q_OBJECT
public:
    explicit SerialPortWorker(QObject *parent = nullptr);
    ~SerialPortWorker();

public slots:
    void doWork(const QString &portName, qint32 baudRate);
    void writeData(const QByteArray &data);

signals:
    //    void dataReceived(const QByteArray &data);
    void errorOccurred(const QString &error);

private:
    QSerialPort *m_serialPort;
    QThread *mcuThread;
    //  void dataReceived(const QByteArray &data);
    //  void dataReceived(bool readline);
    void dataReceived();

};



///
/// \brief The MCUWorker class
///
class MCUWorker : public QThread
{
    Q_OBJECT
public:
    explicit MCUWorker(QObject *parent = nullptr);
    void run() override;
    void stop();

signals:
    void dataWriter(const QByteArray &data);
};


#endif // MCUCOMMANDHANDLER_H
