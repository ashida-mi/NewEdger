#pragma once
#include <QObject>
#include <QThread>
#include <QtSerialPort/QSerialPort>
#include <QByteArray>
#include <QTimer>

class VCATracerDataHandler : public QThread {
    Q_OBJECT
public:
    explicit VCATracerDataHandler(const QString &portName, int baudRate = QSerialPort::Baud38400, int timeout = 3000, QObject *parent = nullptr);
    //void run() override;
    //bool receiveVCAPacket(QByteArray&, int&, QString&, QString&, QString&, QString&, QString&);
    quint8 receiveAck();
    static QByteArray pickTraceFormat(const QByteArray &packet, const QByteArray &key, const QByteArray &fallback);
    static QByteArray binaryTraceToAscii(const QByteArray &packet);
signals:
    void messageReceived(const QByteArray &payload);

 private slots:
     void handleError(QSerialPort::SerialPortError);
     void readFromSerialV();
     void processVCA();

private:
     void openPort();
     void closePort();
     void sendAckNak(quint8);
     void sendPacket(QString);
     QString extractField(const QByteArray &packet, const QString &key);
     void hoge();

    QSerialPort *serialV;
    QByteArray VCA_buffer;
    int baudRate;
    QString portName;
    int timeout;
    QTimer sendTimer;
    QByteArray packetBuf;

    quint8 isReceiveAckNak;
    bool packetFlg = false;
    QString req;
    QString ans;
    QString dev;
    QString def;
    QString jobNumber;

    const quint8 FS = 0x1C;
    const quint8 RS = 0x1E;
    const quint8 GS = 0x1D;
    const quint8 ACK = 0x06;
    const quint8 NAK = 0x15;
};
