#include <QDateTime>
#include <QDebug>
#include <QApplication>
#include <QElapsedTimer>
#include <QMetaType>
#include <QString>
#include <QByteArray>
#include <QList>
#include <QMessageBox>
//#include "../utils/common.h"
#include "vcatracerhandler.h"
VCATracerDataHandler::VCATracerDataHandler(const QString &portName, int baudRate, int timeout, QObject *parent)
    : QThread(parent), portName(portName), baudRate(baudRate), timeout(timeout)
{
    serialV = new QSerialPort(this);
    connect(&sendTimer, &QTimer::timeout, this, &VCATracerDataHandler::processVCA);
    connect(serialV, &QSerialPort::readyRead, this, &VCATracerDataHandler::readFromSerialV);
    connect(serialV, &QSerialPort::errorOccurred, this, &VCATracerDataHandler::handleError);
    openPort();
    VCA_buffer.clear();
}

///
///通信エラーがこれでキャッチできる（はず）
///
/// http://www.bim-times.com/qt/Qt-5.11.1/qtserialport/qtserialport-creaderasync-serialportreader-cpp.html
/// https://codebrowser.dev/qt5/qtserialport/src/serialport/qserialport.cpp.html
void VCATracerDataHandler::handleError(QSerialPort::SerialPortError serialPortError)
{
    if (serialPortError == QSerialPort::ReadError) {
        qDebug() << QObject::tr("Serial Port error occurred from port %1, error1: %2, error2: %3")
                    .arg(serialV->portName())
                    .arg(serialV->errorString())
                    .arg(serialPortError);
        QCoreApplication::exit(1);
  }
}

///
/// \brief シリアルポートをオープン
///
void VCATracerDataHandler::openPort() {
    serialV->setPortName(portName);
    serialV->setBaudRate(baudRate);
    serialV->setParity(QSerialPort::NoParity);
    serialV->setDataBits(QSerialPort::Data8);
    serialV->setStopBits(QSerialPort::OneStop);
    serialV->setFlowControl(QSerialPort::NoFlowControl);
 // serialV->setReadBufferSize(2000);
    qint64 bsize = serialV->readBufferSize();
    if (serialV->open(QIODevice::ReadWrite))
    {
        sendTimer.start(10); // Process every ??? ms
        qDebug() << "Connected to Tracer on" << portName << "at" << baudRate << "baud." << "size" << bsize;
    }
    else
    {
        qDebug() << "Can not open VCA serial port:" << serialV->errorString();
        QMessageBox msgBox;//宣言
        msgBox.setText("Can't open VCA Serial Port!");//表示テキストセット
        msgBox.exec();//表示
        QCoreApplication::exit(1);
    }
}

///
/// \brief シリアルポートをクローズ
///
void VCATracerDataHandler::closePort() {
    serialV->close();
}

///
/// \brief CRCを計算する
/// \param data
/// \param seed
/// \return 計算されたCRC
///
quint16 calculateCRC(const QByteArray &data, quint16 seed = 0x0000) {
    quint16 crc = seed;
    for (char byte : data) {
        crc ^= static_cast<quint8>(byte) << 8;
        for (int i = 0; i < 8; ++i) {
            if (crc & 0x8000)
                crc = (crc << 1) ^ 0x1021;
            else
                crc <<= 1;
        }
    }
    return crc;
}

