#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "Job.h"

#include "Job.h"
#include "MyFunc.h"
#include "common.h"
#include "Testcmd.h"
#include "Rpicmd.h"
#include "mecha.h"
#include "motor.h"
#include "Inverter.h"
#include "stylus2.h"
#include "chuck.h"

void JobTrace(bool); //関数の型宣言

int JobId;				//JOBの実行番号（どの処理か）
//int JobState;			//JOBの状態 外部から制御できるようにグローバル変数
int JobCutState;
int JobAlgnState;
int JobTraceState;
int JobThickTrcState;

int StopFlag;			//停止フラグ
int TraceAlignment;		//トレースアライメントの時:1、テスト:2
int WheelSelect;		//砥石選択 0-8
bool MaterialTraceAuto;	//マテリアルトレースをAutoで実行するとき true
static char message[80];	//エラーメッセージ
double StalTabelX[40], StalTabelZ[40];

//CCMRAMを使う
#ifdef __attribute__  //gd32f4xx_fmc.hで__attribute__が無効にされているので有効にする
#undef __attribute__
#endif

int buffTmp[FULL_DATA_LEN + 1] __attribute__((section(".ccmram"))); //CCMRAM  最大64kbyte

//int NumberOfCut = 1;		//規定で何回削りか？ これはCUTT コマンドの引数で決まる
//int CutLapCount = 1;		//何回目の切削か？

//切削アプローチ変数
#if false
int	FirstCutTable[5][3];	//切り込み量テーブル MAX 5回切込み X  X軸、Y軸、時間
#else
struct cutApproach CutApproach[4];
#endif

//===== 粗N回（RoughMulti）ストリーミング用 =====
volatile int RoughPassTotal = 0;		//粗の総周回数 N
volatile int RoughPassRecv = 0;			//最後に受信した周回番号
volatile bool RoughNextRxFlg = false;	//次周回データの受信完了（Rpicmd→Job）
volatile int RoughLapReady = 0;			//展開済みの最大周回番号（Job→割込み）
volatile int RoughLapStarted = 0;		//割込みが開始した周回番号（割込み→Job）
static int RoughLapNotified = 0;		//TPATH_NEXTを送った周回番号
static bool RoughWaitTiming = false;	//割込みが次周回待ちで止まっている時間を計測中
static int RoughWaitStart = 0;
static bool RoughStreamError = false;	//次周回が来なかった/順番が違う → エラー停止

//===== 仕上げ/鏡面 N回（FinishMulti）=====
int FinishPassTotal = 1;	//N
int FinishPassStepUm = 0;	//d (um)

//===== 給水（ポンプ）の周回ごとの切り替え =====
int CutWaterMode = -1;			//-1=従来(ずっと給水) / 0..3 = bit0:途中の周回 bit1:最後の周回
volatile int CutLapNow = 0;		//割込みが今切削している周回（割込み→Job）
static int PumpLapApplied = -1;	//ポンプを決めた周回
#define ROUGH_NEXT_TIMEOUT_MS	5000	//割込みが次周回待ちで止まってからのタイムアウト(ms)

//===== デバッグ: 加工中のメインループ監視 =====
// 1をセットすると、切削中(CUT_MECHA_IS_NEXT)に1秒ごとに
//   [LOOP] n=メインループ回数/秒  maxGap=ループ間の最大間隔(us)  pps=割込み速度
// をデバッグポートに出す。maxGap が 11000us(旧基板の受信バッファ128byte分)より十分小さければ受信は取りこぼさない。
// ※common_timer は TIMER0 割込みで進むので、maxGap の分解能は割込み周期（切削中 600us 以上）になる
#define LOOP_MONITOR	1
#if LOOP_MONITOR
static void JobLoopMonitor(bool active)
{
	static bool running = false;
	static int winStart, last;
	static uint32_t loops;
	static int maxGap;
	int now = common_timer;
	if (!active) { running = false; return; }
	if (!running) {
		running = true;
		winStart = last = now;
		loops = 0;
		maxGap = 0;
		return;
	}
	++loops;
	int gap = now - last;
	if (gap > maxGap) maxGap = gap;
	last = now;
	if ((now - winStart) >= TIMEms(1000)) {
		fprintf(stdout, "[LOOP] n=%lu/s maxGap=%dus pps=%lu\n",
			(unsigned long)loops, maxGap, (unsigned long)BaseIntervalRead());
		//表示にかかった時間を次の窓に入れない
		winStart = last = common_timer;
		loops = 0;
		maxGap = 0;
	}
}
#endif


/// <summary>
/// データを1000ポイントから4800 or 1200ポイントに拡張する
/// 方法：1000を48 or12倍にして(48000 or 12000)から 1/10に間引く
/// ★入力と出力は同じ配列でも可能
/// </summary>
/// <param name="inArray">入力配列(1000)</param>
/// <param name="outArray">出力配列(4800)</param>
/// <param name="outLen">1200 or 4800</param>
void DataExpand(int inArray[], int outArray[], int outLen)
{
	int expand;
	
	expand = outLen / 100;

	//元データを12 or 48倍する
	for (int i = 0; i < PATH_DATA_LEN; ++i)
	{
		//内容はそのままで12 or 48倍に拡張
		for (int k = 0; k < expand; ++k)
		{
			tmpArray[i * expand + k] = inArray[i];
			//	fprintf(stdout, "%d, %d\r\n", i * divV + k, tmpArray[i * divV + k]);
		}
	}
	//それを1/10に間引く
	for (int i = 0, j = 0; i < outLen; ++i, j = i * 10) {
		outArray[i] = tmpArray[j];
	}
}


/// <summary>
/// 1000ポイントのデータを4800に拡張する ★未使用★
/// </summary>
/// <param name="inArray"></param>
/// <param name="outArray"></param>
/// <param name="mode"></param>
void ToolPassExpand(int inArray[], int outArray[], bool mode)
{
	const int inLen = 1000;
	const int outLen = 4800;
	const int expand = 48;
	int   len = 0;

	//元データを48倍する
	for (int i = 0; i < inLen; ++i)
	{
		//内容はそのままで48倍に拡張
		for (int k = 0; k < expand; ++k)
		{
			tmpArray[i * expand + k] = inArray[i];
			++len;
		}
	}
	//それを1/10にする
	for (int i = 0, j = 0; i < outLen; ++i, j = i * 10) {
		outArray[i] = tmpArray[j];
	}
}


/// <summary>
/// 1200ポイントを1000ポイントに間引く
/// 入力と出力バッファは同じでOK
/// </summary>
/// <param name="inArray">入力データ</param>
/// <param name="outArray">出力データ</param>
void dataReduceSpl2(int inArray[], int outArray[])
{
	double interval = (double)TRACE_DATA_LEN / (double)PATH_DATA_LEN; // 1200/1000=1.2
	for (int i = 0; i < PATH_DATA_LEN; i++)
	{
		int j = (int)((double)i * interval);
		outArray[i] = inArray[j];
	}
}


/// <summary>
/// JOBメイン
/// </summary>
void JobMain(void)
{
	switch (JobId)
	{
		//ヤゲン切削
	case JID_BCUT:
		JobBevelCut();
		break;

		//アライメント
	case JID_STONE_ALIGN:
		JobStoneAlignment();
		break;

		//マテリアルトレース
	case JID_MTRACE:
		JobTrace(false);
		break;

		//形状トレース
	case JID_TRACE:
		JobTrace(true);
		break;

		//厚み測定
	case JID_THICK:
		JobThick();
		JobTrace(true); //厚み測定失敗したら形状測定するのでここでも回しておく
		break;

		//その他
	default:
		break;
	}
}


/** AI 作成 *****
 * @brief 2次元配列の指定した1軸分を均等にばらけさせる（列数可変）
 *        前の0を使う仕様（{0, 0, 0, 0, 8} → {2, 1, 2, 1, 2}）
 * @param first_elem 処理したい軸の先頭要素のアドレス（例: &table[0][0]）
 * @param size       配列の行数（4800）
 * @param stride     次の行までの要素数（table[4800][4] なら 4）
 */
void spread_steps_stride(int8_t* first_elem, int size, int stride) {
	if (first_elem == NULL || size <= 1 || stride <= 0) return;

	int start_idx = 0;

	for (int i = 0; i < size; i++) {
		// i行目の値には [i * stride] でアクセスする
		int8_t val = first_elem[i * stride];

		if (val != 0) {
			int span = i - start_idx + 1;
			int32_t total_steps = val;

			if (span > 1) {
				int32_t prev_val = 0;
				for (int j = 1; j <= span; j++) {
					int32_t curr_val;
					if (total_steps >= 0) {
						curr_val = (total_steps * j + span / 2) / span;
					}
					else {
						curr_val = (total_steps * j - span / 2) / span;
					}

					int32_t step = curr_val - prev_val;
					first_elem[(start_idx + j - 1) * stride] = (int8_t)step;
					prev_val += step;
				}
			}
			start_idx = i + 1;
		}
	}
}

/// <summary>
/// 粗N回(RoughMulti) 1周分の展開
/// DramPathDataInt[0..1000][0..2] (X,Z,T) を ToolPathStepX/Z/T の列 col と CutApproach[1 + col] に展開する
/// ★切削中に呼ばれるので、割込みが使っていない列(col)だけを書くこと★
/// Z の符号は粗2回/粗3回と同じ (lastSpZ - diffZ) にして、今の2回/3回と同じ動きにする
/// </summary>
bool JobCutPrepareRoughLap(int col)
{
	int startD;
	int totalCheck;
	struct cutApproach* ap = &CutApproach[1 + col];

	ap->approachX = DramPathDataInt[1][0] + TOOL_PATH_ADJ;	//X(メカアプローチ)
	ap->approachZ = DramPathDataInt[1][1];					//Z(メカアプローチ)
	ap->approachT = DramPathDataInt[0][2];					//T(メカアプローチ) ms
	ap->differenX = DramPathDataInt[0][0] - DramPathDataInt[1][0];	//X差分（前周回の終点→この周回の始点）
	int apploachSpX = X_FEEDum(ap->approachX);	//Stepに換算
	int apploachSpZ = Z_FEEDum(ap->approachZ);	//Stepに換算

	//X軸///////////////////////////////////
	for (int i = 0; i < PATH_DATA_LEN; ++i) {
		buffTmp[i] = DramPathDataInt[i + 1][0] + TOOL_PATH_ADJ;
	}
	startD = buffTmp[0];
	DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
	buffTmp[FULL_DATA_LEN] = startD;
	totalCheck = 0;
	for (int pp = 0, lastSpX = 0; pp < FULL_DATA_LEN; ++pp) {
		int diffX = apploachSpX - X_FEEDum(buffTmp[pp]);
		if (pp == 0) ToolPathStepX[pp][col] = 0;
		else         ToolPathStepX[pp][col] = (diffX - lastSpX);
		lastSpX = diffX;
		totalCheck += ToolPathStepX[pp][col];
	}
	if (totalCheck != 0) DebugPrint("\n!!!!!!!!!!!!!!![X]RoughMulti col:%d %d !!!!!!!!!!!!!\n", col, totalCheck);
	spread_steps_stride(&ToolPathStepX[0][col], FULL_DATA_LEN, PATH_4800_TABLE_SIZE);

	//Z軸///////////////////////////////////
	for (int i = 0; i < PATH_DATA_LEN; ++i) {
		buffTmp[i] = DramPathDataInt[i + 1][1];
	}
	startD = buffTmp[0];
	DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
	buffTmp[FULL_DATA_LEN] = startD;
	totalCheck = 0;
	for (int pp = 0, lastSpZ = 0; pp < FULL_DATA_LEN; ++pp) {
		int diffZ = apploachSpZ - Z_FEEDum(buffTmp[pp]);
		if (pp == 0) ToolPathStepZ[pp][col] = 0;
		else         ToolPathStepZ[pp][col] = (lastSpZ - diffZ);	//粗2回/3回と同じ符号
		lastSpZ = diffZ;
		totalCheck += ToolPathStepZ[pp][col];
	}
	if (totalCheck != 0) DebugPrint("\n!!!!!!!!!!!!!!![Z]RoughMulti col:%d %d !!!!!!!!!!!!!\n", col, totalCheck);
	spread_steps_stride(&ToolPathStepZ[0][col], FULL_DATA_LEN, PATH_4800_TABLE_SIZE);

	//T軸///////////////////////////////////
	for (int i = 0; i < PATH_DATA_LEN; ++i) {
		buffTmp[i] = DramPathDataInt[i + 1][2] * 10;	//元データの精度を1/10にしたのでここで10倍する
	}
	DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
	for (int pp = 0; pp < FULL_DATA_LEN; ++pp) {
		ToolPathStepT[pp][col] = buffTmp[pp];
	}
	return true;
}

