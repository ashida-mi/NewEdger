#pragma once
// common.h
#include "board.h"

#ifndef	__COMMON_H__
#define	__COMMON_H__
#endif
#define	Fuji370MX_Mecha

#ifndef	NULL
#define	NULL	(void *)0
#endif

#define	countof(array)	(sizeof(array) / sizeof(array[0]))
#define	TIMEms(x_ms)	(1000 * x_ms)

#define PATH_4800_TABLE_SIZE 10
#define FULL_DATA_LEN	4800
#define TRACE_DATA_LEN	1200
#define PATH_DATA_LEN	1000
#define TOOL_PATH_ADJ	50000  // 50mm足す
//#define PATH_FINISH_D	700    // 仕上げの1回目は700um大きく

//サクションカップの高さの差（ジグ=3.2mm、実際の=2.8mm）
//#define DIFF_SUCTIONCUP (double)0.0
//#define DIFF_SUCTIONCUP (double)0.5 
  #define DIFF_SUCTIONCUP (double)0.4 	//ジグとサクションカップの高さの差(mm)。0.5→0.4 2026-12-10（変えたら厚みアライメントと砥石キャリブレーションをやり直す）

#define POLOSH_LAP 3		 //テスト ポリッシュは３回
#define POLOSH_ALLOWANCE 100 //テスト ポリッシュ取り代 um

//---デバッグ用設定----★変更したら全ビルドすること★
//#define THICK_NO_SHAPE 	//厚み測定でShapeデータが不要になる（45マル固定）
//#define INVERTER_OFF	 ★パラメータにした //スピンドルを回さない＆ポンプを動かさない 
//--------------------------------------------------

//ツールパスのタイプ
enum toolPathType
{
	Rough1st,
	Rough2nd,
	Rough3rd,
	Finish1st,
	Finish2nd,
	Grooveing,
	Polish,
	RoughMulti,	//粗N回（1周ずつ受信するストリーミング方式、回数制限なし）★末尾に追加（既存の値を変えない）
	FinishMulti	//仕上げ平/V・鏡面平/V のN回（同じ形を1周ずつ X だけ寄せて繰り返す）★末尾に追加
};


//砥石の番号
enum WheelSelect  // 0～8
{
	PlasticRough,  //Plastic Roughing	 0 
	GlassRough,    //Glass Roughing		 1
	FinishBevel,   //Finish: V bevel	 2
	FinishFlat,    //Finish: Flat		 3
	PolishBevel,   //Polish: V bevel	 4
	PolishFlat,    //Polish: Flat		 5
	Groove,        //Groove				 6
	SafetyLower,   //Safety: Lower(表面) 7	
	SafetyUpper    //Safety: Upper(裏面) 8
};

	///
	///ValueデータのID
	///