///
/// \brief VCAパケットを受信して各々レコードを解析する
///
void VCATracerDataHandler::readFromSerialV()
{
    // while (serialV->size()) { serialV_buffer += serialV->readAll(); }
    static  QByteArray buffer;
    //データをあるだけ取得する
    while (serialV->size())
    {
        QByteArray tmpbuf = serialV->readAll();
        //qDebug() << "MSEC: " << diff << "Slen:" << tmpbuf.length() << "totallen:" << totallen << "Data:" << tmpbuf;
        //totallen += tmpbuf.length();
        //qDebug() << "@" << tmpbuf;
        buffer.append(tmpbuf);
    }

    //  FS から GS を探す
    int fs = buffer.indexOf(FS);
    int gs = buffer.indexOf(GS, fs + 1);
    if (fs != -1 && gs != -1 && gs > fs)
    {
        packetBuf = buffer.mid(fs + 1, gs - fs - 1);
        //qDebug() << "Analyze packet: " << packetBuf.left(30) << "..." << packetBuf.right(30) << "LEN:" << packetBuf.length();
        // Find CRC field
        int crcIdx = packetBuf.lastIndexOf("CRC=");
        if (crcIdx < 0)
        {   // CRC なし
            packetFlg = false;
            buffer.clear();
            packetBuf.clear();
            qWarning() << "VCA:No CRC";
            return;
        }
        int crcEnd = packetBuf.indexOf(RS, crcIdx);
        if (crcEnd < 0) crcEnd = packetBuf.length();
        QByteArray crcField = packetBuf.mid(crcIdx, crcEnd - crcIdx);
        QByteArray crcValueStr = crcField.mid(4); // after "CRC="
        bool ok = false;
        quint16 receivedCrc = crcValueStr.trimmed().toUShort(&ok);
        if (!ok)
        {   //CRCの計算ができない
            packetFlg = false;
            buffer.clear();
            packetBuf.clear();
            qWarning() << "VCA:Can't not calculation CRC";
            return;
        }
        // Data for CRC calculation: everything before "CRC="
        QByteArray crcData = packetBuf.left(crcIdx);
        // CRCを計算
        quint16 calcCrc = calculateCRC(crcData);
        //CRCをチェック
        if (calcCrc != receivedCrc)
        {   //CRC が違う
            qWarning() << "CRC mismatch! Received:" << receivedCrc << "Calculated:" << calcCrc;
            packetFlg = false;
            buffer.clear();
            packetBuf.clear();
            qWarning() << "VCA:Incorrect CRC";
            return;
        }
        // 正常パケットを受信したので、各項目をゲット
        req = extractField(packetBuf, "REQ");
        ans = extractField(packetBuf, "ANS");
        dev = extractField(packetBuf, "DEV");
        jobNumber = extractField(packetBuf, "JOB");
        def = extractField(packetBuf, "DEF");
        //オーケーで戻る
        VCA_buffer = buffer; //パケットをグローバルバッファに格納
        packetFlg = true;
#if false
        qDebug() << "Packet Complete:: " << VCA_buffer.left(100) << "..." << VCA_buffer.right(100) << "LEN:" << VCA_buffer.length();
#else
        //ログ用に出力 /////
        buffer.replace(FS, "<FS>");
        buffer.replace(RS, "<RS>");
        buffer.replace(GS, "<GS>");
        buffer.replace(ACK, "<ACK>\n");
        buffer.replace(NAK, "<NAK>\n");
        buffer.replace("\r", "");
        QList<QByteArray> list = buffer.split('\n');
    //    QString str = QString::fromUtf8(buffer);
    //  str.replace("\r\n", "<CR/LF>");
    //  qInfo().noquote() << str;
  //    qInfo("%s", str.toUtf8().constData()); // << str;
        for (const QByteArray &item : list) {
            qInfo() << "(R)" << item;
        }
#endif
        buffer.clear();
        return;
    }
}

void VCATracerDataHandler::sendPacket(QString msg) {
    QByteArray msgByteArray = msg.toUtf8();
    QByteArray arrayFS(1, FS);
    QByteArray arrayRS(1, RS);
    QByteArray arrayGS(1, GS);

    QByteArray crcArray = msgByteArray + arrayRS;
    quint16 crc = calculateCRC(crcArray);

    QString crcstr = QString("CRC=%1\r\n").arg(crc); // Include \r\n
    QByteArray crcByte = crcstr.toUtf8(); // or toLatin1() if strict ASCII

    QByteArray packet = arrayFS + msgByteArray + arrayRS + crcByte + arrayGS;
    serialV->write(packet);
    //ログ用に出力 /////
    packet.replace(FS, "<FS>");
    packet.replace(RS, "<RS>");
    packet.replace(GS, "<GS>");
    packet.replace(ACK, "<ACK>\n");
    packet.replace(NAK, "<NAK>\n");
    packet.replace("\r", "");
    QList<QByteArray> list = packet.split('\n');
    for (const QByteArray &item : list) {
        qInfo() << "(S)" << item;
    }
    // packet.clear();
}