/// <summary>
/// 切削前処理
/// </summary>
/// <returns></returns>
bool JobCutPrepare()
{ 
	int lastSpX;
	int lastSpZ;
	int startD;
	int totalCheck;
	//メモリクリア（なくてもOK）
	memset(buffTmp, 0, sizeof(int) * FULL_DATA_LEN +1);

	//粗N回(RoughMulti)は1周目だけをここで展開する。2周目以降は切削中に JobRoughStream() で展開
	if (PathDataType == RoughMulti) {
		CutApproach[0].approachX = DramPathDataInt[0][0] + TOOL_PATH_ADJ;	//X(JOBアプローチ)
		CutApproach[0].approachZ = DramPathDataInt[0][1];					//Z(JOBアプローチ)
		JobCutPrepareRoughLap(ROUGH_LAP_COL(1));
		RoughNextRxFlg = false;
		RoughLapStarted = 0;
		RoughLapNotified = 0;
		RoughWaitTiming = false;
		__sync_synchronize();
		RoughLapReady = 1;
		DebugPrint("RoughMulti: pass 1/%d ready\n", RoughPassTotal);
		return true;
	}

	//DramPathDataInt[][]をCutApproach[]に配置する
	//1st JOB
	CutApproach[0].approachX = DramPathDataInt[0][0] + TOOL_PATH_ADJ;	//X(JOBアプローチ) 
	CutApproach[0].approachZ = DramPathDataInt[0][1];					//Z(JOBアプローチ)
//	CutApproach[0].approachT = DramPathDataInt[0][2];					//T(JOBアプローチ) 使わない
	//1st メカ
	CutApproach[1].approachX = DramPathDataInt[1][0] + TOOL_PATH_ADJ;	//X(1stメカアプローチ)
	CutApproach[1].approachZ = DramPathDataInt[1][1];					//Z(1stメカアプローチ)
	CutApproach[1].approachT = DramPathDataInt[0][2];					//T(1stメカアプローチ)
	CutApproach[1].differenX = DramPathDataInt[0][0] - DramPathDataInt[1][0];  //X1差分
	//ポリッシュは2ラップ以降は自分で作る
	if (PathDataType == Polish) {
		CutApproach[2].approachX = CutApproach[1].approachX + 
											POLOSH_ALLOWANCE;	//X(2ndメカアプローチ) 取り代 * 1
		CutApproach[2].approachZ = CutApproach[1].approachZ;	//Z(2ndメカアプローチ)
		CutApproach[2].approachT = CutApproach[1].approachT;	//T(2ndメカアプローチ)
		CutApproach[2].differenX = POLOSH_ALLOWANCE;  //X2差分
		//3rd メカ
		CutApproach[3].approachX = CutApproach[1].approachX +
						POLOSH_ALLOWANCE + POLOSH_ALLOWANCE;	//X(2ndメカアプローチ) 取り代 * 2 
		CutApproach[3].approachZ = CutApproach[1].approachZ;	//Z(3rdメカアプローチ)
		CutApproach[3].approachT = CutApproach[1].approachT;	//T(3rdメカアプローチ)
		CutApproach[3].differenX = POLOSH_ALLOWANCE;  //X3差分
	}
	else {
		//2nd メカ
		CutApproach[2].approachX = DramPathDataInt[1][3] + TOOL_PATH_ADJ;	//X(2ndメカアプローチ)
		CutApproach[2].approachZ = DramPathDataInt[1][4];					//Z(2ndメカアプローチ)
		CutApproach[2].approachT = DramPathDataInt[0][5];					//T(2ndメカアプローチ)
		CutApproach[2].differenX = DramPathDataInt[0][3] - DramPathDataInt[1][3];  //X2差分
		//3rd メカ
		CutApproach[3].approachX = DramPathDataInt[1][6] + TOOL_PATH_ADJ;	//X(3rdメカアプローチ)
		CutApproach[3].approachZ = DramPathDataInt[1][7];					//Z(3rdメカアプローチ)
		CutApproach[3].approachT = DramPathDataInt[0][8];					//T(3rdメカアプローチ)
		CutApproach[3].differenX = DramPathDataInt[0][6] - DramPathDataInt[1][6];  //X3差分
	}

	//仕上げ/鏡面N回: 1周目は 形 + (N-1)*d の位置。2周目以降は d ずつ寄せる（Finish2nd と同じ考え方）
	if (PathDataType == FinishMulti) {
		if (FinishPassTotal < 1) FinishPassTotal = 1;
		if (FinishPassStepUm < 0) FinishPassStepUm = 0;
		int off1 = (FinishPassTotal - 1) * FinishPassStepUm;
		CutApproach[0].approachX += off1;	//JOBアプローチも外側へ
		CutApproach[1].approachX += off1;	//1周目の切削開始位置
		CutApproach[2].approachX = CutApproach[1].approachX - FinishPassStepUm;
		CutApproach[2].approachZ = CutApproach[1].approachZ;
		CutApproach[2].approachT = CutApproach[1].approachT;
		CutApproach[2].differenX = FinishPassStepUm;	//周回の間に寄せる量
		DebugPrint("FinishMulti: N=%d d=%dum first offset=%dum\n", FinishPassTotal, FinishPassStepUm, off1);
	}

	int apploachSpX2 = X_FEEDum(CutApproach[1].approachX);	//Stepに換算
	int apploachSpZ2 = Z_FEEDum(CutApproach[1].approachZ);	//Stepに換算
	int apploachSpX3 = X_FEEDum(CutApproach[2].approachX);	//Stepに換算
	int apploachSpZ3 = Z_FEEDum(CutApproach[2].approachZ);	//Stepに換算
	int apploachSpX4 = X_FEEDum(CutApproach[3].approachX);	//Stepに換算
	int apploachSpZ4 = X_FEEDum(CutApproach[3].approachZ);	//Stepに換算

	//１回切削パスの展開（ポリッシュも含む）
	//★FinishMulti も同じ: 列0に1周分を作り、全周回で使い回す（X の位置ずれは差分なので打ち消される）
	if (PathDataType == Rough1st || PathDataType == Finish1st || PathDataType == Polish || PathDataType == FinishMulti) {
		{	
			//データを4800に展開
			for (int i = 0; i < PATH_DATA_LEN; ++i) {
				buffTmp[i] = DramPathDataInt[i + 1][0] + TOOL_PATH_ADJ;
			}
			startD = buffTmp[0];
			DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
			buffTmp[FULL_DATA_LEN] = startD;	//4800番目には0番目を入れる 
			totalCheck = 0;
			for (int pp = 0, lastSpX = 0; pp < FULL_DATA_LEN; ++pp) {
				int tmpumX = buffTmp[pp];				//X現在位置読み出し(パスデータはum)
				int tmpStepX = X_FEEDum(tmpumX);		// um -> step変換
				int diffX = apploachSpX2 - tmpStepX;		//X2との差分Step (a)
			//	ToolPathStepX[pp][0] = (diffX - lastSpX);	//               (b)
				if (pp == 0) ToolPathStepX[pp][0] = 0;
				else         ToolPathStepX[pp][0] = (diffX - lastSpX);
				lastSpX = diffX;	//前回の現在位置を保存
				totalCheck += ToolPathStepX[pp][0];
			}
			if(totalCheck != 0) DebugPrint("\n!!!!!!!!!!!!!!![X]PathDataType:%d %d !!!!!!!!!!!!!\n", PathDataType, totalCheck);
			//Xステップをばらけさせる===========//
			spread_steps_stride(&ToolPathStepX[0][0], FULL_DATA_LEN, PATH_4800_TABLE_SIZE);

			//Z軸///////////////////////////////////
			//データを4800に展開
			for (int i = 0; i < PATH_DATA_LEN; ++i) {
				buffTmp[i] = DramPathDataInt[i + 1][1];
			}
			startD = buffTmp[0];
			DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
			buffTmp[FULL_DATA_LEN] = startD;	//20260902
			totalCheck = 0;
			for (int pp = 0, lastSpZ = 0; pp < FULL_DATA_LEN; ++pp) {//20260902
				int tmpumZ = buffTmp[pp];			//X現在位置読み出し(um)
				int tmpStepZ = Z_FEEDum(tmpumZ);
				int diffZ = apploachSpZ2 - tmpStepZ;		//Z2との差分Step (a)
			//	ToolPathStepZ[pp][0] = (diffZ - lastSpZ);	//               (b)
				if (pp == 0) ToolPathStepZ[pp][0] = 0;
			//	else         ToolPathStepZ[pp][0] = (diffZ - lastSpZ);
				else         ToolPathStepZ[pp][0] = (lastSpZ - diffZ);	//2026-12-05 fix: Z sign (approachZ = initZum + zUm) AI
				lastSpZ = diffZ;	//前回の現在位置を保存
				totalCheck += ToolPathStepZ[pp][0];
			}
			if (totalCheck != 0) DebugPrint("\n!!!!!!!!!!!!!!![Z]PathDataType:%d %d !!!!!!!!!!!!!\n", PathDataType, totalCheck);
			//Zステップをばらけさせる===========//
			spread_steps_stride(&ToolPathStepZ[0][0], FULL_DATA_LEN, PATH_4800_TABLE_SIZE);
			//T軸///////////////////////////////////
			//データを4800に展開
			for (int i = 0; i < PATH_DATA_LEN; ++i) {
				buffTmp[i] = DramPathDataInt[i + 1][2];  //※DramPathDataIntはuint16_tなのでここで10倍してはいけない
				buffTmp[i] = buffTmp[i] * 10;	 //元データの精度を1/10にしたのでここで10倍する
			}
			DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
			//はコピーするだけ
			for (int pp = 0; pp < FULL_DATA_LEN; ++pp) {
				ToolPathStepT[pp][0] = buffTmp[pp];
			}
			//*****ポリッシュは2ラップ以降は自動生成*******
			if (PathDataType == Polish) {
				//X,Z,Tの2周目,3周目は1周目をコピーするだけ
				for (int i = 0; i < FULL_DATA_LEN; ++i) {
					ToolPathStepX[i][1] = ToolPathStepX[i][2] = ToolPathStepX[i][0];	//X
					ToolPathStepZ[i][1] = ToolPathStepZ[i][2] = ToolPathStepZ[i][0];	//Z
					ToolPathStepT[i][1] = ToolPathStepT[i][2] = ToolPathStepT[i][0];	//T
				}
			}
		}
	}
	//溝掘り用パスの展開
	else if(PathDataType == Grooveing) {
		{	
			//X軸///////////////////////////////////
			//データを4800に展開
			for (int i = 0; i < PATH_DATA_LEN; ++i) {
				buffTmp[i] = DramPathDataInt[i + 1][0] + TOOL_PATH_ADJ;
			}
			startD = buffTmp[0];
			DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
			buffTmp[FULL_DATA_LEN] = startD;	//20260902
			totalCheck = 0;
			for (int pp = 0, lastSpX = 0; pp < FULL_DATA_LEN; ++pp) {//20260902
				int tmpumX = buffTmp[pp];					//X現在位置読み出し(パスデータはum)
				int tmpStepX = X_FEEDum(tmpumX);			// um -> step変換
				int diffX = apploachSpX2 - tmpStepX;		//X2との差分Step (a)
				if (pp == 0) ToolPathStepX[pp][0] = 0;
				else         ToolPathStepX[pp][0] = (diffX - lastSpX);
				lastSpX = diffX;	//前回の現在位置を保存
				totalCheck += ToolPathStepX[pp][0];
			}
			if (totalCheck != 0) DebugPrint("\n!!!!!!!!!!!!!!![X]PathDataType:%d %d !!!!!!!!!!!!!\n", PathDataType, totalCheck);
			//Xステップをばらけさせる===========//
			spread_steps_stride(&ToolPathStepX[0][0], FULL_DATA_LEN, PATH_4800_TABLE_SIZE);
			//2周目のXは1周目をそのままコピー
			for (int i = 0; i < FULL_DATA_LEN; ++i) {
				ToolPathStepX[i][1] = ToolPathStepX[i][0];
			}		
			//Z軸///////////////////////////////////
			//上と下で２回まわす
			for (int cnt = 0; cnt <= 1; ++cnt) {
				//データを4800に展開
				for (int i = 0; i < PATH_DATA_LEN; ++i) {
					if(cnt == 0) buffTmp[i] = DramPathDataInt[i + 1][1];
					else         buffTmp[i] = DramPathDataInt[i + 1][3]; //ここは変則なので注意★
				}
				startD = buffTmp[0];
				DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
				buffTmp[FULL_DATA_LEN] = startD;	//20260902
				totalCheck = 0;
				for (int pp = 0, lastSpZ = 0; pp < FULL_DATA_LEN; ++pp) {//20260902
					int tmpumZ = buffTmp[pp];			//X現在位置読み出し(um)
					int tmpStepZ = Z_FEEDum(tmpumZ);
					int diffZ = apploachSpZ2 - tmpStepZ;	//X2との差分Step (a)
					if (pp == 0) ToolPathStepZ[pp][cnt] = 0;
					else         ToolPathStepZ[pp][cnt] = (lastSpZ - diffZ);
					lastSpZ = diffZ;	//前回の現在位置を保存
					totalCheck += ToolPathStepZ[pp][0];
				}
				if (totalCheck != 0) DebugPrint("\n!!!!!!!!!!!!!!![Z]PathDataType:%d %d !!!!!!!!!!!!!\n", PathDataType, totalCheck);
				//Zステップをばらけさせる===========//	
				spread_steps_stride(&ToolPathStepZ[0][cnt], FULL_DATA_LEN, PATH_4800_TABLE_SIZE);
			}
			//T軸///////////////////////////////////
			//データを4800に展開
			for (int i = 0; i < PATH_DATA_LEN; ++i) {
				buffTmp[i] = DramPathDataInt[i + 1][2];  //※DramPathDataIntはuint16_tなのでここで10倍してはいけない
				buffTmp[i] = buffTmp[i] * 10;	 //元データの精度を1/10にしたのでここで10倍する
			}
			DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
			//2周目のTはコピーするだけ(1周目も2周目も同じ値)
			for (int i = 0; i < FULL_DATA_LEN; ++i) {
				ToolPathStepT[i][1] = ToolPathStepT[i][0] = buffTmp[i];
			}
		}
	}
	//粗2回切削パスの展開
	else if (PathDataType == Rough2nd) {
		{
			//=====２かい回す========================================================
			for (int cnt = 0; cnt <= 1; ++cnt) 
			{	//X軸///////////////////////////////////
				//データを4800に展開
				for (int i = 0; i < PATH_DATA_LEN; ++i) {
					if (cnt == 0) buffTmp[i] = DramPathDataInt[i + 1][0] + TOOL_PATH_ADJ;
					else  		  buffTmp[i] = DramPathDataInt[i + 1][3] + TOOL_PATH_ADJ;
				}
				startD = buffTmp[0];
				DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
				buffTmp[FULL_DATA_LEN] = startD;
				//基準ステップとの差分をToolPathStepX[]に展開
				for (int pp = 0, lastSpX = 0; pp < FULL_DATA_LEN; ++pp) {  //20260902
					int tmpumX = buffTmp[pp];					//X現在位置読み出し(パスデータはum)
					int tmpStepX = X_FEEDum(tmpumX);			// um -> step変換
					int diffX;
					if(cnt == 0) diffX = apploachSpX2 - tmpStepX;	//X2との差分Step (a)
					else         diffX = apploachSpX3 - tmpStepX;	//X3との差分Step (a)
					if (pp == 0) ToolPathStepX[pp][cnt] = 0;//   (b)
					else         ToolPathStepX[pp][cnt] = (diffX - lastSpX);
					lastSpX = diffX;	//前回の現在位置を保存
				}
				//Xステップをばらけさせる===========//
				spread_steps_stride(&ToolPathStepX[0][cnt], FULL_DATA_LEN, PATH_4800_TABLE_SIZE);
				//Z軸///////////////////////////////////
				//データを4800に展開
				for (int i = 0; i < PATH_DATA_LEN; ++i) {
					if (cnt == 0) buffTmp[i] = DramPathDataInt[i + 1][1];
					else          buffTmp[i] = DramPathDataInt[i + 1][4];
				}
				startD = buffTmp[0];
				DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
				buffTmp[FULL_DATA_LEN] = startD;	//20260902
				//基準ステップとの差分をToolPathStepZ[]に展開
				for (int pp = 0, lastSpZ = 0; pp < FULL_DATA_LEN; ++pp) { //20260902
					int tmpumZ = buffTmp[pp];			//X現在位置読み出し(um)
					int tmpStepZ = Z_FEEDum(tmpumZ);
					int diffZ;
					if (cnt == 0) diffZ = apploachSpZ2 - tmpStepZ;	//Z2との差分Step (a)
					else          diffZ = apploachSpZ3 - tmpStepZ;	//Z3との差分Step (a)
					if (pp == 0) ToolPathStepZ[pp][cnt] = 0;
					else         ToolPathStepZ[pp][cnt] = (lastSpZ - diffZ);
					lastSpZ = diffZ;	//前回の現在位置を保存
					//	DebugPrint("%d,%d,%d\n", cnt, pp, ToolPathStepZ[pp + cnt * FULL_DATA_LEN]);
				}
				//Zステップをばらけさせる===========//	
				spread_steps_stride(&ToolPathStepZ[0][cnt], FULL_DATA_LEN, PATH_4800_TABLE_SIZE);
				//T軸///////////////////////////////////
				//データを4800に展開
				for (int i = 0; i < PATH_DATA_LEN; ++i) {
					if (cnt == 0)   buffTmp[i] = DramPathDataInt[i + 1][2];  //※DramPathDataIntはuint16_tなのでここで10倍してはいけない
					else            buffTmp[i] = DramPathDataInt[i + 1][5];
					buffTmp[i] = buffTmp[i] * 10;	 //元データの精度を1/10にしたのでここで10倍する
				}
				DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
				//Tはコピーするだけ
				for (int i = 0; i < FULL_DATA_LEN; ++i) {
					ToolPathStepT[i][cnt] = buffTmp[i];
				}
			}
		}
	}
	//粗3回切削パスの展開
	else if (PathDataType == Rough3rd) {
		{
			for (int cnt = 0; cnt <= 2; ++cnt)
			{
				//X軸///////////////////////////////////
				//データを4800に展開
				for (int i = 0; i < PATH_DATA_LEN; ++i) {
					     if (cnt == 0)
						buffTmp[i] = DramPathDataInt[i + 1][0] + TOOL_PATH_ADJ;
					else if (cnt == 1)
						buffTmp[i] = DramPathDataInt[i + 1][3] + TOOL_PATH_ADJ;
					else // (cnt == 2)
						buffTmp[i] = DramPathDataInt[i + 1][6] + TOOL_PATH_ADJ;
				}
				startD = buffTmp[0];
				DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
				buffTmp[FULL_DATA_LEN] = startD;	//20260902

				//基準ステップとの差分をToolPathStepX[]に展開
				for (int pp = 0, lastSpX = 0; pp < FULL_DATA_LEN; ++pp) {  //20260902
					int tmpumX = buffTmp[pp];					//X現在位置読み出し(パスデータはum)
					int tmpStepX = X_FEEDum(tmpumX);			// um -> step変換
					int diffX;
					     if (cnt == 0)	diffX = apploachSpX2 - tmpStepX;//X2との差分Step (a)
					else if (cnt == 1)	diffX = apploachSpX3 - tmpStepX;//X3との差分Step (a)
					else /*cnt=2*/		diffX = apploachSpX4 - tmpStepX;//X3との差分Step (a)
					if (pp == 0) ToolPathStepX[pp][cnt] = 0;//   (b)
					else         ToolPathStepX[pp][cnt] = (diffX - lastSpX);
					lastSpX = diffX;	//前回の現在位置を保存
				}
				//Xステップをばらけさせる===========//
				spread_steps_stride(&ToolPathStepX[0][cnt], FULL_DATA_LEN, PATH_4800_TABLE_SIZE);

				//Z軸///////////////////////////////////
				//データを4800に展開
				for (int i = 0; i < PATH_DATA_LEN; ++i) {
					     if (cnt == 0)
						buffTmp[i] = DramPathDataInt[i + 1][1];
					else if (cnt == 1)
						buffTmp[i] = DramPathDataInt[i + 1][4];
					else // (cnt == 2)
						buffTmp[i] = DramPathDataInt[i + 1][7];
				}
				startD = buffTmp[0];
				DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
				buffTmp[FULL_DATA_LEN] = startD;	//4800番目に0番目を入れる
				//基準ステップとの差分をToolPathStepZ[]に展開
				for (int pp = 0, lastSpZ = 0; pp < FULL_DATA_LEN; ++pp) {//20260902
					int tmpumZ = buffTmp[pp];			//Z現在位置読み出し(um)
					int tmpStepZ = Z_FEEDum(tmpumZ);
					int diffZ;
					if      (cnt == 0) diffZ = apploachSpZ2 - tmpStepZ;	//Z2との差分Step (a)
					else if (cnt == 1) diffZ = apploachSpZ3 - tmpStepZ;	//Z3との差分Step (a)
					else /*cnt == 2 */ diffZ = apploachSpZ4 - tmpStepZ;	//Z4との差分Step (a)
					if (pp == 0) ToolPathStepZ[pp][cnt] = 0;
					else         ToolPathStepZ[pp][cnt] = (lastSpZ - diffZ);
					lastSpZ = diffZ;	//前回の現在位置を保存
				}
				//Zステップをばらけさせる===========//	
				spread_steps_stride(&ToolPathStepZ[0][cnt], FULL_DATA_LEN, PATH_4800_TABLE_SIZE);
				//T軸///////////////////////////////////
				//データを4800に展開
				for (int i = 0; i < PATH_DATA_LEN; ++i) {
					     if (cnt == 0)
						buffTmp[i] = DramPathDataInt[i + 1][2];  //※DramPathDataIntはuint16_tなのでここで10倍してはいけない
					else if (cnt == 1)
						buffTmp[i] = DramPathDataInt[i + 1][5];
					else // (cnt == 2)
						buffTmp[i] = DramPathDataInt[i + 1][8];
					buffTmp[i] = buffTmp[i] * 10;	 //元データの精度を1/10にしたのでここで10倍する
				}
				DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
				//Tはコピーするだけ
				for (int i = 0; i < FULL_DATA_LEN; ++i) {
					ToolPathStepT[i][cnt] = buffTmp[i];
				}
			}
		}
	}
	//仕上げ２回用パスの展開
	else if (PathDataType == Finish2nd) {
		int32_t finishHalf = (int32_t)(ReadValueData(Finish_Depth) / 2.0); //仕上げの切込量の半分(um)
		{
			//1回目のXパスデータは改造しなければならない
			CutApproach[0].approachX = CutApproach[0].approachX + finishHalf;	//切込量を追加
			CutApproach[1].approachX = CutApproach[1].approachX + finishHalf;	//切込量を追加
			apploachSpX2 = X_FEEDum(CutApproach[1].approachX);
			//2回目のXパスデータはないので捏造しなければならない
			CutApproach[2].approachX = CutApproach[0].approachX - finishHalf;	//1回目追加した切削量を引く
			apploachSpX3 = X_FEEDum(CutApproach[2].approachX);
			CutApproach[2].differenX = finishHalf;  // X2差分もないので捏造する

			//X軸 仕上げ２回///////////////////////////////////
			for (int cnt = 0; cnt <= 1; ++cnt) {
				//データを4800に展開
				for (int i = 0; i < PATH_DATA_LEN; ++i) {
					if (cnt == 0) buffTmp[i] = DramPathDataInt[i + 1][0] + finishHalf + TOOL_PATH_ADJ;
					else          buffTmp[i] = DramPathDataInt[i + 1][0] + TOOL_PATH_ADJ;
				}
				startD = buffTmp[0];
				DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
				buffTmp[FULL_DATA_LEN] = startD;
				totalCheck = 0;
				//基準ステップとの差分をToolPathStepX[]に展開
				for (int pp = 0, lastSpX = 0; pp < FULL_DATA_LEN; ++pp) {//
					int tmpumX = buffTmp[pp];			//X現在位置読み出し(パスデータはum)
					int tmpStepX = X_FEEDum(tmpumX);			// um -> step変換
					int diffX; // 
					if (cnt == 0) diffX = apploachSpX2 - tmpStepX;	//X2との差分Step (a)
					else          diffX = apploachSpX3 - tmpStepX;	//X3との差分Step (a)
					if (pp == 0)  ToolPathStepX[pp][cnt] = 0;
					else          ToolPathStepX[pp][cnt] = (diffX - lastSpX);
					lastSpX = diffX;	//前回の現在位置を保存
					totalCheck += ToolPathStepX[pp][0];
				}
				if (totalCheck != 0) DebugPrint("\n!!!!!!!!!!!!!!![X]PathDataType:%d %d !!!!!!!!!!!!!\n", PathDataType, totalCheck);
				//Xステップをばらけさせる===========//
				spread_steps_stride(&ToolPathStepX[0][cnt], FULL_DATA_LEN, PATH_4800_TABLE_SIZE);
			}
			//Z軸 仕上げ２回 ★1回目も2回目も同じ///////////////////////////
			//データを4800に展開
			for (int i = 0; i < PATH_DATA_LEN; ++i) {
				buffTmp[i] = DramPathDataInt[i + 1][1];
			}
			startD = buffTmp[0];
			DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
			buffTmp[FULL_DATA_LEN] = startD;	//20260902
			totalCheck = 0;
			for (int pp = 0, lastSpZ = 0; pp < FULL_DATA_LEN; ++pp) {//20260902
				int tmpumZ = buffTmp[pp];			//X現在位置読み出し(um)
				int tmpStepZ = Z_FEEDum(tmpumZ);
				int diffZ = apploachSpZ2 - tmpStepZ;	//X2との差分Step (a)
				if (pp == 0) ToolPathStepZ[pp][0] = 0;
				else         ToolPathStepZ[pp][0] = (lastSpZ - diffZ);
				lastSpZ = diffZ;	//前回の現在位置を保存
				totalCheck += ToolPathStepZ[pp][0];
			}
			if (totalCheck != 0) DebugPrint("\n!!!!!!!!!!!!!!![Z]PathDataType:%d %d !!!!!!!!!!!!!\n", PathDataType, totalCheck);
			//Zステップをばらけさせる===========//	
			spread_steps_stride(&ToolPathStepZ[0][0], FULL_DATA_LEN, PATH_4800_TABLE_SIZE);
			//2周目のZは1周目をそのままコピー
			for (int i = 0; i < FULL_DATA_LEN; ++i) {
		//		ToolPathStepZ[1][i] = ToolPathStepZ[i][0];
				ToolPathStepZ[i][1] = ToolPathStepZ[i][0];	//2026-12-05 fix: index swapped AI
			}

			//T軸 仕上げ２回///////////////////////////////////
			//データを4800に展開
			for (int i = 0; i < PATH_DATA_LEN; ++i) {
				buffTmp[i] = DramPathDataInt[i + 1][2];
				buffTmp[i] = buffTmp[i] * 10;	 //元データの精度を1/10にしたのでここで10倍する
			}
			DataExpand(buffTmp, buffTmp, FULL_DATA_LEN);
			//Tはコピーするだけ(1周目も2周目も同じ値)
			for (int i = 0; i < FULL_DATA_LEN; ++i) {
				ToolPathStepT[i][0] = buffTmp[i];
				ToolPathStepT[i][1] = buffTmp[i];
			}
		}	//☆彡ここまで…
	}

	if (DebugFlg2) {
		// 粗1回、仕上げ2回 ,X1,Z1,T1
		if (PathDataType == Rough1st || PathDataType == Finish1st || PathDataType == Finish2nd) {
			DebugPrint("B,X1,Z1,T1\n");
			for (int i = 0; i < FULL_DATA_LEN; ++i) {
				DebugPrint("%d,%d,%d,%d\n", i,
					ToolPathStepX[i][0], ToolPathStepZ[i][0], ToolPathStepT[i][0]);
			}
		}
		//粗2回 X1,Z1,T1,X2,Z2,T2
		if (PathDataType == Rough2nd) {
			DebugPrint("B,X1,Z1,T1,X2,Z2,T2\n");
			for (int i = 0; i < FULL_DATA_LEN; ++i) {
				DebugPrint("%d,%d,%d,%d,%d,%d,%d\n", i,
					ToolPathStepX[i][0], ToolPathStepZ[i][0], ToolPathStepT[i][0], 
					ToolPathStepX[i][1], ToolPathStepZ[i][1], ToolPathStepT[i][1]);
			}
		}
		//粗3回 X1,Z1,T1,X2,Z2,T2,X3,Z3,T3
		else if (PathDataType == Rough3rd || PathDataType == Polish) {
			DebugPrint("B,X1,Z1,T1,X2,Z2,T2,X3,Z3,T3\n");
			for (int i = 0; i < FULL_DATA_LEN; ++i) {
				DebugPrint("%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", i,
					ToolPathStepX[i][0], ToolPathStepZ[i][0], ToolPathStepT[i][0],
					ToolPathStepX[i][1], ToolPathStepZ[i][1], ToolPathStepT[i][1],
					ToolPathStepX[i][2], ToolPathStepZ[i][2], ToolPathStepT[i][2]);
			}
		}
		//溝 X1,Z1,T1,X2,Z2,T2
		if (PathDataType == Grooveing) {
			DebugPrint("B,X,Z1,T,Z2\n");
			for (int i = 0; i < FULL_DATA_LEN; ++i) {
				DebugPrint("%d,%d,%d,%d,%d\n", i,
					ToolPathStepX[i][0], ToolPathStepZ[i][0], ToolPathStepT[i][0],
					ToolPathStepX[i][1], ToolPathStepZ[i][1], ToolPathStepT[i][1]);
			}
		}
		DebugFlg2 = false;
	}
	return true;
}

