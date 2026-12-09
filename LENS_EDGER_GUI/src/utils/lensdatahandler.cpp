#include <QtCore>
#include <math.h>
#include "utils.h"
#include "lensdatahandler.h"
//#include "mecha_action.h"
//#include "../mecha/mecha.h"
#include "utoolpath.h"

QVector<double> partialTranslate(QVector<double> &x, int st, int en, double minVal, double maxVal, double newMin, double newMax);

void LensDataHandler::saveCurrentModifiedData(Side side)
{
    modifiedInfos[Side::None] = modifiedInfos[side];
}

QPair<QPoint, int> LensDataHandler::getModifiedLensCircle(Side side)
{
    return lensFrameCircle[side];
}

///
/// \brief "サイズ調整画面"で変更されたレンズのShape(X,Y)を取り出す（VCAの順序で）
/// \param side
/// \param isUsingSaveData
/// \return
///
QPair<QVector<double>, QVector<double>> LensDataHandler::getModifiedPoints(Side side, bool isUsingSaveData)
{
    Side modifiedSide = isUsingSaveData ? Side::None : side;

    QVector<int> polarCoords = orgPolarCoords[side];
    double scale_val = modifiedInfos[modifiedSide].value(QString("scale"));
    // if(scale_val != 0.0) {
    //     qDebug() << "scale_val:" << scale_val;
    // }
    double up_val = modifiedInfos[modifiedSide].value(QString("up"));
    double down_val = modifiedInfos[modifiedSide].value(QString("down"));
    double left_val = modifiedInfos[modifiedSide].value(QString("left"));
    double right_val = modifiedInfos[modifiedSide].value(QString("right"));

    //QVector<double> angles = linspace(0, 2 * M_PI, polarCoords.size());
    // Convert polar to Cartesian coordinates
    QVector<double> xs, ys;
    for (int i = 0; i < polarCoords.size(); i++) {
        xs.push_back(((double)polarCoords[i] + scale_val) * toolPath::myCos(i));
        ys.push_back(((double)polarCoords[i] + scale_val) * toolPath::mySin(i));
    }

    int xMaxIndex = vecMaxIndex(xs), xMinIndex = vecMinIndex(xs);
    int yMaxIndex = vecMaxIndex(ys), yMinIndex = vecMinIndex(ys);
    double maxY = vecMax(ys), minY = vecMin(ys);
    double maxX = vecMax(xs), minX = vecMin(xs);

    ys = partialTranslate(ys, xMaxIndex, yMaxIndex, ys[xMaxIndex], maxY, ys[xMaxIndex], maxY + up_val);
    ys = partialTranslate(ys, yMaxIndex + 1, xMinIndex, ys[xMinIndex], maxY, ys[xMinIndex], maxY + up_val);
    ys = partialTranslate(ys, xMinIndex, yMinIndex, minY, ys[xMinIndex], minY - down_val, ys[xMinIndex]);
    ys = partialTranslate(ys, yMinIndex + 1, xMaxIndex, minY, ys[xMaxIndex], minY - down_val, ys[xMaxIndex]);

    xs = partialTranslate(xs, yMaxIndex, xMinIndex, minX, xs[yMaxIndex], minX - left_val, xs[yMaxIndex]);
    xs = partialTranslate(xs, xMinIndex + 1, yMinIndex, minX, xs[yMinIndex], minX - left_val, xs[yMinIndex]);
    xs = partialTranslate(xs, yMinIndex, xMaxIndex, xs[yMinIndex], maxX, xs[yMinIndex], maxX + right_val);
    xs = partialTranslate(xs, xMaxIndex + 1, yMaxIndex, xs[yMaxIndex], maxX, xs[yMaxIndex], maxX + right_val);

    // Find the maxium radius
    lensFrameCircle[side].first = QPoint(0, 0);
    lensFrameCircle[side].second = 0;
    for (int i = 0; i < xs.size(); i++) {
        int r = hypot(xs[i], ys[i]);
        if (r > lensFrameCircle[side].second) {
            lensFrameCircle[side].second = r;
        }
    }

    return {xs, ys};
}