void VCATracerDataHandler::sendAckNak(quint8 ackNak) {
    if(ackNak == ACK || ackNak == NAK){
        QByteArray ackNakMsg;
        ackNakMsg.append(ackNak);
        serialV->write(ackNakMsg);
        if(ackNak == ACK)
            qDebug() << "Sent ACK";
        if(ackNak == NAK)
            qDebug() << "Sent NAK";
    }
}

quint8 VCATracerDataHandler::receiveAck() {
    char buf[10];
    for( int loopCnt = 0; loopCnt < 30;)
    {
        serialV->waitForReadyRead(100);
        int rlen =serialV->bytesAvailable();
        if(rlen > 0)
        { //データがあるとき
            serialV->read(buf, 1);
            quint8 res = buf[0];
            if(res == ACK)
                qDebug() << "Received ACK";
            else
                qDebug() << "Received No ACK [" << res << "]";
            return res;
        }
        else{
            ++loopCnt; //データがないときはループ制限 ３秒
            continue;
        }
    }
    return 0x00;
}

///
/// \brief keyで指定されたVCAレコードの内容を渡す
/// \param packet 対象のバッファ
/// \param key VCAレコード
/// \return 存在したら内容を渡す、なければ空のQStringオブジェクトを返す
///
QString VCATracerDataHandler::extractField(const QByteArray &packet, const QString &key) {
    int idx = packet.indexOf(key.toUtf8());
    if (idx < 0) return QString();
    int eq = packet.indexOf('=', idx);
    if (eq < 0) return QString();
    int end = packet.indexOf('\r', eq);
    if (end < 0) end = packet.length();
    return QString::fromUtf8(packet.mid(eq + 1, end - eq - 1)).trimmed();
}


///
/// \brief 初期設定パケットの key(TRCFMT/ZFMT) 候補からホストが使う形式レコードを選ぶ
/// \param packet   トレーサーからの初期設定データパケット
/// \param key      "TRCFMT" か "ZFMT"
/// \param fallback 候補が1つもないときに返すレコード
/// \return 選んだレコード1行 (例 "TRCFMT=3;1000;E;B")  優先順位: 3(BIN差分) > 2(BIN絶対) > 1(ASCII)
///
QByteArray VCATracerDataHandler::pickTraceFormat(const QByteArray &packet, const QByteArray &key, const QByteArray &fallback)
{
    QByteArray best = fallback;
    int bestFmt = 0;
    for (QByteArray line : packet.split('\n')) {
        line = line.trimmed();
        line.replace(" ", "");
        if (!line.startsWith(key + "=")) continue;
        int fmt = line.mid(key.size() + 1).split(';').value(0).toInt();
        if (fmt >= 1 && fmt <= 3 && fmt > bestFmt) {
            bestFmt = fmt;
            best = line;
        }
    }
    return best;
}