///ここまで////////////////////

//次のツールパスを受信したか？
static int IsTpathReadyFlg()
{
	return ToolPathReadyFlg;
}
 
//ツールパス受信フラグをセットする(NotReady,Ready,Complete)
void SetTpathReadyFlg(int flg)
{
	ToolPathReadyFlg = (toolPathReadyFlg)flg;
}



/// <summary>
/// 今のツールパスの周回数
/// </summary>
static int JobLapTotal(void)
{
	switch (PathDataType) {
	case Rough2nd:   return 2;
	case Rough3rd:   return 3;
	case Grooveing:  return 2;
	case Finish2nd:  return 2;
	case Polish:     return POLOSH_LAP;
	case RoughMulti: return (RoughPassTotal >= 1) ? RoughPassTotal : 1;
	case FinishMulti: return (FinishPassTotal >= 1) ? FinishPassTotal : 1;
	default:         return 1;	//Rough1st, Finish1st
	}
}

/// <summary>
/// 周回 lap の給水を決めてポンプを切り替える（lap=0 は切削前のアプローチ → 1周目と同じ）
/// </summary>
static void JobPumpSet(int lap)
{
	bool on;
	if (lap < 1) lap = 1;
	if (!ReadValueData(EnablePump)) {
		on = false;
	}
	else if (CutWaterMode < 0) {
		on = true;	//従来通り
	}
	else {
		bool last = (lap >= JobLapTotal());
		on = last ? ((CutWaterMode & 2) != 0) : ((CutWaterMode & 1) != 0);
	}
	digital_write(GPIO_PUMP_SW, on ? 1 : 0);
	DebugPrint("PUMP lap %d/%d mode %d -> %s\n", lap, JobLapTotal(), CutWaterMode, on ? "ON" : "OFF");
}

