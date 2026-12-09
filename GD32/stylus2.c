// stylus2.c //

#include <stdint.h>
#include <math.h>
#include "common.h"
//#include "mecha.h"
//#include "motor.h"
//#include "MyFunc.h"
//#include "Testcmd.h"
//#include "Rpicmd.h"
//#include "chuck.h"
//#include "Job.h"

#define ScanAngle			1200
#define	StylusRadius		2000	//スタイラス棒の半径(um)
#define	SlopeCheckWidth		4
#define	Move_Step			1


//
//	stylus revise move
//
static void sr_move(int* sourceData, int move_cp)
{
#define	Pi	3.1415926535897932
#define	COEF_A	(0.9 * (ScanAngle / SlopeCheckWidth) / (2 * 2 * Pi))
#define	COEF_B	(StylusRadius * ScanAngle / (2 * Pi))

	float fai;
	float size_adjust;	// 大きさの補正値
	float angle_shift;	// 角度の補正値
	int angle;      	// 角度

	//	傾きを求める。
	fai = atan((sourceData[move_cp + SlopeCheckWidth] - sourceData[move_cp - SlopeCheckWidth]) * COEF_A / sourceData[move_cp]);

	//	大きさの補正値を求める。
	size_adjust = (1 - cos(fai)) * StylusRadius;

	//	角度の補正値を求める。
	angle_shift = sin(fai) * COEF_B / sourceData[move_cp];

	//	補正した角度に補正した大きさを積算する。
	angle = ((float)move_cp + angle_shift);
	if (0 <= angle && angle < ScanAngle)
	{
		RescanData[angle] += sourceData[move_cp] + size_adjust;
		RescanCount[angle] += 1;
	}
}

//
//	stylus revise link
//
static void sr_link(void)
{
	int link_np, link_lp;
	int diff, i;

	for (link_np = 0; link_np < ScanAngle; link_np += 1)
	{
		if (RescanCount[link_np] > 0)
		{
			RescanData[link_np] = (RescanData[link_np] + RescanCount[link_np] / 2)
				/ RescanCount[link_np];
			break;
		}
	}

	while (link_np < ScanAngle)
	{
		link_lp = link_np;
		for (link_np += 1; link_np < ScanAngle; link_np += 1)
		{
			if (RescanCount[link_np] > 0)
			{
				RescanData[link_np] = (RescanData[link_np] + RescanCount[link_np] / 2)
					/ RescanCount[link_np];
				diff = link_np - link_lp;
				for (i = 1; i < diff; i += 1)
				{
					RescanData[link_lp + i] = (RescanData[link_lp] * (diff - i) +
						RescanData[link_np] * i + diff / 2) / diff;
				}
				break;
			}
		}
	}
}


/// <summary>
/// スタイラス補正（1200ポイント固定）
/// ★入力データと出力データは同じポインタでOK
/// ★最初と最後の欠損しているデータは入力データで補う
/// </summary>
/// <param name="destinationData">出力データ</param>
/// <param name="sourceData">入力データ</param>
void stylus_revise(int* destinationData, int* sourceData)
{
	const int save_c = 30;
	int startAllay[save_c];
	int endAllay[save_c];
	int i, j;

	//最初と最後の10データを保存
	for (i = 0; i < save_c; ++i) {
		startAllay[i] = sourceData[i];
	}
	for (i = ScanAngle - save_c, j = 0; i < ScanAngle; ++i, ++j) {
		endAllay[j] = sourceData[i];
	}

	//変数初期化
	for (i = 0; i < ScanAngle; i += 1) {
		RescanData[i] = 0;
		RescanCount[i] = 0;
	}

	for (i = SlopeCheckWidth; i < ScanAngle - SlopeCheckWidth; i += Move_Step)
	{
		sr_move(sourceData, i);
	}

	//結果データの0チェックをするので0にしとく
	for (i = 0; i < ScanAngle; i += 1) {
		destinationData[i] = 0;
	}

	sr_link();

	for (i = 0; i < ScanAngle; i += 1)
	{
		destinationData[i] = RescanData[i];
	}

	//欠損した部分を仮修復
	for (i = 0; i < save_c; ++i) {
		if (destinationData[i] == 0) {
			destinationData[i] = startAllay[i];
		}
		else {
			break;
		}
	}
	for (i = ScanAngle - 1, j = save_c - 1; i > ScanAngle - save_c; --i, --j) {
		if (destinationData[i] == 0) {
			destinationData[i] = endAllay[j];
		}
		else {
			break;
		}
	}
	////スタイラス棒のサイズをマイナスする
	//for (i = 0; i < ScanAngle; i += 1) {
	//	destinationData[i] -= StylusRadius;
	//}
}