///
/// \brief バイナリ形式(TRCFMT/ZFMT=2,3)の R=/Z= レコードを ASCII形式(=1)に変換する
///        VCA規格 5.1.7.3: 予約文字は ESC + (文字|0x80) でエスケープされているので、まず元に戻す
///        形式2: 各値 16bit リトルエンディアン
///        形式3: 先頭値 16bit、以降は符号付き1バイトの差分。-128(0x80) は次の値が 16bit 絶対値であることを示す
///        ASCII形式のパケットは変更せずそのまま返す
///
QByteArray VCATracerDataHandler::binaryTraceToAscii(const QByteArray &packet)
{
    QByteArray out;
    int trcFmt = 1, zFmt = 1;
    QList<QByteArray> lines = packet.split('\n');
    for (int li = 0; li < lines.size(); ++li) {
        QByteArray line = lines.at(li);
        bool hadCR = line.endsWith('\r');
        if (hadCR) line.chop(1);

        bool isTrcFmt = line.startsWith("TRCFMT=");
        bool isZFmt   = line.startsWith("ZFMT=");
        if (isTrcFmt || isZFmt) {
            int eq = line.indexOf('=');
            QList<QByteArray> f = line.mid(eq + 1).split(';');
            int fmt = f.value(0).trimmed().toInt();
            if (isTrcFmt) trcFmt = fmt; else zFmt = fmt;
            if (fmt == 2 || fmt == 3) {
                f[0] = "1";
                line = line.left(eq + 1) + f.join(';');
            }
        }
        else if ((line.startsWith("R=") && (trcFmt == 2 || trcFmt == 3)) ||
                 (line.startsWith("Z=") && (zFmt   == 2 || zFmt   == 3))) {
            int fmt = line.startsWith("R=") ? trcFmt : zFmt;
            // エスケープ解除
            QByteArray raw;
            QByteArray data = line.mid(2);
            for (int i = 0; i < data.size(); ++i) {
                quint8 b = static_cast<quint8>(data.at(i));
                if (b == 0x1B && i + 1 < data.size()) {
                    raw.append(static_cast<char>(static_cast<quint8>(data.at(i + 1)) & 0x7F));
                    ++i;
                } else {
                    raw.append(static_cast<char>(b));
                }
            }
            // 値を復元
            QVector<int> values;
            int i = 0;
            auto read16 = [&]() {
                qint16 v = static_cast<qint16>(static_cast<quint8>(raw.at(i)) | (static_cast<quint8>(raw.at(i + 1)) << 8));
                i += 2;
                return int(v);
            };
            if (fmt == 2) {
                while (i + 1 < raw.size()) values.append(read16());
            } else {
                if (i + 1 < raw.size()) {
                    int cur = read16();
                    values.append(cur);
                    while (i < raw.size()) {
                        qint8 d = static_cast<qint8>(raw.at(i++));
                        if (d == -128) {
                            if (i + 1 >= raw.size()) break;
                            cur = read16();
                        } else {
                            cur += d;
                        }
                        values.append(cur);
                    }
                }
            }
            QByteArray key = line.left(2);
            line.clear();
            for (int v = 0; v < values.size(); v += 15) {
                if (v) line += "\r\n";
                line += key;
                for (int k = v; k < qMin(v + 15, values.size()); ++k) {
                    if (k > v) line += ';';
                    line += QByteArray::number(values.at(k));
                }
            }
        }

        out += line;
        if (hadCR) out += '\r';
        if (li < lines.size() - 1) out += '\n';
    }
    return out;
}