/// <summary>
/// 割込みが新しい周回に入ったらポンプを切り替える（切削中に毎回呼ぶ）
/// </summary>
static void JobPumpUpdate(void)
{
	int lap = CutLapNow;
	if (lap != PumpLapApplied) {
		PumpLapApplied = lap;
		JobPumpSet(lap);
	}
}

/// <summary>
/// 粗N回(RoughMulti) 切削中の次周回の要求と展開（JobBevelCut の CUT_MECHA_IS_NEXT から毎回呼ぶ）
///  1) 割込みが k 周目を始めたら "TPATH_NEXT" を送る（k+1 周目は k-1 周目と同じ列なので、もう書いてよい）
///  2) k+1 周目を受信したら空いている列に展開して RoughLapReady を進める
///  3) 割込みが次周回待ちで ROUGH_NEXT_TIMEOUT_MS 止まったらエラー停止（スピンドル回しっぱなしにしない）
/// 戻り値: false ならエラー停止へ
/// </summary>
static bool JobRoughStream(void)
{
	int started = RoughLapStarted;

	//1) 次の周回を要求
	if (started > RoughLapNotified) {
		RoughLapNotified = started;
		if (started < RoughPassTotal && RoughLapReady < started + 1) {
			PiCommandSend("TPATH_NEXT\r\n");
			DebugPrint("<<Send [TPATH_NEXT] lap %d/%d>>\n", started + 1, RoughPassTotal);
		}
	}

	//2) 受信したら展開
	if (RoughNextRxFlg) {
		RoughNextRxFlg = false;
		int lap = RoughPassRecv;
		//lap は「次の1周」だけ受け付ける（lap-2 周目が終わっていないと列がまだ使用中）
		if (lap != RoughLapReady + 1 || lap > RoughPassTotal || lap > started + 1) {
			DebugPrint("!!!!! RoughMulti order error lap:%d ready:%d started:%d total:%d !!!!!\n",
				lap, RoughLapReady, started, RoughPassTotal);
			return false;
		}
		JobCutPrepareRoughLap(ROUGH_LAP_COL(lap));
		__sync_synchronize();	//テーブルを書き終えてから割込みに知らせる
		RoughLapReady = lap;
		DebugPrint("RoughMulti: pass %d/%d ready\n", lap, RoughPassTotal);
	}

	//3) 割込みが次周回待ちで止まっている時間を監視
	if (cutPhase == CUT_RoughWaitNext) {
		if (!RoughWaitTiming) {
			RoughWaitTiming = true;
			RoughWaitStart = common_timer;
		}
		else if ((common_timer - RoughWaitStart) >= TIMEms(ROUGH_NEXT_TIMEOUT_MS)) {
			DebugPrint("!!!!! RoughMulti next pass time out (lap %d) !!!!!\n", started + 1);
			return false;
		}
	}
	else {
		RoughWaitTiming = false;
	}
	return true;
}

/// <summary>
/// 切削（共通）
/// </summary>
void JobBevelCut(void)
{
	//定数//
	static const double wheelRadian = 18.0 * (3.1415 / 180.0);
	//変数
	//static int JobCutState -> JobCutState
	//static int toolRum;	// 粗2 砥石半径 63262 * cos(18) = 60099(um)
	//static int baseXum; // X砥石基準位置
	//static int baseZum, ztmp; // X砥石基準位置 
	//static int initZum;	// 原点(Z)から粗2砥石中心までの距離
	static int timout;
	static int xUm, zUm; // X,Zの移動距離(um)
	static int initXum;	// 原点(X)から粗2砥石中心までの距離			
	static int approachX, approachZ; // 切削直前アプローチ位置(um)

	enum
	{
		CUT_IDLE,
		CUT_BEGIN,
		CUT_TPATH_1ST_WAIT,		//最初のツールパス受信待ち
		CUT_MOVE_WAIT_B,
	//	CUT_MOVE_WAIT_XZ,		//X,Zを別々にする
		CUT_MOVE_WAIT_Z,		//Zが先
		CUT_MOVE_WAIT_X,		//Xが後
		CUT_ACMOTOR_WAIT,		//スピンドルが指定回転数になるまで待つ
		CUT_MECHA_START,
		CUT_MECHA_IS_NEXT,
		CUT_TPATH_NEXT_WAIT,	//次のツールパス受信待ち
		CUT_X_LEAVE_WAIT,
		CUT_ORIGIN,
		CUT_ORIGIN_WAIT_X,
		CUT_ORIGIN_WAIT_BZ,
		CUT_STOP,		//緊急停止
		CUT_COMPLETE,
		CUT_ERROR,
	};

	//緊急停止する仕組み///
	if (StopFlag == true) {
		JobCutState = CUT_STOP;
		StopFlag = false;
	}

#if LOOP_MONITOR
	JobLoopMonitor(JobCutState == CUT_MECHA_IS_NEXT);
#endif

	switch (JobCutState) {
		//アイドル
	case CUT_IDLE:
		break;

		//開始
	case CUT_BEGIN:
		//	CutLapCount = 1;
		RoughStreamError = false;
		//各軸の原点チェック
		if (B_OriginKnown != true || X_OriginKnown != true || Z_OriginKnown != true) {
			DebugPrint("Not Origin Error B:%d,X:%d,Z:%d\n", B_OriginKnown, X_OriginKnown, Z_OriginKnown);
			JobCutState = CUT_ERROR;
		}
		//全軸が原点なら…
		else {
			//クランプを増し締めする
			chuck_force_control(12); //閉め強度設定
			chuck_tighten();
			//ポンプは ツールパスを受信してから決める（材質・周回ごとの給水設定があるので）
			digital_write(GPIO_PUMP_SW, 0);
			//基本割込み速度をデフォルトに
			BaseIntervalSet(DefaultPPS); //20261009  
			////電流セット
			//x_motor_initial_SmallCurrent(31);	//X軸の消音モード 10->16->31	 削除
			//z_motor_initial_SmallCurrent(31);	//Z軸の消音モード 15->21->28->31 削除
			x_motor_initial();	//X軸の電流を戻す
			z_motor_initial();	//Z軸の電流を戻す
			//★ツールパスを待つ間に砥石を回しておく★
			if (ReadValueData(EnableInverter)) { //インバーターがイネーブルなら
				AC_MotorSpeed = (int)ReadValueData(Wheel1_Speed); //最初は粗の回転数
			}
			else {
				AC_MotorSpeed = 0;
			}
			//回転数 > 0 ならインバーター回転
			if (AC_MotorSpeed != 0) {
				IvtStartStop(1);		//インバーター正転
				IvtSpeedSet(AC_MotorSpeed);//速度セット
				DebugPrint("MOTOR SPEED:%d\n", AC_MotorSpeed);
			}
			//====最初のツールパスを要求====
			SetTpathReadyFlg(NotReady); //ツールパス準備->OFF しとかないとSTART前にデータがあったら暴走するので
			PiCommandSend("TPATH_REQ\r\n");
			DebugPrint("<<Send [TPATH_REQ(1)]>>\n");
			JobCutState = CUT_TPATH_1ST_WAIT;
		}
		break;

		//次のツールパス受信待ち… → メカの一周完了待ち
	case CUT_TPATH_NEXT_WAIT:
		////ここで電流設定すると連続実行されるのでダメ
		if (IsTpathReadyFlg() == Complete) {
			SetTpathReadyFlg(NotReady);	//フラグをOFF
			//完了なら… ★メカも終了処理へ★
			JobCutState = CUT_X_LEAVE_WAIT;
			cutPhase = CUT_XisLeave;	//メカの終了を待つMOTOR SPEED:
			break;
		}
		//**** [break]がないのでそのまま下記を実行する*****
		//ツールパス受信待ち
	case CUT_TPATH_1ST_WAIT:
		if (IsTpathReadyFlg() == Ready) {
			//受信完了したら
			SetTpathReadyFlg(NotReady);	//フラグをOFF
			//次のスピンドル回転設定（最初は2回通るが問題ない）
			if (ReadValueData(EnableInverter)) {
				AC_MotorSpeed = (int)ReadValueData(Wheel1_Speed + WheelSelect);
			}
			else {
				AC_MotorSpeed = 0;
			}
			if (AC_MotorSpeed != 0) {
				IvtStartStop(1);		//インバーター正転
				IvtSpeedSet(AC_MotorSpeed);//速度セット
				DebugPrint("MOTOR SPEED:%d\n", AC_MotorSpeed);
			}
			//給水: 1周目（アプローチ含む）の設定でポンプを決める
			CutLapNow = 0;
			PumpLapApplied = 0;
			JobPumpSet(1);
			//☆☆☆切削データ準備する☆☆☆
			if (JobCutPrepare() != true) {
				//エラーなら切削中止
				JobCutState = CUT_IDLE;	//状態をアイドルに戻す
				JobId = JID_NOP;		//JOBなし
				Cmd_puts("No Cut data!!\r\n");
			}
			else{ 
				//正常なら切削テーブルからX,Zのアプローチ位置とTを読む B,X,Z,T
			   //xUm = FirstCutTable[0][0];	//X 最初のアプローチ（★砥石半径を含んでいる）
			   //zUm = FirstCutTable[0][1];	//Z 最初のアプローチ
				xUm = CutApproach[0].approachX;	//X 最初のアプローチ（★砥石半径を含んでいる）
				zUm = CutApproach[0].approachZ;	//Z 最初のアプローチ
				DebugPrint(">>>>First Apploach X[%d], First Apploach Z:%d<<<<\n", xUm, zUm);
				//データエラー
				if (xUm == 0 || zUm == 0) {
					DebugPrint("/////// Tool path data Error!! ///////\n");
					IntrFlg = false;
				}
				//初期設定
				int toolRum = (int)(ReadValueData(Wheel1_Radius + WheelSelect) *
								cos(wheelRadian) * 1000.0);	//砥石半径 ex)63262 * cos(18) = 60099(um)
				int baseXum = (int)(ReadValueData(Wheel1_Xoffset + WheelSelect) * 1000.0);	//砥石のXオフセット
				int baseZum = (int)(ReadValueData(Wheel1_Zoffset + WheelSelect) * 1000.0);	//砥石のZオフセット
				//
				initXum = baseXum + toolRum; //★xUmは砥石半径を含んでいるので砥石半径を加算しておく
				fprintf(stdout, "toolRum:%d baseXum:%d baseZum:%d initXum:%d \r\n", toolRum, baseXum, baseZum, initXum);
				int initZum = baseZum;
				//（ツールパスを反映して）切削直前アプローチ位置
				approachX = initXum - xUm;	//ツールパスアプローチ位置をマイナスする
				approachZ = initZum + zUm;	//Z側は(+)が正解
				//B軸（12時の位置が砥石を向かせる）
#if false
				//====２回目以降は(2400-600) X 4 = 7200になっているのでそのときはB軸はそのまま===
				if (b_position == (B_ROUND_STEP - B_ROUND_STEP * 1 / 4) * StepMultiB + (int)ReadValueData(OriginBis) * StepMultiB)) {
					b_position = b_destination;	//B軸動かさない
				}
				//初回は反時計回りに1/4周する（ ////
				else {
					b_destination = -(B_ROUND_STEP * 1 / 4 * StepMultiB + (int)ReadValueData(OriginBis) * StepMultiB)); // -4800
				}
#else
				////====２回目以降は既に90度向いているのでB軸はそのまま===
				//if ((b_position + (9600 / 4)) % 9600 == 0) { ここは通らないと思う
				//	b_position = b_destination;	//B軸動かさない
				//}
				////それ以外（初回）は1/4周
				//else {
				b_destination = -(B_ROUND_STEP * StepMultiB / 4) + (int)ReadValueData(OriginBis) * StepMultiB; // -2400 + 初期位置
				//}
#endif
				//最初はB軸を開始位置へ
				b_mv_phase = PhaseBegin;
				JobCutState = CUT_MOVE_WAIT_B;
			}
		}
		break;

	case CUT_MOVE_WAIT_B:
		//B軸の移動完了を待ってから… Z軸の早送りを起動
		if (b_mv_phase == PhaseExit) {
			z_destination = Z_FEEDum(approachZ);//距離(um)をステップに変換
			z_mv_phase = PhaseBegin;
			JobCutState = CUT_MOVE_WAIT_Z;
		}
		break;

	case CUT_MOVE_WAIT_Z:
		//Z軸の早送り完了を待つ
		if (z_mv_phase == PhaseExit) {
			x_destination = X_FEEDum(approachX);//距離(um)をステップに変換
			x_mv_phase = PhaseBegin;
			JobCutState = CUT_MOVE_WAIT_X;
		}
		break;

	case CUT_MOVE_WAIT_X:
		//X軸の早送り完了を待つ
		if (x_mv_phase == PhaseExit) {
			if (AC_MotorSpeed != 0) {
			//スピンドル回転させるなら一定回転になるまで待つ
			JobCutState = CUT_ACMOTOR_WAIT;
			}
			else {
				timout = common_timer;
				JobCutState = CUT_MECHA_START; //メカ割り込み開始
			}
		}
		break;

	case CUT_ACMOTOR_WAIT:
		//スピンドルが指定回転数になるまで待つ
		timout = common_timer;
		while (1) {
			delay_ms(10);
			uint32_t rpm = GetAcMotorSpped();
			//設定の80%以上なら開始
		//	if (rpm > (int)((double)AC_MotorSpeed * 0.8)) 
			if (true) //まともに読めないのでパスする
			{
				//メカ割り込み開始
				fprintf(stdout, "SPINDLE RPM = [%d]rpm\r\n", rpm);
				JobCutState = CUT_MECHA_START;
				break;
			}
			//タイムアウトなら ERROR 終了 
			if ((common_timer - timout) >= TIMEms(6000)) {
				fprintf(stdout, "!!!! Spindle RPM Time Out !!!!! [%d]rpm\r\n", rpm);
			//	JobCutState = CUT_ORIGIN;
				JobCutState = CUT_MECHA_START; //よくエラーになるのでそのまま行く
				break;
			}
		}
		break;

	//メカ切削開始
	case CUT_MECHA_START:
		fprintf(stdout, ">>>> [Wheel %d] x_destination:%d z_destination:%d <<<<<<\r\n", WheelSelect + 1, x_destination, z_destination);
		//★メカ割り込みスタート★
		cutPhase = PhaseBegin;
		JobCutState = CUT_MECHA_IS_NEXT;
