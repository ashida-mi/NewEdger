// common.c
//
//	common data
//
#include "board.h"
#include "common.h"
#include "Testcmd.h"
#include "Rpicmd.h"

int dummy;
void nop() {}		

//SDRAMを使う
#define SDRAM0	EXT_SDRAM_CUTDATA //先頭アドレス

int* tmpArray = (int*)SDRAM0;					//4800*4*48 ★1000から4800に拡張する時に使うテンポラリ
#define SDRAM1	(SDRAM0 + 1000 * 4 * 48)

#if false
int8_t* ToolPathStepX = (int8_t*)SDRAM1;		//4801*3 ★toolPathArrayXを差分にしたテーブル 3周分
#define SDRAM2	(SDRAM1 + 4804 * 3)
int8_t* ToolPathStepZ = (int8_t*)SDRAM2;		//4801*3 ★toolPathArrayZを差分にしたテーブル 3周分
#define SDRAM3	(SDRAM2 + 4804 * 3)
int* ToolPathStepT = (int*)SDRAM3;				//4800*3 ★toolPathArrayTを差分にしたテーブル 3周分
#define SDRAM4	(SDRAM3 + 4804 * 4 * 3)         //ここだけ int
#else
int8_t (*ToolPathStepX)[PATH_4800_TABLE_SIZE] = (int8_t(*)[10])SDRAM1;		//4801*10 ★toolPathArrayXを差分にしたテーブル 10周分
#define SDRAM2	(SDRAM1 + 4804 * 10)

int8_t (*ToolPathStepZ)[PATH_4800_TABLE_SIZE] = (int8_t(*)[10]) SDRAM2;		//4801*10 ★toolPathArrayZを差分にしたテーブル 10周分
#define SDRAM3	(SDRAM2 + 4804 * 10)

int  (*ToolPathStepT)[PATH_4800_TABLE_SIZE] = (int(*)[10])SDRAM3;				//4800*10 ★toolPathArrayTを差分にしたテーブル 10周分
#define SDRAM4	(SDRAM3 + 4804 * 4 * 10)			       //ここだけ int
#endif

char* Base64Array = (char*)SDRAM4;				
#define SDRAM5	(SDRAM4 + 30000)				// 1001 * 2 * 10 * 4/3 =26693 ★通信で受信/送信する ASCII全レコード

int* MaterialData = (int*)SDRAM5;				//マテリアルデータ 1000 * 4 byte = 4000
#define SDRAM6	(SDRAM5 + 4000)

uint16_t(*DramPathDataUi3)[3] = (uint16_t(*)[3])SDRAM6;	// (1001*2*3) ★通信で受信したByteバイナリをintの X,Z,T に展開したテーブル
uint16_t(*DramPathDataUi4)[4] = (uint16_t(*)[4])SDRAM6;
uint16_t(*DramPathDataUi7)[7] = (uint16_t(*)[7])SDRAM6;
uint16_t(*DramPathDataUi10)[10] = (uint16_t(*)[10])SDRAM6;
#define SDRAM10	(SDRAM6 + 20100)

int *TraceData = (int*)SDRAM10;				// トレースデータ 1200 * 4 byte = 4800
#define SDRAM11 (SDRAM10 + 4800)

int32_t* RescanData = (int32_t*)SDRAM11;	//スタイラス補正用 1200 * 4 byte = 4800
#define SDRAM12	(SDRAM11 + 4800)

int8_t* RescanCount = (int8_t*)SDRAM12;			//スタイラス補正用 1200 * 1 byte = 1200
#define SDRAM13	(SDRAM12 + 1200)

int *ThickDataUp = (int*)SDRAM13;				//厚み上 1200 * 4 byte = 4800
#define SDRAM14	(SDRAM13 + 4800)

int * ThickDataDn = (int*)SDRAM14;				//厚み下 1200 * 4 byte = 4800
#define SDRAM15 (SDRAM14 + 4800)

int16_t(*ThickDataUpDn)[3] = (int16_t(*)[3])SDRAM15;//厚み上1000,厚み下1000,Shape1000 =1000*3*2 = 6000   20261005
#define SDRAM16	(SDRAM15 + 6000)					// 厚みはsigned short(-32,768～32,767)  Shapeはunsigned short 

