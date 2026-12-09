#ifndef ALIGNMENTDB_H
#define ALIGNMENTDB_H

#include <QStringList>
#include <QJsonArray>
#include <QJsonObject>
#include "../mecha/cmif.h"

#define ALIGMENT_DB AlignmentDB::instance()


class AlignmentDB
{
    AlignmentDB();
public:
    static AlignmentDB *instance();

    void SetDefaultParameter();
    void CleanParameter();
    void AddParameter(QList<int>);
    QJsonArray getRecords();
    float get(int id);
    void set(const int id, const float val);

    //Valueデータ名称
    const char valueDataName[ValueParameterCount + 1][25] = {
        "ValueTemp",
        //アライメント
        "AlgnXis",
        "AlgnZis",
        "AlgnBis",
        "AlgnTis",
        "AlgnLis",
        "AlgnJigRad",
        "AlgnJigThic",
        "AlgnXmagin",
        "AlgnTrcXp",
        "AlgnThiZup",
        "AlgnThiZdn",
        "AlgnChuck",
        //原点位置(mm)
        "AlignBaseXis",
        "AlignBaseZis",
        "OriginBis",
        "OriginTis",
        "OriginLis",
        //初期時の各軸の位置
        "StandbyXis",
        "StandbyZis",
        "StandbyTmp1",
        "StandbyTmp2",
        "StandbyTmp3",
        //軸の限界(step)
        "MaxXis",
        "MinXis",
        "MaxZis",
        "MinZis",
        "MaxBis",
        "MinBis",
        "MaxTis",
        "MinTis",
        "MaxLis",
        "MinLis",
        //モータ電流
        "ValXMtIHold",
        "ValXMtIRun",
        "ValZMtIHold",
        "ValZMtIRun",
        "ValBMtIHold",
        "ValBMtIRun",
        "ValTMtIHold",
        "ValTMtIRun",
        "ValLMtIHold",
        "ValLMtIRun",
        "Val_ex1",
        "Val_ex2",
        "Val_ex3",
        //砥石選択
        "Wheel1_Select",
        "Wheel2_Select",
        "Wheel3_Select",
        "Wheel4_Select",
        "Wheel5_Select",
        "Wheel6_Select",
        "Wheel7_Select",
        "Wheel8_Select",
        "Wheel9_Select",
        //砥石の半径(mm)
        "Wheel1_Radius",
        "Wheel2_Radius",
        "Wheel3_Radius",
        "Wheel4_Radius",
        "Wheel5_Radius",
        "Wheel6_Radius",
        "Wheel7_Radius",
        "Wheel8_Radius",
        "Wheel9_Radius",
        //砥石のX方向差分(mm)
        "Wheel1_Xoffset",
        "Wheel2_Xoffset",
        "Wheel3_Xoffset",
        "Wheel4_Xoffset",
        "Wheel5_Xoffset",
        "Wheel6_Xoffset",
        "Wheel7_Xoffset",
        "Wheel8_Xoffset",
        "Wheel9_Xoffset",
        //砥石のZ方向差分(mm)
        "Wheel1_Zoffset",
        "Wheel2_Zoffset",
        "Wheel3_Zoffset",
        "Wheel4_Zoffset",
        "Wheel5_Zoffset",
        "Wheel6_Zoffset",
        "Wheel7_Zoffset",
        "Wheel8_Zoffset",
        "Wheel9_Zoffset",
        //砥石の回転数(rpm)
        "Wheel1_Speed",
        "Wheel2_Speed",
        "Wheel3_Speed",
        "Wheel4_Speed",
        "Wheel5_Speed",
        "Wheel6_Speed",
        "Wheel7_Speed",
        "Wheel8_Speed",
        "Wheel9_Speed",
        //寸法系
        "SafetyB_SizeS",    //面取り小のサイズ(um)
        "SafetyB_SizeL",    //面取り大のサイズ(um)
        "Finish_Depth",     //仕上げの切込み量(um)
        "Fiinsh2Threshold", //仕上げを2回にするときのレンズ最大厚み閾値(um)
        "ThicMargin",       //厚み測定の余白(um)
        "Size_Temp3",
        //#define系
        "EnableInverter",
        "EnablePump",
        "EnableMTrace",     //マテリアルトレースをする
        "EnableTTrace",     //厚みトレースをする
        "SafetyFrontOnly",  //Front面取りだけする
        "SafetyRearOnly",  //Rear面取りだけする
        ""	//最後はサイズ0の文字列にする
    };

private:
    QStringList headers;
    QJsonArray data;
    QString filePath;