#if false
		//★ここで先にツールパスを要求してみたらどうなる→動くけど仕上げ切削を待たずにCOMPLETEを受信してしまうのでよくない
		//次のツールパス（処理）を要求 
		PiCommandSend("TPATH\r\n"); 
		DebugPrint("<<Send [TPATH(2)]>>\n");
#endif
		break;

		//メカの次の指示待ち…
	case CUT_MECHA_IS_NEXT:
		//給水: 周回が変わったらポンプを切り替える
		JobPumpUpdate();
		//粗N回: 切削中に次の周回を要求・展開する
		if (PathDataType == RoughMulti && cutPhase != CUT_WaitForJob) {
			if (!JobRoughStream()) {
				RoughStreamError = true;
				JobCutState = CUT_STOP;	//X退避→スピンドル停止→原点復帰→JOB_CUT_ERROR
			}
			break;
		}
		//メカの切削が一周したら…
		if (cutPhase == CUT_WaitForJob) {
			fprintf(stdout, "CUT PRE DONE\n");
#if true
			//次のツールパス（処理）を要求 して ツールパス受信待ち
			PiCommandSend("TPATH_REQ\r\n"); 
			DebugPrint("<<Send [TPATH_REQ(2)]>>\n");
#endif
			JobCutState = CUT_TPATH_NEXT_WAIT;
		}
		break;

		//メカがXを退避させるのを待つ
	case CUT_X_LEAVE_WAIT:
		if (cutPhase == PhaseExit) {
			JobCutState = CUT_ORIGIN;
		}
		break;

	case CUT_ORIGIN:
		//スピンドルを停止する
		if (AC_MotorSpeed != 0) {
			if (!IvtStartStop(0)){
				fprintf(stdout, "AC motor don't stop!!\r\n$");
			}
		}
		//ポンプをOFFする
		digital_write(GPIO_PUMP_SW, 0);
		x_hp_phase = PhaseBegin; 	//X軸 原点復帰
		JobCutState = CUT_ORIGIN_WAIT_X;	//原点復帰へ
		break;

		//まずXの原点復帰を待つ
	case CUT_ORIGIN_WAIT_X:
		if (x_hp_phase == PhaseExit) {
			z_hp_phase = PhaseBegin; 	//Z軸 原点復帰
			b_hp_phase = PhaseBegin; 	//B軸 原点復帰
			JobCutState = CUT_ORIGIN_WAIT_BZ;	//B,Zの原点復帰を待つ
		}
		break;

		//Z、Bの原点復帰を待つ
	case CUT_ORIGIN_WAIT_BZ:
		if (z_hp_phase == PhaseExit && b_hp_phase == PhaseExit) {
			if (RoughStreamError) {
				RoughStreamError = false;
				JobCutState = CUT_ERROR;	//粗N回の次周回が来なかった → エラー通知
			}
			else {
				JobCutState = CUT_COMPLETE;	//完了へ
			}
		}
		break;

		//緊急停止 ★いきなりここへ来る★
	case CUT_STOP:
		//---X軸をXXmm後退させるのはメカ側割り込みで行う------//
		//切削割り込みステータスを変更
		cutPhase = CUT_Stop;  //メカを緊急停止
		JobCutState = CUT_X_LEAVE_WAIT;	//メカがXを退避させるのを待ってからスピンドル停止
		break;

	case CUT_COMPLETE:
		JobCutState = CUT_IDLE;	// 状態をアイドルに戻す
		JobId = JID_NOP;		//JOBなし
		SetTpathReadyFlg(NotReady);
		Cmd_puts("JOB_CUT_DONE\r\n");	
		PiSerialPuts("JOB_CUT_DONE\r\n");//完了通知
		break;

	case CUT_ERROR:
		JobCutState = CUT_IDLE;	// 状態をアイドルに戻す
		JobId = JID_NOP;		//JOBなし
		SetTpathReadyFlg(NotReady);
		Cmd_puts("JOB_CUT_ERROR\r\n");
		PiSerialPuts("JOB_CUT_ERROR\r\n");
		break;
	}
}


/// <summary>
/// 砥石のアライメント（X,Z軸）
/// ＜アライメントの考え方＞
///	<param name="WheelSelect">WheelSelect (0-8)</param>
///	<param name="ManualStoneCalib">マニュアルキャリブレーションのモード:true </param>
///	<param name="StoneCalibCheck">キャリブレーションの結果をチェックするモード:true </param>
/// <param name="StalTabelX, StalTabelZ">メカから受け取ったテーブルを解析して… </param> 
///	<param name="WheelX_Xoffset,WheelX_Zoffset">この砥石アライメント(X,Z)に書き込む</param>
///	<param name="DIFF_SUCTIONCUP">カップ高さの差を補正する</param>
/// </summary>
//===== UIからのマニュアル砥石キャリブレーション（JOGダイヤルを使わない）2026-12-10 =====
//  ALGNM,n : 砥石n(1-9)のキャリブレーション位置へ移動 → "ALGN_READY"
//  ALGNJ,X|Z,um : X/Z を um だけ動かす（+/-）→ 動き終わったら "ALGN_POS,dX(mm),dZ(mm)"（開始位置からの移動量）
//  ALGNE   : 完了。移動量を砥石の Xoffset/Zoffset に反映（VDATAでRPiへ）→ X退避・原点復帰 → "ALGN_DONE"
//  ALGNC   : 取消し。記録しないで X退避・原点復帰 → "ALGN_CANCEL"
//  STOP    : マニュアル中なら取消しと同じ動き → "ALGN_ERROR"
extern double GrooveRidgeZ;	//mecha.c: 溝の山の中心のZ(mm)
extern double GrooveRidgeX;	//mecha.c: 溝の山の最小X(mm)
extern int GrooveFineN;
//===== キャリブレーション結果の範囲チェック 2026-12-11 =====
//  新しい値が今の値から ±CALIB_CHANGE_LIMIT(mm) 以上違ったら、書き込まないでエラーにする（ALGN_ERROR,RANGE）
#define CALIB_CHANGE_LIMIT	5.0
static bool calibInRange(int id, double newVal)
{
	double oldVal = ReadValueData(id);
	if (oldVal == 0.0) return true;	//まだ一度も設定されていない（0）ならチェックしない
	if (fabs(newVal - oldVal) >= CALIB_CHANGE_LIMIT) {
		fprintf(stdout, "Calibration range over!! id:%d old:%0.3f new:%0.3f (limit +-%0.1f mm) -> not changed\r\n",
		        id, oldVal, newVal, CALIB_CHANGE_LIMIT);
		return false;
	}
	return true;
}

bool UiManualCalib = false;
volatile int UiCalibReq = 0;
volatile int UiCalibAxis = 0;
volatile int UiCalibUm = 0;
#define MANUAL_CALIB_RANGE_MM	10.0	//開始位置から動かせる範囲(mm)
//マニュアルのとき、平以外の砥石は開始位置のZに DIFF_SUCTIONCUP を足す（自動の記録値 = 中心 - ジグ厚/2 - DIFF と合わせるため）
//  記録値は全部「サクションカップ基準」: 自動 Zoffset = ジグ中心のZ - ジグ厚/2 - DIFF。ジグ中心を砥石中心に置くZ = Zoffset + ジグ厚/2 + DIFF
//  （mecha.c の砥石キャリブレーション確認「ジグを使うなら」と同じ式。JOG版の手動は +DIFF が無く、DIFF 分ずれた値を記録していた）
//  1: 足す（今の値が正しければ、ジグの中心が砥石の中心に来る）  0: 前と同じ
#define MANUAL_CALIB_CUP_DIFF	1

