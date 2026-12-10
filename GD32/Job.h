#pragma once

#include <stdbool.h>
#include <stdint.h>

enum JobId
{
	JID_NOP,		//仕事がないとき
	JID_BCUT,		//ヤゲン加工処理
	JID_GCUT,		//溝掘り加工処理
	JID_STONE_ALIGN,		//アライメント
	JID_MTRACE,		//マテリアルトレース
	JID_TRACE,		//形状トレース
	JID_THICK,		//厚み測定
	JID_HOGE2		//ほげ2
};

enum JobState
{
	JST_IDLE,			//アイドル
	JST_BEGIN,			//開始
	//JST_COMPLETE,		//完了
	//JST_ERROR			//エラー
};


// 切削アプローチの構造体
struct cutApproach {
	int approachX;
	int approachZ;
	int approachT;
	int differenX;
};

extern struct cutApproach CutApproach[];
//extern int	FirstCutTable[5][3];	//MAX 5回

extern int TraceAlignment;
extern int JobId;
//extern int JobState;
extern int JobCutState;
extern int JobAlgnState;
extern int JobTraceState;
extern int JobThickTrcState;

//UI manual wheel calibration (ALGNM/ALGNJ/ALGNE/ALGNC) 2026-12-10
extern bool UiManualCalib;		//true: manual calibration from UI (no JOG dial)
extern volatile int UiCalibReq;	//0:none 1:jog 2:end(save) 3:cancel
extern volatile int UiCalibAxis;	//0:X 1:Z
extern volatile int UiCalibUm;	//jog amount (um, signed)
extern int StopFlag;		//停止フラグ
//extern int NumberOfCut;		//規定カット数
//extern int CutLapCount;		//何回目のカットか

extern bool JobCutPrepare();

//===== 粗N回（RoughMulti）ストリーミング用 =====
// ・ToolPathStepX/Z/T の列0と列1を交互に使う（ダブルバッファ）
// ・CutApproach[1]が列0用、CutApproach[2]が列1用
extern volatile int RoughPassTotal;		//粗の総周回数 N (TPATH,RM で受信)
extern volatile int RoughPassRecv;		//最後に受信した周回番号 (1..N)
extern volatile bool RoughNextRxFlg;	//次周回データ(TPATH,RN)の受信完了フラグ（Rpicmd→Job）
extern volatile int RoughLapReady;		//展開済み（切削可能）の最大周回番号（Job→割込み）
extern volatile int RoughLapStarted;	//割込みが開始した周回番号（割込み→Job）
#define ROUGH_LAP_COL(lap)	(((lap) - 1) & 1)	//周回番号(1..N) → テーブル列(0/1)
extern bool JobCutPrepareRoughLap(int col);

//===== 仕上げ/鏡面 N回（FinishMulti）=====
// "TPATH,FN,砥石,N,d,データ" / "TPATH,PN,砥石,N,d,データ"  データは F1 と同じ X,Z,T
//  k周目(1..N)は 形 + (N-k)*d の位置を削る → 最後の周回で形どおり。周回の間は X を d だけ寄せる
extern int FinishPassTotal;		//N
extern int FinishPassStepUm;	//d (um) 1周ごとに寄せる量

//===== 給水（ポンプ）の周回ごとの切り替え =====
// TPATH の開始レコードのモードに "W<n>" が付いていたら周回ごとに切り替える（例 "F1W3", "RMW2"）
//   bit0: 最後以外の周回で給水  bit1: 最後の周回で給水
//   "W" がない（旧RPi/PCツール）なら -1 → 今まで通り切削中ずっと給水（EnablePump に従う）
extern int CutWaterMode;
extern volatile int CutLapNow;		//割込みが今切削している周回（1..）。0=まだ切削前
extern void JobMain(void);
extern void JobBevelCut(void);
extern void JobStoneAlignment(void);
extern void JobThick(void);
extern void SetTpathReadyFlg(int);
extern int WheelSelect;
extern bool MaterialTraceAuto;	//マテリアルトレースをAutoで実行するとき true
extern void dataReduceSpl2(int inArray[], int outArray[]);
extern double StalTabelX[40], StalTabelZ[40];

// mecha.c で使っている
//extern int toolPathArrayT[4800];	//CCMRAM
extern void DataExpand(int inArray[], int outArray[], int outLen);