uint16_t* ShapeMaterialTmp = (uint16_t*)SDRAM16;	//ShapeデータをQtから受信するときの一時バッファ  1000 * 2 byte = 2000
#define SDRAM17	(SDRAM16 + 2000)					//とマテリアルデータをQtに送信するときの一時バッファ を共有しているので注意

//★通信で受信した uint16_t のパスデータをintに展開 (1001* 4 * 9) 
int32_t (*DramPathDataInt)[9] = (int32_t(*)[9])SDRAM17;
#define SDRAM18	(SDRAM17 + 36100)

int* sdramEnd = (int*)SDRAM18;					//SDRAMの最後

//ツールパスのデータ型(配列の要素数)
enum toolPathType PathDataType;

//Shapeデータが存在する
bool ShapeDataExists;

//Valueパラメータの実態
float valueData[Value_COUNT];

//スピンドル回転指示(rpm)
int AC_MotorSpeed = 0;

//砥石のマニュアルキャリブレーションするときはTrue
bool ManualStoneCalib = false;

//砥石のキャリブレーション確認をするとき=true
bool StoneCalibCheck = false;
//砥石のキャリブレーション確認を実際のレンズでするとき=true
bool StoneCalibCheckLens = false;
//砥石のキャリブレーション確認を実際のレンズでするときの 半径、上厚み、下厚み(mm)
double TraceTestRR, TraceTestUp, TraceTestDown;