void JobStoneAlignment(void)
{
	enum {
		SELECT_X,
		SELECT_Z,
	};
	enum
	{
		ALG_IDLE,
		ALG_BEGIN,
		ALG_BXZIS_MOVE,
		ALG_MOVE_WAIT,
		ALG_A_JOG_STALL_WAIT,
		ALG_M_JOG_MOVE,
		ALG_M_JOG_MOVE_WAIT,
		ALG_M_PUSH_TIME_CHECK,
		ALG_U_WAIT,		//UIマニュアル: 指示待ち
		ALG_U_JOG_MOVE,	//UIマニュアル: X/Zを動かす
		ALG_T_WAIT,	//キャリブレーション確認の完了待ち
		ALG_X_BACK,
		ALG_HOME_WAIT,
		ALG_STOP,		//緊急停止 ★未実装★
		ALG_COMPLETE,
		ALG_ERROR,
	};

	static int xAlgPos;
	static int zAlgPos;
	double xd, zd1, zd2, zd;
	static int16_t jogNow, jogPrev;
	static int motorCnt;
	static int selectM; // = SELECT_X;
	static int timer;
	static double xBefore, xAfter;	// Before,After
	static double zBefore, zAfter;	// Before,After
	double algnTmpX, algnTmpZ;
	static int algnStoneX, algnStoneZ;
	static int endMsg;	//0:ALGN_DONE 1:ALGN_CANCEL 2:ALGN_ERROR 3:ALGN_ERROR,RANGE（今の値から±5mm以上）
	char msg[48];
	bool isFlat = (WheelSelect == PlasticRough || WheelSelect == GlassRough || WheelSelect == FinishFlat || WheelSelect == PolishFlat);

	if (StopFlag == true) {
		StopFlag = false;
		//UIマニュアル中なら、記録しないで X退避・原点復帰して ALGN_ERROR
		if (UiManualCalib && (JobAlgnState == ALG_U_WAIT || JobAlgnState == ALG_U_JOG_MOVE)) {
			UiCalibReq = 3;
			endMsg = 2;
			JobAlgnState = ALG_U_WAIT;
		}
		else {
			JobAlgnState = ALG_STOP;
		}
	}

	switch (JobAlgnState) {
		//アイドル
	case ALG_IDLE:
		break;

		//開始
	case ALG_BEGIN:
		//各軸の原点チェック
		if (B_OriginKnown != true || X_OriginKnown != true || Z_OriginKnown != true) {
			DebugPrint("Not Origin Error!!\n");
			JobAlgnState = ALG_ERROR;
			break;
		}
		//全軸が原点なら… ////

		//キャリブレーションの結果の確認なら----
		if (StoneCalibCheck) {
			//★キャリブレーション結果確認 メカ割り込みスタート★
			stnAlgChkPhase = PhaseBegin;
			JobAlgnState = ALG_T_WAIT;	//キャリブレーション結果確認の終了待ち
			break;
		}
		//-------------------------------------

		//砥石アライメント番号(X,Y)を設定
		algnStoneX = Wheel1_Xoffset + WheelSelect;
		algnStoneZ = Wheel1_Zoffset + WheelSelect;
		selectM = SELECT_X;
		//各軸の移動ステップ数を設定//
#if false
		// X軸      70 - 25 - 3 + (-1) = 41  >  25 - 3 - 1(+20) = 41  
	//	xd = 原点からヤゲンまでの距離  - ジグの半径(25mm)          - 接触マージン              + アライメントX 
		xd = ReadValueData(AlignBaseXis) - ReadValueData(AlgnJigRad) - ReadValueData(AlgnXmagin) + ReadValueData(AlgnXis);
		xAlgPos = X_FEEDmm(xd); //X軸の位置
		// Z軸      26 + 1.25 + 1.3 = 28.5  >  1.25 + 1.3(+26) = 28.55  
	//	xd = 原点からヤゲンまでの距離    + ジグの厚み半分(1.25mm)              + アライメントZ
		zd = ReadValueData(AlignBaseZis) + ReadValueData(AlgnJigThic) / 2.0 + ReadValueData(AlgnZis);
		fprintf(stdout, "zd1:%0.2f zd2:%0.2f zd:%0.2f\r\n", zd1, zd2, zd);
		zAlgPos = Z_FEEDmm(zd); //Z軸の位置
		JobAlgnState = ALG_BXZIS_MOVE;
#else
		// X軸   
		xd = ReadValueData(algnStoneX) - ReadValueData(AlgnJigRad) - ReadValueData(AlgnXmagin); //新実装
		xAlgPos = X_FEEDmm(xd); //X軸の位置
		// Z軸  
		zd = ReadValueData(AlgnJigThic) / 2.0 + ReadValueData(algnStoneZ);
#if MANUAL_CALIB_CUP_DIFF
		if (ManualStoneCalib && !isFlat) zd += DIFF_SUCTIONCUP;	//マニュアル: ジグ中心を砥石中心に合わせる
#endif
		zAlgPos = Z_FEEDmm(zd); //Z軸の位置
		endMsg = 0;
		//B軸を 1/2 回転        9600 / 2
		b_destination = (B_LAP_COUNT / 2 + (int)ReadValueData(OriginBis) * StepMultiB);
		JobAlgnState = ALG_BXZIS_MOVE;
#endif
		break;

		//X,Z移動開始
	case ALG_BXZIS_MOVE:
		b_mv_phase = PhaseBegin;
		x_destination = xAlgPos;
		x_mv_phase = PhaseBegin;
		z_destination = zAlgPos;
		z_mv_phase = PhaseBegin;
		JobAlgnState = ALG_MOVE_WAIT;
		break;

	case ALG_MOVE_WAIT:
		//各軸の早送り完了を待つ
		if (b_mv_phase == PhaseExit && x_mv_phase == PhaseExit && z_mv_phase == PhaseExit) {
			//失敗だったら原点復帰へ（想定）
			if (false)
			{
				Cmd_puts("Algnment Error!!\r\n");
				JobAlgnState = ALG_ERROR;
			}
			//キャリブレーションするなら
			else {
				jog_setval(0);
				jogPrev = 0;
				//速度セット
				BaseIntervalSet(400 * StepMultiZ); //逓倍を掛ける
				z_motor_initial_SmallCurrent(15);	//Z軸の消音モード
				x_motor_initial_SmallCurrent(10);	//X軸の消音モード
				xBefore = (double)X_FEEDstp(x_position);
				zBefore = (double)Z_FEEDstp(z_position);
				fprintf(stdout, "AlignS  X:%6.3f(mm) Z:%6.3f(mm)\r\n", xBefore, zBefore);
				//UIからのマニュアルキャリブレーションなら
				if (ManualStoneCalib && UiManualCalib) {
					//UiCalibReq は消さない（移動中に来た完了/取消しを残す）
					selectM = SELECT_X;
					JobAlgnState = ALG_U_WAIT;	//UIの指示待ちへ
					PiSerialPuts("ALGN_READY\r\n");
				}
				//マニュアルキャリブレーション（JOGダイヤル）なら
				else if (ManualStoneCalib) {
					JobAlgnState = ALG_M_JOG_MOVE;	//微調整へ
				}
				//自動キャリブレーションなら
				else {
					//★STALL検出 メカ割り込みスタート★
					stnAlgPhase = PhaseBegin;
					JobAlgnState = ALG_A_JOG_STALL_WAIT;	//STALL完了待ち
				}
			}
		}
		break;

	//STALL検出完了
	case 	ALG_A_JOG_STALL_WAIT:
		if (stnAlgPhase == PhaseExit) {
			x_destination = x_position - X_FEEDmm(10);
			x_mv_phase = PhaseBegin; //x_move() を起動
			JobAlgnState = ALG_X_BACK;	//X退避へ
			//データ表示デバッグ
			//fprintf(stdout, "------STALL TABLE------\n");
			//for (int i = 0; i < 40; ++i) {
			//	fprintf(stdout, "%0.2f,%0.2f\n", StalTabelZ[i], StalTabelX[i]);
			//}
			//=====STALLの測定がエラーなら値を書き込まない（前は途中までのデータで書き込んでいた）2026-12-11
			if (stnAlgStatus != 0) {
				fprintf(stdout, "Stone alignment error (%d): offsets not changed\r\n", stnAlgStatus);
				endMsg = 2;	//ALGN_ERROR
			}
			//=====平砥石なら
			else if (WheelSelect == PlasticRough || WheelSelect == GlassRough || WheelSelect == FinishFlat || WheelSelect == PolishFlat) {
				#define FLAT_COUNT_MAX 5
				fprintf(stdout, "<<<<F-TABLE>>>>>>\n");
				for (int i = 0; i < FLAT_COUNT_MAX; ++i) {
					fprintf(stdout, "%0.2f,%0.2f\n", StalTabelZ[i], StalTabelX[i]);
				}

				// Xを平均する
				double totalX = 0.0;
				for (int i = 0; i < FLAT_COUNT_MAX; ++i) {
					totalX += StalTabelX[i];
				}
				double aveX = totalX / (double)(FLAT_COUNT_MAX);
				//パラメータをセット
				aveX = aveX + ReadValueData(AlgnJigRad); //結果Xからジグの半径を足す
				fprintf(stdout, "FLAT Xoffset:%0.2f\n", aveX);
				if (!calibInRange(algnStoneX, aveX)) { endMsg = 3; break; }	//今の値から±5mm以上 → 書き込まない
				SetValueData(algnStoneX, (float)aveX);	//砥石の Xoffset
			}
			//=====ヤゲン砥石なら
			else if (WheelSelect == FinishBevel || WheelSelect == PolishBevel) {
				//単純に頂点（XがMAXの場所）の前後3点（合計7個）を基礎データとする
				double maxX = 0.0;
				int idx = 0;
				int N = 7;
				//Xのmaxを探す
				for (int i = 0; i < 40; ++i) {
					if (StalTabelX[i] != 0.0 && StalTabelX[i] > maxX) {
						maxX = StalTabelX[i];
						idx = i;
					}
				}
				idx = idx - 3;
				for (int i = 0, j = idx; i < 7; ++i, ++j) {
					StalTabelZ[i] = StalTabelZ[j];
					StalTabelX[i] = StalTabelX[j];
				}
				//基礎データデバッグ表示
				fprintf(stdout, "====TOP===\r\n");
				for (int i = 0; i < 7; ++i) {
					fprintf(stdout, "%0.2f,%0.2f\r\n", StalTabelZ[i], StalTabelX[i]);
				}
				//最小二乗法で頂点を求める
				double zz, xx;
				bool succeed = QuadraticFitting(StalTabelZ, StalTabelX, N, &zz, &xx);
				zz = zz - ReadValueData(AlgnJigThic) / 2.0; //結果ｚからジグの厚み半分(1.25mm)をマイナスする
			//	zz = zz + DIFF_SUCTIONCUP;					///サクションカップの高さの差をプラス
				zz = zz - DIFF_SUCTIONCUP;					///サクションカップの高さの差をマイナス
				xx = maxX + ReadValueData(AlgnJigRad);		//頂点にジグの半径(25mm)を足す ★式で求めたxxはなまっているので使わない
				fprintf(stdout,"BEVEL Xoffset:%0.2f Zoffset:%0.2f\n", xx, zz);
				//今の値から±5mm以上 → 書き込まない
				if (!calibInRange(algnStoneX, xx) || !calibInRange(algnStoneZ, zz)) { endMsg = 3; break; }
				//パラメータをセット
				SetValueData(algnStoneZ, (float)zz);	//砥石の Zoffset	
				SetValueData(algnStoneX, (float)xx);	//砥石の Xoffset
			}
			//=====溝の砥石なら
			else if (WheelSelect == Groove) {
				//mecha.c（actionStoneAlignment）が、粗い測定 → 細かい測定 で山の中心まで求めている 2026-12-11
				fprintf(stdout, "<<<<G-TABLE N=%d (fine)>>>>>>\n", GrooveFineN);
				for (int i = 0; i < GrooveFineN && i < 40; ++i) {
					if (StalTabelX[i] >= GRV_MISS) fprintf(stdout, "%0.2f,----\n", StalTabelZ[i]);
					else                           fprintf(stdout, "%0.2f,%0.2f\n", StalTabelZ[i], StalTabelX[i]);
				}
				double zz = GrooveRidgeZ;								//山の中心 = ジグ中心の位置
				zz = zz - ReadValueData(AlgnJigThic) / 2.0;				//ジグの厚み半分をマイナス
				zz = zz - DIFF_SUCTIONCUP;								//サクションカップの高さの差をマイナス
				double xx = GrooveRidgeX + ReadValueData(AlgnJigRad);	//山（Xが一番小さい所）にジグの半径を足す
				fprintf(stdout, "GROOVE Xoffset:%0.2f Zoffset:%0.2f\n", xx, zz);
				//今の値から±5mm以上 → 書き込まない
				if (!calibInRange(algnStoneX, xx) || !calibInRange(algnStoneZ, zz)) { endMsg = 3; break; }
				//パラメータをセット
				SetValueData(algnStoneZ, (float)zz);	//砥石の Zoffset	
				SetValueData(algnStoneX, (float)xx);	//砥石の Xoffset
			}
			//=====面取り砥石なら
			else if (WheelSelect == SafetyLower || WheelSelect == SafetyUpper) {
				//テーブルの整理（前が空いているので詰める）
				int start = 0, N = 0;
				for (int i = 0; i < 40; ++i) {
					if (StalTabelZ[i] != 0.0 && StalTabelX[i] != 0.0) {
						start = i;
						break;
					}
				}
				N = 40 - start;
				double minX = 100.0;
				for (int i = 0; i < N; ++i) {
					if (StalTabelZ[start + i] == 0.0 && StalTabelX[start + i] == 0.0) {
						break;
					}
					else {
						StalTabelZ[i] = StalTabelZ[start + i];
						StalTabelX[i] = StalTabelX[start + i];
						//同時にMINを探す
						if (StalTabelX[i] < minX) minX = StalTabelX[i];
					}
				}
				fprintf(stdout, "<<<<S-TABLE N= %d >>>>>>\n", N);
				for (int i = 0; i < N; ++i) {
					fprintf(stdout, "%0.2f,%0.2f\n", StalTabelZ[i], StalTabelX[i]);
				}
				//最小二乗法で頂点を求める
				double zz, xx;
				bool succeed = QuadraticFitting(StalTabelZ, StalTabelX, N, &zz, &xx);
				zz = zz - ReadValueData(AlgnJigThic) / 2.0; //結果ｚからジグの厚み半分(1.25mm)をマイナスする
			//	zz = zz + DIFF_SUCTIONCUP;					///サクションカップの高さの差をプラス
				zz = zz - DIFF_SUCTIONCUP;					///サクションカップの高さの差をマイナス
				xx = minX + ReadValueData(AlgnJigRad);		//頂点にジグの半径(25mm)を足す ★式で求めたxxはなまっているので使わない
			//	fprintf(stdout, "Safety TOP X:%0.2f Z:%0.2f\n", xx, zz);
				//パラメータをセット
				const double LOWER_Z = -1.56;	//下側の切削中心のZ差分 Z1
				const double LOWER_X = +1.18;	//下側の切削中心のX差分
				const double UPPER_Z = +1.30;	//上側の切削中心のZ差分 Z2 Z1とZ2の差 = 2.86
				const double UPPER_X = +1.44;	//上側の切削中心のX差分
				//今の値から±5mm以上 → 4つとも書き込まない
				if (!calibInRange(Wheel8_Zoffset, zz + LOWER_Z) || !calibInRange(Wheel8_Xoffset, xx + LOWER_X) ||
				    !calibInRange(Wheel9_Zoffset, zz + UPPER_Z) || !calibInRange(Wheel9_Xoffset, xx + UPPER_X)) {
					fprintf(stdout, "SAFETY LOW X:%0.2f Z:%0.2f / UPP X:%0.2f Z:%0.2f (not changed)\n",
					        (xx + LOWER_X), (zz + LOWER_Z), (xx + UPPER_X), (zz + UPPER_Z));
					endMsg = 3;
					break;
				}
				SetValueData(Wheel8_Zoffset, (float)(zz + LOWER_Z));	//Lowerの Zoffset	
				SetValueData(Wheel8_Xoffset, (float)(xx + LOWER_X));	//Lowerの Xoffset
				SetValueData(Wheel9_Zoffset, (float)(zz + UPPER_Z));	//Upperの Zoffset	
				SetValueData(Wheel9_Xoffset, (float)(xx + UPPER_X));	//Upperの Xoffset
				fprintf(stdout, "SAFETY LOW X:%0.2f Z:%0.2f\n", (xx + LOWER_X), (zz + LOWER_Z));
				fprintf(stdout, "SAFETY UPP X:%0.2f Z:%0.2f\n", (xx + UPPER_X), (zz + UPPER_Z));
			}
		}
		break;

	//マニュアルキャリブレーションの場合
	case ALG_M_JOG_MOVE:
		jogNow = jog_getval();
		//回した（左に回すと＋、右に回すとー）
		if (jogPrev != jogNow) {
			motorCnt = jogNow - jogPrev; //
			jogPrev = jogNow;
			motorCnt = motorCnt * StepMultiZ;	//逓倍数を掛ける
		//	fprintf(stdout, "%d\n", motorCnt);
			JobAlgnState = ALG_M_JOG_MOVE_WAIT;	//完了へ
		}
		//回していなかったら何もしない意
		else {
			delay_ms(1); //Delay
		}
		//JOGをPUSHしたら、PUSH時間計測へ
		if (digital_read(GPIO_JOG_S)) {
			timer = common_timer;
			JobAlgnState = ALG_M_PUSH_TIME_CHECK;	//JOG PUSH時間計測
		}
		break;

	case ALG_M_JOG_MOVE_WAIT:
		delay_ms(1); //高速で実行されると滑る可能性ある  ★これは滑っている可能性があるので再考★
		//正転
		if (motorCnt > 0)
		{
			if (selectM == SELECT_X) {
				x_motor_forward();	//X軸正転
			}
			else if (selectM == SELECT_Z) {
				z_motor_forward();	//Z軸正転
			}
			--motorCnt;
		}
		//逆転
		else if (motorCnt < 0)
		{
			if (selectM == SELECT_X) {
				x_motor_backward();	// X軸逆転
			}
			else if (selectM == SELECT_Z) {
				z_motor_backward(); // Z軸逆転
			}
			++motorCnt;
		}
		else //motorCnt = 0
		{
			JobAlgnState = ALG_M_JOG_MOVE; //JOG数だけ動かしたらJOG監視へ…
		}
		break;

	case ALG_M_PUSH_TIME_CHECK:
		//長押しで原点復帰、終わり
		if (digital_read(GPIO_JOG_S) && abs(common_timer - timer) >= TIMEms(2000)) {
			xAfter = (double)X_FEEDstp(x_position);
			zAfter = (double)Z_FEEDstp(z_position);
			//まったく変化がなければアライメントを更新しない
			if (xAfter == xBefore && zAfter == zBefore) {
				fprintf(stdout, "Alignment was no changes, So not update\r\n");
			}
			else {
				fprintf(stdout, "AlignE  X:%6.3f(mm) Z:%6.3f(mm)\r\n", xAfter, zAfter);
				BaseIntervalSet(DefaultPPS);	//速度戻す
				x_motor_initial();	//X軸の電流を戻す
				z_motor_initial();	//Z軸の電流を戻す
				//X軸をXXmm後退させる
				x_destination = x_position - X_FEEDmm(10);
				x_mv_phase = PhaseBegin; //x_move() を起動
				///------アライメントに反映する------//
				fprintf(stdout, "[Before] algnStoneX:%0.3f(mm) algnStoneZ:%0.3f(mm)\n", ReadValueData(algnStoneX), ReadValueData(algnStoneZ));
				algnTmpX = ReadValueData(algnStoneX); //一旦現在のアライメントを取得
				algnTmpX += xAfter - ReadValueData(AlgnXmagin) - xBefore; //現在値から加算 44.16 - 3 - 42 = -0.84
				algnTmpZ = ReadValueData(algnStoneZ); //一旦現在のアライメントを取得
				algnTmpZ += zAfter - zBefore;//現在値から加算
				//今の値から±5mm以上 → 書き込まない 2026-12-11
				if (calibInRange(algnStoneX, algnTmpX) && calibInRange(algnStoneZ, algnTmpZ)) {
					SetValueData(algnStoneX, algnTmpX);
					SetValueData(algnStoneZ, algnTmpZ);
				}
				fprintf(stdout, "[After ] algnStoneX:%0.3f(mm) algnStoneZ:%0.3f(mm)\n", ReadValueData(algnStoneX), ReadValueData(algnStoneZ));
				fprintf(stdout, " *****Please execute command 'EEP C' *****\r\n");
			}
			JobAlgnState = ALG_X_BACK;	//X退避へ
			ManualStoneCalib = false; //フラグをOFFに
			break;
		}
		//JOG PUSHがOFFになったら短押しならX,Z選択を切り替えてJOGチェックに戻る
		if (!digital_read(GPIO_JOG_S)) {
			timer = common_timer;
			if (selectM == SELECT_X) {
				selectM = SELECT_Z;
				fprintf(stdout, "<<<Select Z>>>\r\n");
			}
			else {
				selectM = SELECT_X;
				fprintf(stdout, "<<<Select X>>>\r\n");
			}
			JobAlgnState = ALG_M_JOG_MOVE;
		}
		break;
	//----マニュアルキャリブレーション---------------

	//----UIからのマニュアルキャリブレーション（JOGダイヤルなし）----
	case ALG_U_WAIT:
		if (UiCalibReq == 1) {			//X/Zを動かす
			int um = UiCalibUm;
			int axis = UiCalibAxis;
			UiCalibReq = 0;
			double nowD = (axis == SELECT_X) ? (double)X_FEEDstp(x_position) - xBefore
			                                 : (double)Z_FEEDstp(z_position) - zBefore;
			double nextD = nowD + (double)um / 1000.0;
			if (nextD > MANUAL_CALIB_RANGE_MM || nextD < -MANUAL_CALIB_RANGE_MM) {
				fprintf(stdout, "Manual calib range over!! %0.3f(mm)\n", nextD);
				motorCnt = 0;
			}
			else {
				motorCnt = (axis == SELECT_X) ? X_FEEDum(um) : Z_FEEDum(um);
			}
			selectM = axis;
			JobAlgnState = ALG_U_JOG_MOVE;
		}
		else if (UiCalibReq == 2 || UiCalibReq == 3) {	//完了(記録) / 取消し
			bool save = (UiCalibReq == 2);
			UiCalibReq = 0;
			xAfter = (double)X_FEEDstp(x_position);
			zAfter = (double)Z_FEEDstp(z_position);
			BaseIntervalSet(DefaultPPS);	//速度戻す
			x_motor_initial();	//X軸の電流を戻す
			z_motor_initial();	//Z軸の電流を戻す
			if (save) {
				fprintf(stdout, "AlignE  X:%6.3f(mm) Z:%6.3f(mm)\r\n", xAfter, zAfter);
				fprintf(stdout, "[Before] algnStoneX:%0.3f(mm) algnStoneZ:%0.3f(mm)\n", ReadValueData(algnStoneX), ReadValueData(algnStoneZ));
				//X: 開始位置はジグと砥石の間に余白(AlgnXmagin)があるので、動かした量から余白を引く（JOG版と同じ式）
				//   Xを動かしていなければ記録しない（Zだけ直したときにXが余白分ずれないように）
				bool setX = (xAfter != xBefore);
				bool setZ = (!isFlat && zAfter != zBefore);	//平砥石は Z を使わないので記録しない（自動と同じ）
				algnTmpX = ReadValueData(algnStoneX) + (xAfter - xBefore) - ReadValueData(AlgnXmagin);
				algnTmpZ = ReadValueData(algnStoneZ) + (zAfter - zBefore);
				//今の値から±5mm以上 → どちらも書き込まない 2026-12-11
				if ((setX && !calibInRange(algnStoneX, algnTmpX)) || (setZ && !calibInRange(algnStoneZ, algnTmpZ))) {
					endMsg = 3;
				}
				else {
					if (setX) SetValueData(algnStoneX, (float)algnTmpX);	//VDATAでRPiへ
					if (setZ) SetValueData(algnStoneZ, (float)algnTmpZ);
				}
				fprintf(stdout, "[After ] algnStoneX:%0.3f(mm) algnStoneZ:%0.3f(mm)\n", ReadValueData(algnStoneX), ReadValueData(algnStoneZ));
			}
			else {
				fprintf(stdout, "Manual calibration canceled (not saved)\n");
				if (endMsg == 0) endMsg = 1;
			}
			//X軸を10mm後退させる → 原点復帰 → 終わり
			x_destination = x_position - X_FEEDmm(10);
			x_mv_phase = PhaseBegin; //x_move() を起動
			ManualStoneCalib = false;
			UiManualCalib = false;
			JobAlgnState = ALG_X_BACK;	//X退避へ
		}
		else {
			delay_ms(1);
		}
		break;

	case ALG_U_JOG_MOVE:
		delay_ms(1); //JOGと同じ速さ（1ms/ステップ = 5mm/s）
		if (motorCnt > 0) {
			if (selectM == SELECT_X) x_motor_forward();	//X軸正転（砥石に近づく）
			else                     z_motor_forward();	//Z軸正転
			--motorCnt;
		}
		else if (motorCnt < 0) {
			if (selectM == SELECT_X) x_motor_backward();	//X軸逆転（砥石から離れる）
			else                     z_motor_backward();	//Z軸逆転
			++motorCnt;
		}
		else {
			//開始位置からの移動量(mm)をRPiへ
			snprintf(msg, sizeof(msg), "ALGN_POS,%0.3f,%0.3f\r\n",
			         (double)X_FEEDstp(x_position) - xBefore, (double)Z_FEEDstp(z_position) - zBefore);
			PiSerialPuts(msg);
			JobAlgnState = ALG_U_WAIT;
		}
		break;
	//----UIからのマニュアルキャリブレーション ここまで----

		//メカのキャリブレーション確認の完了待ち
	case ALG_T_WAIT:
		if (stnAlgChkPhase == PhaseExit) {
			JobAlgnState = ALG_X_BACK;	//X退避へ
		}
		break;

		//終了処理。まずX退避を待つ
	case ALG_X_BACK:
		if (x_mv_phase == PhaseExit) {
			//全軸、原点をOFFにする
			//B_OriginKnown = false;
			//X_OriginKnown = false;
			//Z_OriginKnown = false;
			x_hp_phase = PhaseBegin; 	//X軸 原点復帰割り込みスタート
			z_hp_phase = PhaseBegin; 	//Z軸 原点復帰割り込みスタート
			b_hp_phase = PhaseBegin; 	//B軸 原点復帰割り込みスタート
			JobAlgnState = ALG_HOME_WAIT;	//原点復帰待つ
		}
		break;

	case ALG_HOME_WAIT:
		if (x_hp_phase == PhaseExit && z_hp_phase == PhaseExit && b_hp_phase == PhaseExit) {
			JobAlgnState = ALG_COMPLETE;	//終わりへ
		}
		break;

	case ALG_COMPLETE:
		JobAlgnState = ALG_IDLE;	// 状態をアイドルに戻す
	//	JobState = JST_IDLE;	//グローバル状態をアイドルに戻す
		JobId = JID_NOP;		//JOBなし
		Cmd_puts("JOB_ALIGN_DONE\r\n");
		//Qtにアライメント完了を送信（UIマニュアルの取消し/STOPは別の通知）
		if (endMsg == 1)      PiSerialPuts("ALGN_CANCEL\r\n");
		else if (endMsg == 2) PiSerialPuts("ALGN_ERROR\r\n");
		else if (endMsg == 3) PiSerialPuts("ALGN_ERROR,RANGE\r\n");	//今の値から±5mm以上違うので書き込まなかった
		else                  PiSerialPuts("ALGN_DONE\r\n");//完了通知
		endMsg = 0;
		break;

	case ALG_ERROR:
		Cmd_puts("JOB_ALIGN_ERROR\r\n");
		//Qtにエラーを送信
		PiSerialPuts("ALGN_ERROR\r\n");//Error通知
		JobAlgnState = ALG_IDLE;	// 状態をアイドルに戻す
	//	JobState = JST_IDLE;	//グローバル状態をアイドルに戻す
		JobId = JID_NOP;		//JOBなし
		break;
	}
}