enum
{
	ValueTemp,
	//アライメント
	AlgnXis_,	//mm
	AlgnZis_,	//mm
	AlgnBis,	//
	AlgnTis,	//トレースアームが直角になるときのL軸Step
	AlgnLis,	//
	AlgnJigRad, //アライメント時の治具の半径 mm
	AlgnJigThic,//アライメント時の治具の厚み mm
	AlgnXmagin, //アライメント開始時、治具端面と刃物端面の空白 mm
	AlgnTrcXp,  //トレースアライメント(ジグ当ててEncR = 150時のXpos)
	AlgnThiZup,	//厚みアライメント上
	AlgnThiZdn,	//厚みアライメント下
	AlgnChuck,	//レンズ厚み0の時のチャック位置
	//仕上ヤゲンの位置(アライメントを反映させる)
	AlignBaseXis,	//仕上ヤゲンから原点までのX位置mm
	AlignBaseZis,	//仕上ヤゲンから原点までのZ位置mm
	OriginBis,
	OriginTis,
	OriginLis,
	//スタンバイ位置
	StandbyXis,		//初期位置
	StandbyZis,		//初期位置
	StandbyTmp1,	//ヤゲン砥石とのX距離（アライメントを反映）
	StandbyTmp2,	//ヤゲン砥石とのZ距離（アライメントを反映）
	StandbyTmp3,
	//軸の限界(step)
	MaxXis,
	MinXis,
	MaxZis,
	MinZis,
	MaxBis,
	MinBis,
	MaxTis,
	MinTis,
	MaxLis,
	MinLis,
	//モータ電流
	ValXMtIHold,
	ValXMtIRun,
	ValZMtIHold,
	ValZMtIRun,
	ValBMtIHold,
	ValBMtIRun,
	ValTMtIHold,
	ValTMtIRun,
	ValLMtIHold,
	ValLMtIRun,
	Val_ex1,
	Val_ex2,
	Val_ex3,
	//砥石選択
	Wheel1_Select,
	Wheel2_Select,
	Wheel3_Select,
	Wheel4_Select,
	Wheel5_Select,
	Wheel6_Select,
	Wheel7_Select,
	Wheel8_Select,
	Wheel9_Select,
	//砥石の半径(mm)
	Wheel1_Radius,
	Wheel2_Radius,
	Wheel3_Radius,
	Wheel4_Radius,
	Wheel5_Radius,
	Wheel6_Radius,
	Wheel7_Radius,
	Wheel8_Radius,
	Wheel9_Radius,
	//砥石のX方向差分(mm)
	Wheel1_Xoffset,
	Wheel2_Xoffset,
	Wheel3_Xoffset,
	Wheel4_Xoffset,
	Wheel5_Xoffset,
	Wheel6_Xoffset,
	Wheel7_Xoffset,
	Wheel8_Xoffset,
	Wheel9_Xoffset,
	//砥石のZ方向差分(mm)
	Wheel1_Zoffset,
	Wheel2_Zoffset,
	Wheel3_Zoffset,
	Wheel4_Zoffset,
	Wheel5_Zoffset,
	Wheel6_Zoffset,
	Wheel7_Zoffset,
	Wheel8_Zoffset,
	Wheel9_Zoffset,
	//砥石の速度(rpm)
	Wheel1_Speed,
	Wheel2_Speed,
	Wheel3_Speed,
	Wheel4_Speed,
	Wheel5_Speed,
	Wheel6_Speed,
	Wheel7_Speed,
	Wheel8_Speed,
	Wheel9_Speed,
	//寸法系
	SafetyB_SizeS,      //面取り小のサイズ(um)
	SafetyB_SizeL,      //面取り大のサイズ(um)
	Finish_Depth,       //仕上げの切込み量(um)
	Fiinsh2Threshold,   //仕上げを2回にするときのレンズ最大厚み閾値(um)
	ThicMargin,			//厚み測定の余白(um) Size_Temp2,
	Size_Temp3,
	//#define系
	EnableInverter,
	EnablePump,
	EnableMTrace,
	EnableTTrace,
	SafetyFrontOnly,
	SafetyRearOnly,
	Value_COUNT
};

extern int dummy;
void nop(void);
void common_initial(void);

//スピンドル回転指示
extern int AC_MotorSpeed;

//フラグ
extern bool ShapeDataExists;
//ツールパスのデータ型(配列の要素数) 1:シングル[3]、2:溝[4]、3:ダブル[6]
extern enum toolPathType PathDataType;

extern bool ManualStoneCalib;	//マニュアルキャリブレーションする
extern bool StoneCalibCheck;	//キャリブレーション確認をチェック
extern bool StoneCalibCheckLens;//キャリブレーション確認をレンズでチェック

//パラメータ関連
extern const char ValueDataName[][25];
extern const char StoneName[][22];
extern void SetValueData(int id, float value);
extern float ReadValueData(int id);
extern float ReadValueDataDefault(int id);

extern double TraceTestRR, TraceTestUp, TraceTestDown;

//SDRAM///
extern int* tmpArray;
extern int8_t (*ToolPathStepX)[10];
extern int8_t (*ToolPathStepZ)[10];
extern int    (*ToolPathStepT)[10];
extern uint8_t* binArrayA;
extern char* Base64Array;
extern int* MaterialData;
extern uint16_t (*DramPathDataUi3)[3];
extern uint16_t (*DramPathDataUi4)[4];
extern uint16_t (*DramPathDataUi7)[7];
extern uint16_t (*DramPathDataUi10)[10];
extern int32_t(*DramPathDataInt)[9];
extern int* TraceData;
extern int32_t* RescanData;
extern int8_t* RescanCount;
extern int* ThickDataUp;
extern int* ThickDataDn;
extern int16_t(*ThickDataUpDn)[3];
extern uint16_t* ShapeMaterialTmp;
extern int* sdramEnd;	//最後
extern void RotateShape(int* inR, int* tmpR, int shift, int len);

void simplLPF(int len, int src[], int dst[], int with);

