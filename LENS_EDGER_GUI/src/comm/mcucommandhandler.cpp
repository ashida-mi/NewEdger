#include <QApplication>
#include <QDebug>
#include <QDateTime>
#include <QString>

#include "mcucommandhandler.h"
#include "../mecha/mecha.h"

///下記サイトを参考
//https://www.google.com/search?q=qt スレッド　run() シリアルポートを使う&sca_esv=4acce884baa46368&ei=sG74aK_QEsyH2roP6Kz18Ag&ved=0ahUKEwiv6Oa3jLeQAxXMg1YBHWhWHY4Q4dUDCBE&uact=5&oq=qt スレッド　run() シリアルポートを使う&gs_lp=Egxnd3Mtd2l6LXNlcnAiNnF0IOOCueODrOODg-ODieOAgHJ1bigpIOOCt-ODquOCouODq-ODneODvOODiOOCkuS9v-OBhjIFEAAY7wUyCBAAGIAEGKIEMggQABiiBBiJBTIIEAAYogQYiQUyBRAAGO8FSNJWULwRWKNUcA94AJABAJgBiwGgAdsTqgEENC4xObgBA8gBAPgBAZgCIqAC_RDCAgoQABiwAxjWBBhHmAMAiAYBkAYBkgcFMTkuMTWgB-E0sgcENC4xNbgHyBDCBwkwLjIyLjExLjHIB2E&sclient=gws-wiz-serp

SerialPortWorker::SerialPortWorker(QObject *parent)
    : QObject(parent), m_serialPort(nullptr)
{
}

SerialPortWorker::~SerialPortWorker()
{
    if (m_serialPort) {
        m_serialPort->close();
        delete m_serialPort;
    }
}

void SerialPortWorker::doWork(const QString &portName, qint32 baudRate)
{
    m_serialPort = new QSerialPort(portName, this);
    m_serialPort->setBaudRate(baudRate);

    if (m_serialPort->open(QIODevice::ReadWrite)) {
        qDebug() << "Serial port opened successfully";

        //ごみを掃除
        m_serialPort->clear();

        //シグナル接続
        connect(m_serialPort, &QSerialPort::readyRead, this, [this]() {
        //  bool readline = m_serialPort->canReadLine();
            dataReceived();
        });

    } else {
        emit errorOccurred(m_serialPort->errorString());
    }
}

//これはSLOTで定義されている
void SerialPortWorker::writeData(const QByteArray &data)
{
    if (m_serialPort) {
        m_serialPort->write(data);
    }
}

#if false
void SerialPortWorker::dataReceived(const QByteArray &data)
{
    qDebug() << "Received: " + QString(data);
    serial_receive_data += data;
}
#else
void SerialPortWorker::dataReceived()
{
    char buff[1024];
    while(1){
        //改行ありなら
        if(m_serialPort->canReadLine()){
            //改行まで読み出す（後ろにデータがある可能性があるのでループさせる）
            qint64 lineLength =  m_serialPort->readLine(buff,sizeof(buff));
            //３文字未満なら捨てる（length()には改行文字が含まれます）
            if(lineLength < 3) {
                qDebug() << "Dust:" << buff;
                return;
            }
            //コマンドが来た
            QString str = QString::fromUtf8(buff);
            QString cleanStr = str;
            cleanStr.remove('\r'); // \r削除
            cleanStr.remove('\n'); // \n削除
            qInfo() << "R:" << cleanStr.left(20);
            //コマンドを解析
            CommandAnalysis(str);
            /*
            if(!str.startsWith("OK")) // "OK" 以外はログする
                qDebug() << "COMMAND REC:" << str.left(20);
            */
        }
        //改行なしならBreak
        else{
            break;
        }
    }
    // //ごみを掃除
    // QByteArray gomi = m_serialPort->readAll();
    // qDebug() << "Flush:" << gomi;
}
#endif


MCUWorker::MCUWorker(QObject *parent)
    : QThread(parent)
{
}

void MCUWorker::run()
{
    qDebug() << "MCU Communication Start!";
    // int i = 0;
    // int ii = 0;
    while (1){
        // if(++i % 1000 == 0){
        //     qDebug() << "run:" << i / 1000;
        //     ii = i / 300;
        //     QString strii = QString::number(ii);  //数値を文字列に変換
        //     QByteArray ba = strii.toUtf8() + "\n";     //文字列をByteArrayに変換
        //     emit dataWriter(ba);
        // }

        McuComunication();  //新仕様
        QThread::msleep(1);   // 1ms ★小さくしてもほぼ変わらない★
//      QThread::usleep(500); // 500 um（0.5ms）
//      QThread::usleep(5);

        //  serial_transmit_data.append(QByteArray::number(i)); //test
        //    mecha_refresh();
        //    if (!serial_transmit_data.isEmpty()) {
        // 	serial->write(serial_transmit_data);
        //        emit dataWriter(serial_transmit_data);
        //        serial_transmit_data.clear();
        //    }
        //  QThread::sleep(2);
    }
}