/// <summary>
/// マテリアルトレース／形状トレース／ジグを使ってアライメント
/// </summary>
/// <param name="traceFlg">false:マテリアル測定、true:形状トレース</param>
/// <param name="TraceAlignment"> 0:アライメントじゃない、1:アライメント、2:テスト
void JobTrace(bool traceFlg)
{
	enum
	{
		TRC_IDLE,
		TRC_BEGIN,
		TRC_WAIT,
		TRC_STOP,		//緊急停止
		TRC_COMPLETE,	//正常終了
		TRC_ERROR,
		//TRC_ORG_COMPLETE, //原点復帰を伴う終了
		//TRC_ORG_WAIT,
		TRC_DONE
	};

	//緊急停止のしくみ
	if (StopFlag == true) {
		JobTraceState = TRC_STOP;
		StopFlag = false;
	}

	switch (JobTraceState) {
		//アイドル
	case TRC_IDLE:
		break;

		//開始
	case TRC_BEGIN:
		if (!B_OriginKnown || !X_OriginKnown || !Z_OriginKnown || !T_OriginKnown) {
			JobTraceState = TRC_ERROR;
			break;
		}
		//★メカ割り込みスタート★
		if (traceFlg) {
			//形状トレース
			tracePhase = PhaseBegin; //厚み測定が失敗してもここにくるはず
			ShapeDataExists = false; //形状トレースなら「Shapeデータありますフラグ」をOFF
			fprintf(stdout, "////Shape Trace Start////\r\n");
		}
		else {
			//マテリアルトレース
			mtracePhase = PhaseBegin; 
			fprintf(stdout, "////Material Trace Start////\r\n");
		}
		JobTraceState = TRC_WAIT;
		break;

	case TRC_WAIT:
		if (traceFlg) {
			if (tracePhase == PhaseExit) {
				//形状トレース終了
				JobTraceState = TRC_COMPLETE;
			}
		}
		else {
			if (mtracePhase == PhaseExit) {
				//マテリアルトレース終了
				JobTraceState = TRC_COMPLETE;
			}
		}
		break;

		//緊急停止
	case TRC_STOP:
		MaterialTraceAuto = false;	//オートで動くフラグOFFにしないとZ軸が原点復帰しない
		//トレース割り込みステータスを強制変更
		if (traceFlg) {
			tracePhase = 17;	//TRC_TraceDone ★直値はやめた方がよい
		}
		else {
			mtracePhase = 11;	//MTRC_TraceDone ★直値はやめた方がよい
		}
		//終了へ
		JobTraceState = TRC_DONE;
		break;

		//測定終了
	case TRC_COMPLETE:
		//エラーフラグがONならエラーへ
		if (TraceErrStatus != 0 || MtraceErrStatus != 0) {
			MaterialTraceAuto = false;	//オートで動くフラグOFFにしないとZ軸が原点復帰しない
			JobTraceState = TRC_ERROR;
			break;
		}
	//	JobId = JID_NOP; //厚み測定失敗→形状測定→厚み測定 が動かなくなるので削除
		//アライメントじゃないときにデータ処理
		if (TraceAlignment == 0) {
			//形状トレース(Shapeデータ)なら----------
			if (traceFlg) {
				Cmd_puts("JOB_SHAPE_TRACE_DONE\r\n");

				//スタイラス補正（1200ポイント）
				stylus_revise(TraceData, TraceData); //これは問題ではない
				//移動平均
				simplLPF(TRACE_DATA_LEN, TraceData, TraceData, 8); //これは問題ではない

				//デバッグ出力
				dataReduceSpl2(TraceData, MaterialData); //データを1200から1000に間引く
				fprintf(stdout, "=======Mecha Trace Data=====\nRR\n");
				for (int i = 0; i < 1000; i += 1) {
					//double theta = 2.0 * 3.1415 * (double)(i) / 1000.0;
					//int xx = (int)((double)MaterialData[i] * sin(theta));
					//int yy = (int)((double)MaterialData[i] * cos(theta));
					//fprintf(stdout, "%d,%d,%d\r\n", MaterialData[i], xx, yy);
					fprintf(stdout, "%d,", MaterialData[i]);
				}
				fprintf(stdout, "\n");
				ShapeDataExists = true;	//Shapeデータあります
			}
			//マテリアルデータなら---------------
			else {
				Cmd_puts("JOB_MATERIAL_TRACE_DONE\r\n");
				//スタイラス補正（1200ポイント）
				stylus_revise(MaterialData, MaterialData);
				//移動平均
				simplLPF(TRACE_DATA_LEN, MaterialData, MaterialData, 8); //最低限する
				//データを1200から1000に間引く
				dataReduceSpl2(MaterialData, MaterialData);

				//デバッグ出力
				fprintf(stdout, "--- Material Data ---\nRR\r\n");
				uint64_t total = 0;
				for (int i = 0; i < 1000; ++i) {
					fprintf(stdout, "%d,", MaterialData[i]);
					total += MaterialData[i];
				}
				fprintf(stdout, "DIAMETER:%d(um)\r\n", total / 1000 * 2);

				//マテリアルデータをラズパイに送信する
				RpiMaterialDataSend();
			}
		}
		//アライメントの時
		else {
			Cmd_puts("JOB_ALIGNMENT_TRACE_DONE\r\n");
			//Qtにアライメント完了を送信
			PiSerialPuts("ALGN_DONE\r\n");//完了通知
		}
		//終了へ
		JobTraceState = TRC_DONE;
		break;

	case TRC_ERROR:
		BaseIntervalSet(DefaultPPS); //速度戻す
		if (traceFlg) {
			//トレースエラーメッセージ
			if (TraceErrStatus != 0) {
				sprintf(message, "JOB_TRACE_ERROR! [%d]\r\n", MtraceErrStatus); Cmd_puts(message);
			}
		}
		else {
			//マテリアルトレーススエラーメッセージ
			if (MtraceErrStatus != 0) {
				sprintf(message, "JOB_MTRACE_ERROR! [%d]\r\n", MtraceErrStatus); Cmd_puts(message);
			}
		}
		//アライメントなら
		if (TraceAlignment == 1) {
			//Qtにエラーを送信（9: 今の値から±5mm以上違うので書き込まなかった 2026-12-11）
			PiSerialPuts(TraceErrStatus == 9 ? "ALGN_ERROR,RANGE\r\n" : "ALGN_ERROR\r\n");//Error通知
		}
		fprintf(stdout, "Trace Error!!\r\n");
		//終了へ
		JobTraceState = TRC_DONE;
		break;
	
	//	//各軸を原点復帰させる
	//case TRC_ORG_COMPLETE:
	//	x_hp_phase = PhaseBegin; 	//X軸 原点復帰
	//	z_hp_phase = PhaseBegin; 	//Z軸 原点復帰
	//	b_hp_phase = PhaseBegin; 	//B軸 原点復帰
	//	JobTraceState = TRC_ORG_WAIT;	//原点復帰待ちへ
	//	break;
	//
	//	//X,Z,Bの原点復帰を待つ
	//caseTRC_ORIGIN_WAIT1:
	//	if (x_hp_phase == PhaseExit && z_hp_phase == PhaseExit && b_hp_phase == PhaseExit) {
	//		JobTraceState = TRC_DONE;	//原点復帰を待つ
	//	}
	//	break;

	case TRC_DONE:
		// この状態をアイドルに戻す
		JobTraceState = TRC_IDLE;
		//厚み測定が失敗したときにもここに来るのでそれをチェックして
		if (JobThickTrcState == 0) {
			//厚み測定が停止していたらJOBを終了させる ☆☆☆忘れるな☆☆☆
			JobId = JID_NOP;	//JOBなし
		}
		//else {
		//	//そうでなければJOBタスクは止めない
		//	JobId = JID_THICK;
		//}
		break;

	default:
		break;
	}
}