/// <summary>
///Valueパラメータのデフォルト値
///	パラメータをステップからmmに変更、BとCはフルステップ換算 20250108(逓倍見直し)
/// </summary>
float valueDataDefault[Value_COUNT] = {
	  0.0,		//ValueTemp
	//アライメント値
	  -0.9,		//AlgnXis 原点位置との差 mm -0.9 -> 20
	  1.29,		//AlgnZis 原点位置との差 mm 1.29 -> 26
	   10,		//AlgnBis ※使っていない
	 2105,		//AlgnTis アームが直角になるときのT軸Step 2105
	    0,		//AlgnLis ※使っていない
	 25.0,		//AlgnJigRad  ジグの半径mm
	 2.45,		//AlgnJigThic ジグの厚みmm
	  3.0,		//AlgnXmagin  Algn開始時、治具端面と刃物端面の空白 mm
	 2941,		//AlgnTrcXp   トレースAlgn(ジグでアーム直角のX位置) これは暫定です
	 13.685,	//AlgnThiZup  厚みAlgn上（レンズ頂点のZ位置mm ジグ補正済み）	
	 39.995,	//AlgnThiZdn  厚みAlgn下（レンズ頂点のZ位置mm ジグ補正済み）
	 3752,      //AlgnChuck レンズ厚み0の時のチャック位置
	//ヤゲン砥石の位置(暫定でおいとく)
	  70,		//AlignBaseXis（原点からヤゲン砥石までのX初期設定 70mm）
	  26,		//AlignBaseZis（原点からヤゲン砥石までのZ初期設定 26mm）
	  20,		//OriginBis Step
	   0,		//OriginTis
	   0,		//OriginLis
	//初期時の各軸の位置 mm
	  15.0,		//StandbyXis
	  30.0,		//StandbyZis
	  0,		//StandbyTmp1
	  0,		//StandbyTmp2
	  0,		//StandbyTmp3
	 //軸の限界
	 55.5,		//MaxXis	mm
	 -2.0,		//MinXis	mm
	 71.5,		//MaxZis	mm
	 -2.0,		//MinZis	mm
		0,		//MaxBis	step
		0, 		//MinBis	step
	 50.0,		//MaxTis	mm
	 -1.0,		//MinTis	mm
	 20.0,		//MaxLis	mm
	 -1.0,		//MinLis	mm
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
		//砥石選択                  Qtのenum			意味	
		1,   	//Wheel1_Select		WheelPlasticRough,  Plastic Roughing
		1,   	//Wheel2_Select		WheelGlassRough,    Glass Roughing
		1,   	//Wheel3_Select		WheelFinishBevel,   Finish: V bevel
		1,   	//Wheel4_Select		WheelFinishFlat,    Finish: Flat
		1,   	//Wheel5_Select		WheelPolishBevel,   Polish: V bevel
		1,   	//Wheel6_Select		WheelPolishFlat,    Polish: Flat
		1,   	//Wheel7_Select		WheelGroove,        Groove
		1,   	//Wheel8_Select		WheelSafetyLower,   Safety: Lower 前（フロント）
		1,   	//Wheel9_Select		WheelSafetyUpper    Safety: Upper 後ろ（リア）
		//砥石の半径(mm)
		63.262,	//Wheel1_Radius
		57.762, //Wheel2_Radius
		53.000, //Wheel3_Radius
		52.080, //Wheel4_Radius
		58.000, //Wheel5_Radius
		57.250, //Wheel6_Radius
		51.225,	//Wheel7_Radius
		46.010,	//Wheel8_Radius
		46.010,	//Wheel9_Radius
		//砥石のX方向(mm) ★X原点から砥石端面までの距離★
		70.00, 	//Wheel1_Xoffset	Plastic Roughing
		69.00, 	//Wheel2_Xoffset	Glass Roughing
		71.00, 	//Wheel3_Xoffset	Finish: V bevel
		69.00, 	//Wheel4_Xoffset	Finish: Flat
		70.00, 	//Wheel5_Xoffset	Polish: V bevel
		70.00, 	//Wheel6_Xoffset	Polish: Flat
		69.00,	//Wheel7_Xoffset	Groove
		70.00, 	//Wheel8_Xoffset	Safety: Lower
		70.00, 	//Wheel9_Xoffset	Safety: Upper
		//砥石のZ方向(mm) ★Zがこの位置でレンズ頂点と砥石端面が同じになる☆ジグ台座の違い(0.4mm)を含んでいる☆
		58.58,	//Wheel1_Zoffset	Plastic Roughing
		42.00,	//Wheel2_Zoffset	Glass Roughing
		28.08,	//Wheel3_Zoffset	Finish: V bevel
		22.98,	//Wheel4_Zoffset	Finish: Flat
		45.00, 	//Wheel5_Zoffset	Polish: V bevel
		41.00,	//Wheel6_Zoffset	Polish: Flat
		14.90, 	//Wheel7_Zoffset	Groove 
		-1.04,	//Wheel8_Zoffset	Safety: Lower(表面)
		 1.70,	//Wheel9_Zoffset	Safety: Upper(裏面) 2.90
		//砥石の回転数(rpm)
		2400,   	//Wheel1_Speed
		2400,   	//Wheel2_Speed
		3600,   	//Wheel3_Speed
		3600,   	//Wheel4_Speed
		3600,   	//Wheel5_Speed
		3600,   	//Wheel6_Speed
		3600,   	//Wheel7_Speed
		3600,   	//Wheel8_Speed
		3600,   	//Wheel9_Speed
		//寸法系
		100,        // SafetyB_SizeS,  //面取り小のサイズ(um)
		300,        // SafetyB_SizeL,  //面取り大のサイズ(um)
		1000,       // Finish_Depth,   //仕上げの切込み量(um)
		4000,       // Fiinsh2Threshold, //仕上げを2回にするときのレンズ最大厚み閾値(um)
		2000,       // ThicMargin  厚み測定の余白(um)
		0,          // Size_Temp3,
		//#define系
		1,			//EnableInverter
		1,			//EnablePump
		1,			//EnableMTrace
		1,			//EnableTTrace
		0,          //SafetyFrontOnly
		0,          //SafetyRearOnly
};


//砥石名
const char StoneName[][22] = {
	"Plastic Roughing",
	"Glass Roughing",
	"Finish:V bevel",
	"Finish:Flat",
	"Polish:V bevel",
	"Polish:Flat",
	"Groove",
	"Safety:Lower(Front)",
	"Safety:Upper(Rear)",
};

