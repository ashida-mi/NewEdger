
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QDebug>
#include <QMessageBox>

#include "alignmentdb.h"
#include "jsonfilehandler.h"

///
/// \brief コンストラクタ（起動時に１回だけ呼ばれる）
///
AlignmentDB::AlignmentDB() {
    filePath = QCoreApplication::applicationDirPath() + "/db/alignment.json";
    headers << "";
    data = JSON_FILE->readFile(filePath, "records", headers);
    QJsonObject record = data[0].toObject();
    int dataSize = record.size();
    if(dataSize == 0){
        QMessageBox::critical(nullptr, "パラメータエラー", "alignment.jsonファイルが壊れてるので新規作成します", QMessageBox::Ok);
        SetDefaultParameter(); //デフォルトで作成
    }
    else{
        qDebug() << "[alignment.json] record size: " << dataSize << "ValueParameterCount: " << ValueParameterCount -1;
    }

    //規定のキーが全部あるかを全部チェック /////////
    QList<int> idList;
    for( int i = 0; i < dataSize; ++i) {
        QString keyStr = valueDataName[i];
        if (!record.contains(keyStr)) {
            // キーが存在しない場合
            idList.append(i);
            qDebug() << "Can't find Key:" << keyStr;
        }
    }
    //問題なし
    if(idList.count() == 0){
        qDebug() << "[alignment.json] No Probrem";
    }
    //足らない
    else {
        QMessageBox::critical(nullptr, "パラメータエラー", "足らないパラメータがあったのでデフォルト値で追加します", QMessageBox::Ok);
        AddParameter(idList);
    }

    if(dataSize > ValueParameterCount){
        QMessageBox::critical(nullptr, "パラメータエラー", "規定よりレコード数が多いので掃除します", QMessageBox::Ok);
        CleanParameter(); //存在するパラメータだけにする
    }
}

AlignmentDB* AlignmentDB::instance()
{
    static AlignmentDB instance;
    return &instance;
}

QJsonArray AlignmentDB::getRecords()
{
    return data;
}

///
/// \brief アライメント値を読む
/// \param id
/// \return floatデータ
///
float AlignmentDB::get(int id)
{
    bool ok;
    QString key = valueDataName[id];
    QString valStr = data[0].toObject()[key].toString();
    float val = valStr.toFloat(&ok);
    if (ok) {
        return val;
    }
    else{
        qDebug() << "ReadValueData Error! ID:" << id << "KEY:" << key;
        return 0.0;
    }
}

///
/// \brief アライメント値をセット
/// \param id
/// \param val
///
void AlignmentDB::set(const int id, const float val)
{
    if(id < ValueTemp || id > ValueParameterCount - 1){
        qDebug() << "Parameter ID Error";
        return;
    }
    QString keyStr = valueDataName[id];
    QString valStr = QString::number(val, 'f', 3);  //下3桁の文字列
    QJsonObject record = data[0].toObject();
    record[keyStr] = valStr;
    data[0] = record;
    JSON_FILE->writeFile(filePath, "records", data, headers);
}

/*
void AlignmentDB::set(const QString& key, const QString& value) {
    QJsonObject record = data[0].toObject();
    record[key] = value;
    data[0] = record;
    JSON_FILE->writeFile(filePath, data, headers);
}
*/

///
/// \brief 全部デフォルトにしてファイルを新規作成して再読み込み
///
void AlignmentDB::SetDefaultParameter()
{
    //ファイルがあれば削除する
    if (QFile::exists(filePath)) {
        if (QFile::remove(filePath)) {
            qDebug() << "Parameter File Delete Complete";
        } else {
            qDebug() << "Parameter File Delete Error!!";
        }
    }
    //1)空の配列を作成
    QJsonArray jsonArray;
    //2)要素を追加する デフォルトでデータを作成
    QJsonObject record;
    for( int i = ValueTemp; i < ValueParameterCount; ++i)
    {
        QString keyStr = valueDataName[i];
        float val = valueDataDefault[i];
        QString valStr = QString::number(val);
        record[keyStr] = valStr;
    }
    jsonArray.append(record);
    JSON_FILE->writeFile(filePath, "records", jsonArray, headers);
    //再度読み出し
    data = JSON_FILE->readFile(filePath, "records", headers);
}

///
/// \brief 使っていないパラメータを削除する（=現在の存在するパラメータだけにする）
///
void AlignmentDB::CleanParameter()
{
    //ファイルがあれば削除する
    if (QFile::exists(filePath)) {
        if (QFile::remove(filePath)) {
            qDebug() << "Parameter File Delete Complete";
        } else {
            qDebug() << "Parameter File Delete Error!!";
        }
    }
    //1)空の配列を作成
    QJsonArray jsonArray;
    //2)要素を追加する 現在のデータを作成
    QJsonObject record;
    int cnt = 0;
    for( int i = ValueTemp; i < ValueParameterCount; ++i)
    {
        float val = get(i);
        QString keyStr = valueDataName[i];
        QString valStr = QString::number(val);
        record[keyStr] = valStr;
    //  qDebug() << i << keyStr << valStr;
    }

    jsonArray.append(record);
    JSON_FILE->writeFile(filePath, "records", jsonArray, headers);
    //再度読み出し
    data = JSON_FILE->readFile(filePath, "records", headers);
}

///
/// \brief 足らないパラメータをデフォルト値で追加する
///
void AlignmentDB::AddParameter(QList<int> idList)
{
    //ファイルがあれば削除する
    if (QFile::exists(filePath)) {
        if (QFile::remove(filePath)) {
            qDebug() << "Parameter File Delete Complete";
        } else {
            qDebug() << "Parameter File Delete Error!!";
        }
    }
    //空の配列を作成
    QJsonArray jsonArray;
    //要素を追加する 現在のデータを作成
    QJsonObject record;

    //先に現在存在するパラメータのレコードを作成
    for( int i = ValueTemp; i < ValueParameterCount; ++i) {
        float val = get(i);
        QString keyStr = valueDataName[i];
        QString valStr = QString::number(val);
        record[keyStr] = valStr;
    //  qDebug() << i << keyStr << valStr;
    }
    //次に足らなかった項目をデフォルトでセット（足らないやつはメモリ上は0になっているので）
    for(const int &id : idList){
        QString keyStr = valueDataName[id];
        float val = valueDataDefault[id];
        QString valStr = QString::number(val);
        record[keyStr] = valStr;
    }
    jsonArray.append(record);
    JSON_FILE->writeFile(filePath, "records", jsonArray, headers);
    //再度読み出し
    data = JSON_FILE->readFile(filePath, "records", headers);
}