LensDataHandler * LensDataHandler::m_pInstance = nullptr;
LensDataHandler * LensDataHandler::instance()
{
    if (m_pInstance == nullptr) {
        throw std::runtime_error("LensDataHandler instance not initialized.");
    }
    return m_pInstance;
}

///
/// \brief JobTable::loadData() 起動時とDBボタン毎に呼ばれる
/// \param vcaText
///
void LensDataHandler::loadNewData(QString vcaText)
{
    //生きているインスタンスは１個だけにする
    if (m_pInstance != nullptr) {
        delete m_pInstance;
    }
    //Shapeデータのインスタンスを生成
    m_pInstance = new LensDataHandler(vcaText);
}

// 上記、「Shapeデータのインスタンスを生成」される度にCallされる
// DBに存在する Shapeデータの数だけ実行するので注意
LensDataHandler::LensDataHandler(const QString &vcaText) : vcaDataText(vcaText)
{
    //JOB=を取り出す。が特に使わない
    QString jobStr;
    QRegularExpression regexJOB("JOB=.*");
    QRegularExpressionMatch matchJOB = regexJOB.match(vcaText);
    if (matchJOB.hasMatch()) {
        jobStr = matchJOB.captured(0);
    } else {
        jobStr = "NO JOB!!!";
    }
    //qDebug() << "Creat Instance:" << jobStr;

    QRegularExpression regexDBL("DBL=(\\d+(\\.\\d+)?)");
    QRegularExpressionMatch matchDBL = regexDBL.match(vcaText);
    if (matchDBL.hasMatch()) {
        DBL = matchDBL.captured(1).toDouble();
    } else {
        //VCAになかったら、とりあえずのデフォルト
        DBL = 15.0; // Default value if regex fails
    }
    //qDebug() << "DBL =" << DBL;

    QRegularExpression regexFPD("FPD=(\\d+(\\.\\d+)?)");
    QRegularExpressionMatch matchFPD = regexFPD.match(vcaText);
    if (matchFPD.hasMatch()) {
        FPD = matchFPD.captured(1).toDouble();
    } else {
        //VCAになかったら、とりあえずのデフォルト
        FPD = 70.0; // Default value if regex fails
    }
    //qDebug() << "FPD =" << FPD;

    //カーブ、周長、ラップ角を追加 20251020
    //★カーブ
    QStringList fcrvlist;
    QRegularExpression regexFCRV("FCRV=(\\d+(\\.\\d+)(\\;)\\d+(\\.\\d+)?)");
    QRegularExpressionMatch matchFCRV = regexFCRV.match(vcaText);
    if (matchFCRV.hasMatch()) {
        fcrvlist = matchFCRV.captured(1).split(";");
    }
    else{
        //VCAになかったら、とりあえずのデフォルト
        fcrvlist.append("4.4"); //R
        fcrvlist.append("4.4"); //L
    }
    if(fcrvlist[0] != "") FCRV_R = fcrvlist[0].toDouble();
    if(fcrvlist[1] != "") FCRV_L = fcrvlist[1].toDouble();
    // qDebug() << "FCRV=" << matchFCRV.captured(0) << matchFCRV.captured(1) <<matchFCRV.captured(2) << matchFCRV.capturedTexts();
    //qDebug() << "FCRV_R" << FCRV_R <<"FCRV_L" << FCRV_L;

    //★周長
    QStringList circlist;
    QRegularExpression regexCIRC("CIRC=(\\d+(\\.\\d+)(\\;)\\d+(\\.\\d+)?)");
    QRegularExpressionMatch matchCIRC = regexCIRC.match(vcaText);
    if (matchCIRC.hasMatch()) {
        circlist = matchCIRC.captured(1).split(";");
    }
    else{
        //VCAになかったら、とりあえずのデフォルト
        circlist.append("122.2"); //R
        circlist.append("133.3"); //L
    }
    if(circlist[0] != "") CIRC_R = circlist[0].toDouble();
    if(circlist[1] != "") CIRC_L = circlist[1].toDouble();
    //qDebug() << "CIRC_R" << CIRC_R <<"CIRC_L" << CIRC_L;

    //★ラップ角
    QStringList tiltlist;
    QRegularExpression regexTILT("ZTILT=(\\d+(\\.\\d+)(\\;)\\d+(\\.\\d+)?)");
    QRegularExpressionMatch matchTILT = regexTILT.match(vcaText);
    if (matchTILT.hasMatch()) {
        tiltlist = matchTILT.captured(1).split(";");
    }
    else{
        //VCAになかったら、とりあえずのデフォルト
        tiltlist.append("4.4"); //R
        tiltlist.append("5.5"); //L
    }
    if(tiltlist[0] != "") ZTILT_R = tiltlist[0].toDouble();
    if(tiltlist[1] != "") ZTILT_L = tiltlist[1].toDouble();
    //qDebug() << "ZTILT_R" << ZTILT_R <<"ZTILT_L" << ZTILT_L;

    //★IPD
    QStringList ipdlist;
    QRegularExpression regexIPD("IPD=(\\d+(\\.\\d+)(\\;)\\d+(\\.\\d+)?)");
    QRegularExpressionMatch matchIPD = regexIPD.match(vcaText);
    if (matchIPD.hasMatch()) {
        ipdlist = matchIPD.captured(1).split(";");
    }
    else{
        //VCAになかったら、Valueパラメータから読み出す
        // 50以上だったら32に強制的に書き換える
#if false
        if(value_parameter[ValueR_PD] > 50.0) value_parameter[ValueR_PD] = value_parameter[ValueR_EPD] = 32.0;
        if(value_parameter[ValueL_PD] > 50.0) value_parameter[ValueL_PD] = value_parameter[ValueL_EPD] = 32.0;
        ipdlist.append(QString::number(value_parameter[ValueR_PD], 'f', 1));
        ipdlist.append(QString::number(value_parameter[ValueL_PD], 'f', 1));
#else
        ipdlist.append(QString::number(32.0, 'f', 1));
        ipdlist.append(QString::number(32.0, 'f', 1));
#endif
    }
    //★R_PD,L_PD
    if(ipdlist[0] != "") pupilDistances[Side::Right] = ipdlist[0].toDouble();
    if(ipdlist[1] != "") pupilDistances[Side::Left] = ipdlist[1].toDouble();
    //qDebug() << "RPD" << ftHeights[Side::Right] <<"LPD" << ftHeights[Side::Left];

    //qDebug() << "RPD" << pupilDistances[Side::Right] <<"LPD" << pupilDistances[Side::Left];
    //PDは左右のIPDを足したもの
    pupilTotalDistance = pupilDistances[Side::Right] + pupilDistances[Side::Left];

    //★OCHT
    QStringList ochtlist;
    QRegularExpression regexOCHT("OCHT=(\\d+(\\.\\d+)(\\;)\\d+(\\.\\d+)?)");
    QRegularExpressionMatch matchOCHT = regexOCHT.match(vcaText);
    if (matchOCHT.hasMatch()) {
        ochtlist = matchOCHT.captured(1).split(";");
    }
    else{
        //VCAになかったら、Valueパラメータから読み出す
#if false
        ochtlist.append(QString::number(value_parameter[ValueR_FittingHeight], 'f', 1));
        ochtlist.append(QString::number(value_parameter[ValueL_FittingHeight], 'f', 1));
#else
        ochtlist.append(QString::number(20.3, 'f', 1));
        ochtlist.append(QString::number(20.6, 'f', 1));
#endif
    }
    //★フィッティングハイト
    if(ochtlist[0] != "") ftHeights[Side::Right] = ochtlist[0].toDouble();
    if(ochtlist[1] != "") ftHeights[Side::Left] = ochtlist[1].toDouble();
   // qDebug() << "RPD" << ftHeights[Side::Right] <<"LPD" << ftHeights[Side::Left];

#if false
    //パラメータに書き込む Shapeデータの数だけ書き込んでも仕方ないので削除 ★初期化時と書き換えられたときだけ実行すること
    // LensEditor::initData()に移動した
    mecha_value_parameter(ValueR_FittingHeight,ftHeights[Side::Right]);
    mecha_value_parameter(ValueL_FittingHeight,ftHeights[Side::Left]);
    mecha_value_parameter(ValueR_PD,pupilDistances[Side::Right]);
    mecha_value_parameter(ValueL_PD,pupilDistances[Side::Left]);
#endif
    //PD,DTをゼロ（光学中心）にする場合はこれ
    // ftHeights[Side::Right] = lensOrgArea[Side::Right].height() / 100 / 2;   //VBOXの半分
    // ftHeights[Side::Left] = lensOrgArea[Side::Left].height() / 100 / 2;   //VBOXの半分
    //  pupilDistances[Side::Right] = lensOrgArea[Side::Right].width() / 100 / 2 + DBL / 2;
    //  pupilDistances[Side::Left] = lensOrgArea[Side::Left].width() / 100 / 2 + DBL / 2;

    for (int i = Side::Right; i <= Side::Left; i++)
        modifiedInfos[i] = {{"up", 0.0}, {"down", 0}, {"right", 0}, {"left", 0}, {"scale", 0}};

    extractPolarData(); //VCAのJOBデータからShapeデータを取り出して orgPolarCoords[R/L]に格納する
    refineCoords();     //orgPolarCoords[]からHBOX,VBOXを求める
}