/// Valueデータ名称
const char ValueDataName[][25] = {
	"ValueTemp",
	//アライメント
	"AlgnXis_",
	"AlgnZis_",
	"AlgnBis",
	"AlgnTis",
	"AlgnLis",
	"AlgnJigRad",
	"AlgnJigThic",
	"AlgnXmagin",
	"AlgnTrcXp",
	"AlgnThiZup",
	"AlgnThiZdn",
	"AlgnChuck",   //レンズ厚み0の時のチャック位置
	//原点位置(mm)
	"AlignBaseXis",	//削除予定だが暫定でおいとく)
	"AlignBaseZis",	//削除予定だが暫定でおいとく)
	"OriginBis",
	"OriginTis",
	"OriginLis",
	//スタンバイ位置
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
	"ThicMargin",		//厚み測定の余白(um)
	"Size_Temp3",
	//#define系
	"EnableInverter",
	"EnablePump",
	"EnableMTrace",
	"EnableTTrace",
	"SafetyFrontOnly",  //Front面取りだけする
	"SafetyRearOnly",  //Rear面取りだけする
	""	//最後はサイズ0の文字列にする
};


/// <summary>
/// Valueパラメータをセットする
/// </summary>
/// <param name="id"></param>
/// <param name="value"></param>
void SetValueData(int id, float value)
{
	valueData[id] = value;
	//ラスパイに送信
	RpiSendValueData(id, value);
}

/// <summary>
/// Valueパラメータを読み出す
/// </summary>
/// <param name="id"></param>
/// <returns></returns>
float ReadValueData(int id)
{
	float val = valueData[id];
	return val;
}

/// <summary>
/// Valueパラメータのデフォルトを読み出す
/// </summary>
/// <param name="id"></param>
/// <returns></returns>
float ReadValueDataDefault(int id)
{
	float val = valueDataDefault[id];
	return val;
}

/// <summary>
/// 移動平均 （入力と出力バッファを同じにする場合は形状確認すること）
/// ★移動平均は"基本"ホスト側で行うこととする★ 20261109
/// </summary>
/// <param name="src">入力配列</param>
/// <param name="dst">出力配列</param>
/// <param name="with">移動平均の長さ(偶数のこと)、0ならしない</param>
void simplLPF(int len, int src[], int dst[], int with)
{
	int i, j, pp1, pp2;
	int rbf;
	int avewidth;

	if (with == 0)
	{
		for (i = 0; i < len; ++i)
		{
			dst[i] = src[i];
			//	DebugPrint("%4d,%4d,%4d\n", i, src[i], dst[i]);
		}
		return;
	}
	avewidth = with / 2;
	for (i = 0; i < len; ++i)
	{
		rbf = 0;
		//現在よりAVEWIDTH個前の値から現在までの平均を算出
		for (j = 0; j < avewidth; ++j)
		{
			pp1 = i - j;
			if (pp1 < 0)
			{
				pp1 = pp1 + len;
			}
			rbf += src[pp1];  //加算
		}
		//現在+1よりAVEWIDTH個後ろの値から現在までの平均を算出
		for (j = 1; j < avewidth + 1; ++j)
		{
			pp2 = i + j;
			if (pp2 >= len)
			{
				pp2 = pp2 - len;
			}
			rbf += src[pp2];  //加算
		}
		// 割る
		dst[i] = rbf / with;
	}
}

/**
 * 半径データの配列を指定したポイント数だけ回転させる関数
 *
 * @param inR     半径データの配列（要素数1000）
 * @param tmpR    テンポラリ配列
 * @param shift   回転させるポイント数（プラスなら時計回り、マイナスなら反時計回り）
 * @param len     データ長
 */
void RotateShape(int* inR, int* tmpR, int shift, int len) 
{
	// 1000以上の値や負の値が渡されても安全に処理できるように正規化（0?999の範囲にする）
	shift = ((shift % len) + len) % len;

	if (shift == 0) {
		return; // 回転不要
	}
	for (int i = 0; i < len; i++) {
		int new_index;
		if (shift > 0) {
			// 時計回り：インデックスを後ろにずらす
			new_index = (i + shift) % len;
		}
		else {
			// 反時計回り：インデックスを前にずらす
			new_index = (i - shift + len) % len;
		}
		tmpR[new_index] = inR[i];
	}
	// 計算結果を元の配列に書き戻す
	memcpy(inR, tmpR, len * sizeof(int));
}