    //パラメータをステップからmmに変更、BとCはフルステップ換算 (逓倍見直し)
    float valueDataDefault[ValueParameterCount] = {
        0.0,		//ValueTemp
        //アライメント値
        0.0,	//AlgnXis 原点位置との差 mm
        0.0,	//AlgnZis 原点位置との差 mm
        10,     //AlgnBis
        2105,	//AlgnTis アームが直角になるときのL軸Step 2105
        0,      //AlgnLis
        25.0,	//AlgnJigRad
        2.45,	//AlgnJigThic
        3.0,	//AlgnXmagin
        2930,	//AlgnTrcXp  トレースアライメント(ジグでアーム直角のX位置)
        13.56,	//AlgnThiZup 厚みアライメント上(mm)
        39.84,	//AlgnThiZdn 厚みアライメント下(mm)
        3752,   //AlgnChuck  レンズ厚み0の時のチャック位置
        //原点時の各軸の位置
        70.0,	//AlignBaseXis（ヤゲン砥石からレンズ頂点までの距離 mm）
        26.0,	//AlignBaseZis（ヤゲン砥石からレンズ頂点までの距離 mm）
        40,		//OriginBis  センサー原点からのステップ(+で時計回り) 0->40
        0.0,	//OriginTis
        0.0,	//OriginLis
        //初期時の各軸の位置 mm
        15.00,	//StandbyXis
        30.00,	//StandbyZis
        0.00,	//StandbyTmp1
        0.00,	//StandbyTmp2
        0.00,	//StandbyTmp3
        //軸の限界
        55.5,	//MaxXis	mm
        -2.0,	//MinXis	mm
        71.5,	//MaxZis	mm
        -2.0,	//MinZis	mm
        0,		//MaxBis	step
        0, 		//MinBis	step
        50.0,	//MaxTis	mm
        -2.0,	//MinTis	mm
        20.0,	//MaxLis	mm
        -2.0,	//MinLis	mm
        //モータ電流
        0,		//ValXMtIHold
        0,   	//ValXMtIRun
        0,   	//ValZMtIHold
        0,   	//ValZMtIRun
        0,   	//ValBMtIHold
        0,   	//ValBMtIRun
        0,   	//ValTMtIHold
        0,   	//ValTMtIRun
        0,   	//ValLMtIHold
        0,   	//ValLMtIRun
        0,   	//Val_ex1
        0,   	//Val_ex2
        0,   	//Val_ex3
        //                             Qtのenum			    意味
        1,   	//Wheel1_Select		WheelPlaRough,     Plastic Roughing
        1,   	//Wheel2_Select		WheelGlassRough,    Glass Roughing
        1,   	//Wheel3_Select		WheelFinishBevel,   Finish: V bevel
        1,   	//Wheel4_Select		WheelFinishFlat,    Finish: Flat
        1,   	//Wheel5_Select		WheelPolishBevel,   Polish: V bevel
        1,   	//Wheel6_Select		WheelPolishFlat,    Polish: Flat
        1,   	//Wheel7_Select		WheelGroove,        Groove
        1,   	//Wheel8_Select		WheelSafetyLower,   Safety: Lower (Front)
        1,   	//Wheel9_Select		WheelSafetyUpper    Safety: Upper (Rear)
        //砥石の半径(mm)
        63.262,	//Wheel1_Radius	Plastic Roughing
        57.762, //Wheel2_Radius	Glass Roughing
        53.000, //Wheel3_Radius	Finish: V bevel
        51.080, //Wheel4_Radius	Finish: Flat    52.08->51.08
        58.000, //Wheel5_Radius	Polish: V bevel
        57.250, //Wheel6_Radius	Polish: Flat
        51.225,	//Wheel7_Radius	Groove
        46.010,	//Wheel8_Radius	Safety: Lower
        46.010,	//Wheel9_Radius	Safety: Upper
        //砥石のX方向差分(mm)
        70.000,  //Wheel1_Xoffset	Plastic Roughing
        69.000,  //Wheel2_Xoffset	Glass Roughing
        70.220,  //Wheel3_Xoffset	Finish: V bevel
        70.000,  //Wheel4_Xoffset	Finish: Flat
        70.000,  //Wheel5_Xoffset	Polish: V bevel
        70.000,  //Wheel6_Xoffset	Polish: Flat
        70.640,  //Wheel7_Xoffset	Groove
        70.000,  //Wheel8_Xoffset	Safety: Lower
        70.000,  //Wheel9_Xoffset	Safety: Upper
        //砥石のZ方向差分(mm)
        58.580,  //Wheel1_Zoffset	Plastic Roughing
        41.000,  //Wheel2_Zoffset	Glass Roughing
        29.080,  //Wheel3_Zoffset	Finish: V bevel
        22.980,  //Wheel4_Zoffset	Finish: Flat
        45.000,  //Wheel5_Zoffset	Polish: V bevel
        41.000,  //Wheel6_Zoffset	Polish: Flat
        14.460,  //Wheel7_Zoffset	Groove
        -1.000,  //Wheel8_Zoffset	Safety: Lower(表面)
         1.700,  //Wheel9_Zoffset	Safety: Upper(裏面)
        //砥石の回転数(rpm)
        3000,   	//Wheel1_Speed
        3000,   	//Wheel2_Speed
        4500,   	//Wheel3_Speed
        4500,   	//Wheel4_Speed
        4500,   	//Wheel5_Speed
        4500,   	//Wheel6_Speed
        4500,   	//Wheel7_Speed
        4500,   	//Wheel8_Speed
        4500,   	//Wheel9_Speed
        //寸法系
        100,        // SafetyB_SizeS,  //面取り小のサイズ(um)
        300,        // SafetyB_SizeL,  //面取り大のサイズ(um)
        1500,       // Finish_Depth,   //仕上げの切込み量(um)
        4000,       // Fiinsh2Threshold, //仕上げを2回にするときのレンズ最大厚み閾値(um)
        2000,       // ThicMargin,      厚み測定の余白(um)
        0,          // Size_Temp3,
        //#define系
        1,			//EnableInverter
        1,			//EnablePump
        1,			//EnableMTrace
        1,			//EnableTTrace
        0,          //SafetyFrontOnly
        0,          //SafetyRearOnly
    };


};


#endif // ALIGNMENTDB_H