QVector<int> LensDataHandler::readLensPolarCoords(const QStringList& lines)
{
    QVector<int> result;
    for (const QString &line : lines) {
        if (!line.contains(";")) continue;

        // Remove "R=" if present
        QString modifiedLine = line;
        if (modifiedLine.contains("R=")) {
            modifiedLine.replace("R=", "");
        }

        if (modifiedLine.contains("Z=")) {
            modifiedLine.replace("Z=", "");
        }

        // Split by ';' and convert to integers
        QStringList items = modifiedLine.split(";", Qt::SkipEmptyParts);
        for (const QString &item : items) {
            result.append(item.toInt());
        }
    }

    return result;
}

///
/// \brief VCAのJOBデータからShapeデータを取り出して orgPolarCoords[R/L]に格納する
/// フレームＺ値もあれば、lensFrameZ に格納する
///
void LensDataHandler::extractPolarData()
{
    //qDebug() << "extractPolarData()";
    QStringList blocks = vcaDataText.split("TRCFMT");
    QStringList rightLensPolarLines = blocks.at(1).split("ZFMT").at(0).split("\n");
    QStringList leftLensPolarLines = blocks.at(2).split("ZFMT").at(0).split("\n");
    QStringList frameZLines = blocks.at(2).split("ZFMT").at(1).split("FPD").at(0).split("\n");

    rightLensPolarLines.removeFirst();
    leftLensPolarLines.removeFirst();
    frameZLines.removeFirst();

    orgPolarCoords[Side::Left] = readLensPolarCoords(leftLensPolarLines);
    orgPolarCoords[Side::Right] = readLensPolarCoords(rightLensPolarLines);
    lensFrameZ = readLensPolarCoords(frameZLines);

    /*   //****デバッグ  JOB=を取り出す **** ★vcaDataTextに書かれてあるJOB番号とDBのJOB番号とは違うのでこれは意味ない
        QString jobStr;
        QRegularExpression regexJOB("JOB=.*");
        QRegularExpressionMatch matchJOB = regexJOB.match(vcaDataText);
        if (matchJOB.hasMatch()) {
            jobStr = matchJOB.captured(0);
        } else {
            jobStr = "NO JOB!!!";
        }
        // 英数字とスペース以外をすべて削除
        //jobStr = jobStr.remove(QRegularExpression("[^\\w\\d ]"));
        //ダブルクォーテーションとスラッシュは削除する
        jobStr = jobStr.remove('"');
        jobStr = jobStr.remove('\\');
        jobStr = jobStr.remove("JOB=");
        //JOB番号のデバッグ表示
        qDebug() << "Get Shape [" << jobStr << "]";
    */
#if false //下記のどっちでも動く
        //JOB番号が選択されていたら（選択されていなかったらnullになる）shapeR に orgPolarCoords を反映する
        QString defjobno = Global::defaultJobNumber;
        if(defjobno != ""){
#else
        if (m_pInstance != nullptr) {
            DATA_3D->setTraceData(this->getModifiedPoints(Global::lensSide), this->lensFrameZ);
        }
#endif
}

///
/// \brief orgPolarCoords[]からHBOX,VBOXを求める
///
void LensDataHandler::refineCoords()
{
    //qDebug() << "LensDataHandler::refineCoords()";
    for (int side = Side::Right; side <= Side::Left; side++)  {
        auto& polarCoords = orgPolarCoords[side];
        // Convert polar coordinates to xy coordinates
        auto xyCoords = convertPolarToXYCoords(polarCoords);
        // Find the frame center.
        double centerX = (vecMax(xyCoords.first) + vecMin(xyCoords.first)) / 2;
        double centerY = (vecMax(xyCoords.second) + vecMin(xyCoords.second)) / 2;

        // Recalculate the polar coordinates(radius) based on the frame center
        for (int i = 0; i < polarCoords.size(); i++) {
            polarCoords[i] = hypot(xyCoords.first[i] - centerX, xyCoords.second[i] - centerY);
        }

        //HBOXとVBOXを求めている。　Shape形状をX,Y座標にして、最大のX,Y（第一象限）と最小のX,Y（第三象限）で
        //四角形を作成して、その幅がHBOX、その高さがVBOXになる
        lensXYCoords[side] = convertPolarToXYCoords(polarCoords);
        lensOrgArea[side] = QRectF(
            QPointF(vecMin(lensXYCoords[side].first), vecMin(lensXYCoords[side].second)),
            QPointF(vecMax(lensXYCoords[side].first), vecMax(lensXYCoords[side].second)));
    }
    // qDebug() << "R HBOX" << STR_N(lensOrgArea[Side::Right].width() / 100, 'f', 1);
    // qDebug() << "R VBOX" << STR_N(lensOrgArea[Side::Right].height() / 100, 'f', 1);
    // qDebug() << "L HBOX" << STR_N(lensOrgArea[Side::Left].width() / 100, 'f', 1);
    // qDebug() << "L VBOX" << STR_N(lensOrgArea[Side::Left].height() / 100, 'f', 1);
}

/*
*   Converts polar data to Cartesian coordinates.
*/
QPair<QVector<double>, QVector<double>> LensDataHandler::convertPolarToXYCoords(const QVector<int> &polarCoords)
{
    //QVector<double> angles = linspace(0, 2 * M_PI, polarCoords.size());
    QVector<double> xs, ys;
    for (int i = 0; i < polarCoords.size(); i++) {
        xs.push_back(polarCoords[i] * toolPath::myCos(i));
        ys.push_back(polarCoords[i] * toolPath::mySin(i));
    }
    return {xs, ys};
}


QVector<double> partialTranslate(QVector<double> &x, int st, int en, double minVal, double maxVal, double newMin, double newMax)
{
    int len = 0;

    QVector<double> xp;
    xp.append(minVal);
    xp.append(maxVal);

    QVector<double> fp;
    fp.append(newMin);
    fp.append(newMax);

    if (en > st) {
        len = en - st + 1;
    } else {
        len = en + 1 + (x.size() - st);
    }

    for (int i = 0; i < len; i++) {
        int j = (st + i) % x.size();
        x[j] = interp(x[j], xp, fp);
    }

    return x;
}