///
/// \brief 10ms 定周期処理
///
void VCATracerDataHandler::processVCA()
{
    //static int i = 0;
    //qDebug() << "processVCA:" << ++i;
    const QString reqID_TRC = "222";
    const QString reqID_EDG = "333";
    const QString reqID_FBK = "777";

    static int timeoutCnt = 0;
    static bool process = false;
    static QString reqSave = "";

    // NACを受信したらプロセス中止
    if(isReceiveAckNak == NAK) {
        qDebug() << "NAK received";
        isReceiveAckNak = 0;
        process = false;
        return;
    }

    //パケットを受信したら・・・
    if(packetFlg)
    {
        //初期設定リクエストを受信したらプロセス開始・・・
        if (req == "INI") {
            VCA_buffer.clear();
            req.clear();    //２回通過しないように
            qDebug() << ">>>(1-1) Received Initial Request";
            //ACKを送信
            sendAckNak(ACK);
            //初期設定応答パケットを送信
            QString mes = "ANS=INI\r\nSTATUS=0;\"No Error\"\r\n";
            sendPacket(mes);
            qDebug() << "<<<(1-2) Send Initial Response";
            //ACK待ちに移行・・・
            process = true;
            isReceiveAckNak = 0;
            packetFlg = false;
            timeoutCnt = 0;
            return;
        }
        //初期設定データ要求を受信
        if (ans == "INI") {
            VCA_buffer.clear();
            ans.clear();
            QString reqIDtag = "";
            process = true;
            QString device = dev;
            dev.clear();
            if (!def.isEmpty()) {
                if (device == "TRC") {
                    reqIDtag = "DEF=" + def + ";" + reqID_TRC + "\r\n";
                } else if (device == "EDG") {
                    reqIDtag = "DEF=" + def + ";" + reqID_EDG + "\r\n";
                } else if (device == "FBK") {
                    reqIDtag = "DEF=" + def + ";" + reqID_FBK + "\r\n";
                } else {
                    reqIDtag.clear();
                }
                def.clear();
                sendAckNak(ACK);
                qDebug() << ">>>(2-1) Received Initial Data Request";
                qDebug() << "<<<(2-2) Send Initial Data Responce";
                QByteArray trcFmt = pickTraceFormat(packetBuf, "TRCFMT", "TRCFMT=1;1000;E;B");
                QByteArray zFmt   = pickTraceFormat(packetBuf, "ZFMT",   "ZFMT=1;250;E;B");
                QString mes = "ANS=INI\r\nSTATUS=0\r\n" + reqIDtag + QString::fromLatin1(trcFmt) + "\r\n" + QString::fromLatin1(zFmt) + "\r\n";
                sendPacket(mes);
                //ACK待ちに移行・・・
                //process = true;
                isReceiveAckNak = 0;
                packetFlg = false;
                timeoutCnt = 0;
                return;
            }
        }
        // REQ が"NULL"のとき
        if (req == "NULL")
        {
            VCA_buffer.clear();
            req.clear();
            if (!dev.isEmpty()) req = dev;
            else
            {
                qDebug() << "REQ=null and DEV=null Then quit";
                process = false; //プロセス終了
                //NCKを送信
                sendAckNak(NAK);
                qDebug() << "ACK time out!";
                return;
            }
        }

        //アップロードリクエスト受信
        if (req == "TRC" || req == "1" || req == "222")
        {
            VCA_buffer.clear();
            reqSave = req;
            req.clear(); //REQを記録してから削除すること
            process = true;
            qDebug() << ">>> (3-2) Upload Request Rec ";
            qDebug() << "<<< (3-1) Upload Responce Send";
            //ACKを送信
            sendAckNak(ACK);
            //アップロード応答送信
            QString mes = "ANS=" + reqSave.toUtf8() + "\r\nSTATUS=0\r\nJOB=" + jobNumber.toUtf8() + "\r\n";
            sendPacket(mes);
            //ACK待ちに移行・・・
            isReceiveAckNak = 0;
            packetFlg = false;
            timeoutCnt = 0;
            return;
        }

        //アップロードデータ受信
        if (ans == "TRC" || ans == reqSave)
        {
            ans.clear();
            qDebug() << ">>> (4-1) Upload Data request Rec";
            qDebug() << "<<< (4-2) Upload Data responce Send";
            //ACKを送信
            sendAckNak(ACK);
            QString mes = "ANS=" + ans.toUtf8() + "\r\nSTATUS=0\r\nJOB=" + jobNumber.toUtf8() + "\r\n";
            sendPacket(mes);
            process = false;
            ///ここでShapeデータ処理をする //////

            VCA_buffer = binaryTraceToAscii(VCA_buffer);

            // If no JOB number, insert date character.
            if(jobNumber == "")
            {
                QDateTime dt = QDateTime::currentDateTime();
                QString jobStr =  "JOB=" + dt.toString("MMddhhmmss");
                QByteArray jobStrQB = jobStr.toUtf8();    //変換が必要
                VCA_buffer = VCA_buffer.replace("JOB=", jobStrQB);
            }
            //qDebug() << "VCA Data: " << VCA_buffer.left(100) << "..." << VCA_buffer.right(100);
            emit messageReceived(VCA_buffer);
            VCA_buffer.clear();
            // /////////////////////////
            //ACK待ちに移行・・・
            isReceiveAckNak = 0;
            packetFlg = false;
            timeoutCnt = 0;
            return;
        }
        if (ans == "NULL" || ans == "")
        {
            VCA_buffer.clear();
            ans.clear();
            qWarning() << "ANS=NULL なので強制終了";
            sendAckNak(NAK);
            packetFlg = false;
            process = false;
        }
    }
    //プロセス中のACK待ち
    if(process)
    {
        if(isReceiveAckNak == ACK)
        {   //いつまでもタイムアウトしない
            timeoutCnt = 0;
        }
        //ACKなし8秒以上でタイムアウト
        else if(++timeoutCnt > 800)
        {
            process = false;
            packetFlg = false;
            //NCKを送信
            sendAckNak(NAK);
            qDebug() << "ACK time out!";
            return;
        }
    }
}



#if false //使わない