/* 使わない
/// <summary>
/// 1200ポイントの厚みデータ(int)上と下を1000ポイントの2次元配列(short)に間引いて格納
/// </summary>
/// <param name="inArray">入力データ(um)</param>
/// <param name="outArray">出力データ(um)</param>
static void dataReduceSpl(int inArrayUp[], int inArrayDn[], short outArrayUpDn[][2])
{
	double interval = (double)TRACE_DATA_LEN / (double)PATH_DATA_LEN; // 1200/1000=1.2
	for (int i = 0; i < PATH_DATA_LEN; i++)
	{
		int j = (int)((double)i * interval);
		outArrayUpDn[i][0] = (short)inArrayUp[j];
		outArrayUpDn[i][1] = (short)inArrayDn[j];
	}
}
*/


/// <summary>
/// 厚みトレース
/// </summary>
/// <param name=""></param>
void JobThick(void)
{
	enum
	{
		THI_IDLE,
		THI_BEGIN,
		THI_WAIT,
		THI_RE_TRACE,	//外れたら再度形状トレース
		THI_STOP,		//緊急停止
		THI_COMPLETE,
		THI_ERROR,
	};

	//緊急停止のしくみ
	if (StopFlag == true) {
		JobThickTrcState = THI_STOP;
		StopFlag = false;
	}

	switch (JobThickTrcState) {
		//アイドル
	case THI_IDLE:
		break;

		//開始
	case THI_BEGIN:

#ifdef THICK_NO_SHAPE
		//45○のレンズ
		for (int i = 0; i < TRACE_DATA_LEN; i++) {
			TraceData[i] = 22500;
		}
		ShapeDataExists = true; //フラグをONにする
#endif
		//原点か？
		if (!B_OriginKnown || !X_OriginKnown || !Z_OriginKnown || !T_OriginKnown) {
			ThickErrStatus = 1;	//エラー番号1
			JobThickTrcState = THI_ERROR;
			fprintf(stdout, "Not Origin!!\r\n");
		}
		//Shapeデータがあるか？
		else if (!ShapeDataExists) {
			ThickErrStatus = 2;	//エラー番号2
			JobThickTrcState = THI_ERROR;
			fprintf(stdout, "No Shape Data!!\r\n"); 
		}
		//開始条件OKなら…
		else {
			//★メカ割り込みスタート★
			thickPhase = PhaseBegin;
			JobThickTrcState = THI_WAIT;
		}
		break;

		//メカの厚み測定完了待ち
	case THI_WAIT:
		if (thickPhase == PhaseExit) {
			JobThickTrcState = THI_COMPLETE;
		}
		break;

		//JOBタスクの形状トレース完了待ち ★新設★ 厚み測定が失敗したら形状測定をしてから再び厚み測定する
	case THI_RE_TRACE:
		if (JobTraceState == PhaseIdle)  //PhaseExit でなく PhaseIdle なので注意
		{
		//	JobId = JID_THICK;				//ここでやってもこのタスク自体が回らないので意味なし
			JobThickTrcState = THI_BEGIN;	//厚み測定タスクを最初から始める
		}
		break;

		//緊急停止
	case THI_STOP:
		//厚み測定メカ割り込みステータスを強制変更
		thickPhase = 14;	//THI_TraceDone
		ThickErrStatus = -1;	//とりあえず緊急停止は(-1)にする
		JobThickTrcState = THI_COMPLETE;
		break;

		//終わり
	case THI_COMPLETE:
		//成功なら厚みデータをラズパイに送信
		if (ThickErrStatus == 0) {
			Cmd_puts("JOB_THCIK_DONE\r\n");
			//データを1200から1000に間引く
			dataReduceSpl2(ThickDataUp, ThickDataUp);
			dataReduceSpl2(ThickDataDn, ThickDataDn);
			//移動平均→形がきれいなのでそのままラスパイに送ることにする
			//simplLPF(TRACE_DATA_LEN, ThickDataUp, ThickDataUp, 32);
			//simplLPF(TRACE_DATA_LEN, ThickDataDn, ThickDataDn, 32);
			//上下のデータを２次元配列にまとめる
			for (int i = 0; i < PATH_DATA_LEN; ++i) {
#if true		//マイナスを許す(-32768～32767)
				ThickDataUpDn[i][0] = (int16_t)ThickDataUp[i];
				ThickDataUpDn[i][1] = (int16_t)ThickDataDn[i];
#else
				//マイナスを許可しない
				int tmp;
				tmp = ThickDataUp[i] < 0 ? 0 : ThickDataUp[i];
				ThickDataUpDn[i][0] = (uint16_t)tmp;
				tmp = ThickDataDn[i] < 0 ? 0 : ThickDataDn[i];
				ThickDataUpDn[i][1] = (uint16_t)tmp;
#endif
			}
			//追加でShapeデータも送る 
			dataReduceSpl2(TraceData, ThickDataUp); //データを1200から1000に間引いて★ThickDataUpバッファに入れる 20261005
			for (int i = 0; i < PATH_DATA_LEN; ++i) {
				ThickDataUpDn[i][2] = (uint16_t)ThickDataUp[i]; //ThickDataUpDn[][2]に入れる
			}
			//デバッグ
			fprintf(stdout, "No,ThickUp,ThickDown,Thickness\r\n");
		//	for (int i = 0; i < 1000; i += 20) fprintf(stdout, "%3d,%d,%d,%d\r\n", i, ThickDataUpDn[i][0], ThickDataUpDn[i][1], (uint16_t)ThickDataUpDn[i][2]);
			for (int i = 0; i < 1000; i += 20) fprintf(stdout, "%3d,%d,%d,%d\r\n", i, ThickDataUpDn[i][0], ThickDataUpDn[i][1], (uint16_t)ThickDataUpDn[i][0] - ThickDataUpDn[i][1]);

			//厚みデータをラズパイに送信する
			fprintf(stdout, "Thickness Data send to RPi...\r\n");
			RpiThickDataSend();
		}
		//ThickErrStatus=-1なら緊急停止
		else if(ThickErrStatus == -1) {
			//データ処理しない
		}
#if true 
		//★新設★ 厚み測定が失敗したら形状測定をしてから再び厚み測定する
		else if (ThickErrStatus == 3 || ThickErrStatus == 4 || ThickErrStatus == 5) { //厚み測定で外れたら…
			JobTraceState = JST_BEGIN;	//マテリアルトレースを起動する
			JobThickTrcState = THI_RE_TRACE; //このタスク状態は「形状トレース完了待ち」へ
			break; //必須
		}
#endif
		//それ以外のエラーは・・・
		else {
			JobThickTrcState = THI_ERROR;
			break; //★これがないと"THI_ERROR"にいかないので必須★
		}
		JobThickTrcState = THI_IDLE;	// 状態をアイドルに戻す
		JobId = JID_NOP;		//JOBなし
		break;

	case THI_ERROR:
		BaseIntervalSet(DefaultPPS); //速度戻す
		JobThickTrcState = THI_IDLE;	// 状態をアイドルに戻す
		JobId = JID_NOP;		//JOBなし
		if (ThickErrStatus != 0) {	//エラーあり
			sprintf(message, "JOB_THICK_ERROR!!(%d) \r\n", ThickErrStatus); Cmd_puts(message);
		}
		break;

	default:
		break;
	}
}