/// \brief VCAパケットを受信します ///
/// \param data 受信したデータ
/// \param len  データ長
/// \param req  REQの値
/// \param ans  ANSの値
/// \param dev  DEVの値
/// \param dev  REQの値
/// \param jobNumber  JOBの値
/// \param def  DEFの値
/// \return true:パケットを受信した false:失敗 or データなし
///
/// 非同期は下記をつかってみよう
/// https://doc.qt.io/qt-6/qtserialport-terminal-example.html
/// スレッドのエラーは下記を参考に修正すること
/// https://mcz-xoxo.cocolog-nifty.com/blog/2014/08/post-76b1.html
///
bool VCATracerDataHandler::receiveVCAPacket(QByteArray &data, int &len, QString &req, QString &ans, QString &dev, QString &jobNumber, QString &def) {
    // if(!serialV->isOpen()) {
    //     qDebug() << "Serial port is not open";
    //     return false;
    // }
    int totallen =0;
    qint64 bfMsec = QDateTime::currentMSecsSinceEpoch(); //現在時刻を取得(ms)
     // 空のバイト配列を初期化
    QByteArray buffer;
    buffer.clear();
    int loopCnt = 0;

    while(true)
    {
        if(serialV->bytesAvailable() > 0)
        {   //データがあるときはなくなるまで繰り返す
            QByteArray tmpbuf = serialV->readAll();
            qint64 nowMsec = QDateTime::currentMSecsSinceEpoch();
            qint64 diff = nowMsec - bfMsec;
            bfMsec = nowMsec;
            //qDebug() << "MSEC: " << diff << "Slen:" << tmpbuf.length() << "totallen:" << totallen << "Data:" << tmpbuf;
            qDebug() << "MSEC: " << diff << "Slen:" << tmpbuf.length() << "totallen:" << totallen;
            totallen += tmpbuf.length();
            buffer.append(tmpbuf);
            loopCnt = 0;
        }
        else{
            msleep(100);
            //データがないときはループ制限 ３秒
            if(++loopCnt > 30)
            {
                return false;
            }
        }
        // Look for FS ... GS
        int fs = buffer.indexOf(FS);
        int gs = buffer.indexOf(GS, fs + 1);
        if (fs != -1 && gs != -1 && gs > fs) {
            QByteArray packet = buffer.mid(fs + 1, gs - fs - 1);
            qDebug() << "Analyze packet: " << packet.left(30) << "..." << packet.right(30) << "LEN:" << packet.length();

            // Find CRC field
            int crcIdx = packet.indexOf("CRC=");
            if (crcIdx < 0) return false; // CRC not found
            int crcEnd = packet.indexOf(RS, crcIdx);
            if (crcEnd < 0) crcEnd = packet.length();

            QByteArray crcField = packet.mid(crcIdx, crcEnd - crcIdx);
            QByteArray crcValueStr = crcField.mid(4); // after "CRC="
            bool ok = false;
            quint16 receivedCrc = crcValueStr.trimmed().toUShort(&ok);
            if (!ok) {
                return false;
            }

            // Data for CRC calculation: everything before "CRC="
            QByteArray crcData = packet.left(crcIdx);
            // CRCを計算
            quint16 calcCrc = calculateCRC(crcData);
            //CRCをチェック
            if (calcCrc != receivedCrc) {
                //CRC Error
                qWarning() << "CRC mismatch! Received:" << receivedCrc << "Calculated:" << calcCrc;
                return false;
            }

            // 正常パケットを受信したので、各項目をゲット
            req = extractField(packet, "REQ");
            ans = extractField(packet, "ANS");
            dev = extractField(packet, "DEV");
            jobNumber = extractField(packet, "JOB");
            def = extractField(packet, "DEF");
            data = packet;
            len = packet.size();
            return true;
        }
    }
    // Timeout 3sec
    qDebug() << "Buffer Size: " << buffer.length();
    qDebug() << "TotalLen: " <<totallen;
    buffer.clear();
    return false;
}

void VCATracerDataHandler::hoge() {
    bool process = false;
    int len = 0;
    QString mes = "";
    QString req = "";
    QString ans = "";
    QString dev = "";
    QString def = "";
    QDateTime dt;
    QString device = "";
    const QString reqID_TRC = "222";
    const QString reqID_EDG = "333";
    const QString reqID_FBK = "777";
    quint8 isReceiveAck = ACK;
    QString reqSave = "100";
    QString jobString = "";

    while(true) {
        // if(exitFlag) break;

        if(isReceiveAck == NAK) {
            qDebug() << "NAK received";
            process = false;
            isReceiveAck = ACK;
        } else if (isReceiveAck == 0x00) {
            qDebug() << "ACK timeout";
            process = false;
            isReceiveAck = ACK;
        }

        VCA_buffer.clear();
        if(!receiveVCAPacket(VCA_buffer, len, req, ans, dev, jobString, def)) {
            if(process) {
                process = false;
                qDebug() << "No response from device LEN:" << len;
                continue;
            } else {
              qDebug() << ".";
                continue;
            }
        }

        if (req == "INI") {
            req.clear();
            process = true;
            qDebug() << ">>>Received Initial Request";
            qDebug() << "<<<Send Initial Response";
            sendAckNak(ACK);
            ///上記のsendAckNak(ACK)のあとで、こんなエラーがでる
            /// QObject: Cannot create children for a parent that is in a different thread.
            /// (Parent is QSerialPort(0x1f29502ee80),parent's thread is QThread(0x1f2915360e0), current thread is VCATracerDataHandler(0x1f29502ee70)Sent ACK
            mes = "ANS=INI\r\nSTATUS=0;\"No Error\"\r\n";
            sendPacket(mes);
            isReceiveAck = receiveAck();
            continue;
        }

        if (ans == "INI") {
            QString reqIDtag = "";
            process = true;
            device = dev;
            if (!def.isEmpty()) {
                if (device == "TRC") {
                    reqIDtag = "DEF=" + def + ";" + reqID_TRC + "\r\n";
                } else if (device == "EDG") {
                    reqIDtag = "DEF=" + def + ";" + reqID_EDG + "\r\n";
                } else if (device == "FBK") {
                    reqIDtag = "DEF=" + def + ";" + reqID_FBK + "\r\n";
                } else {
                    reqIDtag.clear();
                }
                ans.clear();
                sendAckNak(ACK);
                qDebug() << ">>>Received Initial Data Request";
                qDebug() << "<<<Send Initial Data Responce";
                mes = "ANS=INI\r\nSTATUS=0\r\n" + reqIDtag.toUtf8() + "TRCFMT=1;1000;E;B\r\nZFMT=1;250;E;B\r\n";
                qDebug() << "Uploadセッション";
                sendPacket(mes);
                isReceiveAck = receiveAck();
                continue;
            }
        }

        if (req == "NULL") {
            if (!dev.isEmpty()) req = dev;
            else {
                qDebug() << "REQ=null and DEV=null Then quit";
                sendAckNak(NAK);
                process = false;
                continue;
            }
        }

        if (req == "TRC" || req == "1" || req == "222") {
            reqSave = req;
            process = true;
            qDebug() << "-> Upload Request Rec ";
            qDebug() << "<- Upload Responce Send";
            sendAckNak(ACK);

            mes = "ANS=" + req.toUtf8() + "\r\nSTATUS=0\r\nJOB=" + jobString.toUtf8() + "\r\n";
            req.clear();
            qDebug() << "Upload Session";
            sendPacket(mes);
            isReceiveAck = receiveAck();
            continue;
        }

        if (ans == "TRC" || ans == reqSave) {
            qDebug() << "-> Upload Data Rec";
            qDebug() << "<- Upload Data Send";
            sendAckNak(ACK);
            mes = "ANS=" + ans.toUtf8() + "\r\nSTATUS=0\r\nJOB=" + jobString.toUtf8() + "\r\n";
            ans.clear();
            sendPacket(mes);
            isReceiveAck = receiveAck();
            if (isReceiveAck == ACK) {
                dt = QDateTime::currentDateTime();
                qDebug() << "Complete: " << VCA_buffer.left(200) << "..." << VCA_buffer.right(100);
                emit messageReceived(VCA_buffer);
            } else {
                qWarning() << "No Ack!";
                isReceiveAck = ACK;
            }
            process = false;
            continue;
        }

        if (ans == "NULL") {
            qWarning() << "ANS=NULL なので強制終了";
            sendAckNak(NAK);
            process = false;
        }
    }
}
#endif
