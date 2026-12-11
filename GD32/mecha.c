// mecha.c
//
//	mechanism control
//
//	距離計算単位=0.005mm (1/200mm)
//

#include <stdint.h>
#include <math.h>
#include "mecha.h"
#include "common.h"
#include "motor.h"
#include "MyFunc.h"
#include "Testcmd.h"
#include "Rpicmd.h"
#include "chuck.h"
#include "Job.h"

#pragma region 変数とか

//#define CHECK_SENSOR_EVERY_TIME

static enum
{
	ActionStop,
	ActionMotorB,
	ActionMotorX,
	ActionMotorZ,
	ActionMotorT,
	ActionMotorL,
	ActionMotorCK,
	ActionChuck,
	ActionCount
};

static char ResStr[80];
static  int b_motor_dir;
static  int x_motor_dir;
static  int z_motor_dir;
static  int t_motor_dir;
static  int l_motor_dir;
static  int ck_motor_dir;

uint32_t timer0_interval;
uint32_t timer6_interval;
uint32_t timer10_interval;
uint32_t timer11_interval;

bool XisMotorStall = true;
bool ChuckMotorStall = true;
int  ChuckTightenStep;	//チャックを締め付ける追加ステップ
int  ChuckAlifnFlg;		//チャックの動作指定  1=キャリブレーション、2=厚み測定

int testCmdAction;
int b_manual_count;	//テストコマンドのマニュアルステップ数
int x_manual_count;	//テストコマンドのマニュアルステップ数
int z_manual_count;	//テストコマンドのマニュアルステップ数
int t_manual_count;	//テストコマンドのマニュアルステップ数
int l_manual_count;	//テストコマンドのマニュアルステップ数
int ck_manual_count;//テストコマンドのマニュアルステップ数

//原点復帰済みステータス
bool B_OriginKnown;
bool X_OriginKnown;
bool Z_OriginKnown;
bool T_OriginKnown;
bool L_OriginKnown;
bool CK_OriginKnown;

//最初に原点復帰した時にONする
bool B_FirstOriginFlg;
bool X_FirstOriginFlg;
bool Z_FirstOriginFlg;
bool CK_FirstOriginFlg;

//原点ズレ確認用
int B_StaticPosition;
int B_OriginShift;
int X_OriginShift;
int Z_OriginShift;
int CK_OriginShift;

//各軸の原点位置（機械中心からの距離mm）
//static int	b_origin;
//static int	x_origin;
//static int	z_origin;
static int	t_origin;
static int	l_origin;

//各軸の位置
int b_position;
int x_position;
int z_position;
int t_position;
int l_position;
int ck_position;

//各軸の目的位置
int b_destination;
int x_destination;
int z_destination;
int t_destination;
int l_destination;
int ck_destination;

//X,Y軸の稼働 最小、最大範囲
int xPosMin;
int xPosMax;
int zPosMin;
int zPosMax;

/// プロトタイプ
void actionCut(void);
void actionChuck(void);
void actionStoneAlignment(void);
void actionStoneAlignmentCheck(void);
static void action_motorB();
static void action_motorX();
static void action_motorZ();
static void action_motorT();
static void action_motorL();
static void action_motorCK();

static void b_thp();
static void x_thp();
static void z_thp();
static void t_thp();
static void ck_thp();
static void b_move();
static void x_move();
static void z_move();
static void t_move();
static void l_move();
static void ck_move();

//HPフェーズ、MVフェーズ
int b_hp_phase;
int b_mv_phase;
int x_hp_phase;
int x_mv_phase;
int z_hp_phase;
int z_mv_phase;
int t_phase;
int t_mv_phase;
int l_mv_phase;
int ck_hp_phase;
int ck_mv_phase;
//int l_phase;
//int t_hp_phase;
//int l_hp_phase;

//カットフェーズ
int cutPhase;
int CutErrStatus;

//マテリアル測定フェーズ
int mtracePhase;
int MtraceErrStatus;

//形状トレースフェーズ
int tracePhase;
int TraceErrStatus;

//厚み測定フェーズ
int thickPhase;
int ThickErrStatus;

//チャックフェース
int chuckPhase;
int ChuckErrStatus;

//砥石のキャリブレーション
int stnAlgPhase;
int stnAlgStatus;
//厚みアライメント: 3つまとめて書くまでの値 2026-12-11
static float trcAlgnPendXp, trcAlgnPendZup;
//溝砥石の自動キャリブレーションの結果（Job.c で使う）2026-12-11
double GrooveRidgeZ;	//山の中心のZ(mm)（ジグ中心の位置）
double GrooveRidgeX;	//山の最小X(mm)
int GrooveFineN;		//細かい測定の点数（StalTabel に入っている）

//砥石のキャリブレーション確認
int stnAlgChkPhase;
int stnAlgChkStatus;


//エラーステータス
int	b_error_status = 0;
int	x_error_status = 0;
int	z_error_status = 0;
int	t_error_status = 0;
int	l_error_status = 0;
int	ck_error_status = 0;

//計測タイマー
static  int b_time;
static  int x_time;
static  int z_time;
static  int t_time;
static  int l_time;
static  int ck_time;
static  int cut_time;
static  int mtrace_time;
static  int trace_time;
static  int thick_time;
static  int chucking_time;
static  int stnAlg_time;
static  int stnAlgChk_time;

static char message[80];	//エラーメッセージ

static double sppedStepUp = 0.0;

int StallCounter = 0;

//モータ速度制御///
//Xモータ//
volatile int MotortSpeedX;
volatile bool MotortSpeedPheseX;
volatile int speedIntervalX;
//Zモータ//
volatile int MotortSpeedZ;
volatile bool MotortSpeedPheseZ;
volatile int speedIntervalZ;
//Bモータ//
volatile int MotortSpeedB;
volatile bool MotortSpeedPheseB;
volatile int speedIntervalB;

#define	B_HpPhaseNext(phs)	(b_time = common_timer, b_hp_phase = phs)
#define	B_MvPhaseNext(phs)	(b_time = common_timer, b_mv_phase = phs)
#define	B_PhaseTime		(common_timer - b_time)

#define	X_HpPhaseNext(phs)	(x_time = common_timer, x_hp_phase = phs)
#define	X_MvPhaseNext(phs)	(x_time = common_timer, x_mv_phase = phs)
#define	X_PhaseTime		(common_timer - x_time)

#define	Z_HpPhaseNext(phs)	(z_time = common_timer, z_hp_phase = phs)
#define	Z_MvPhaseNext(phs)	(z_time = common_timer, z_mv_phase = phs)
#define	Z_PhaseTime		(common_timer - z_time)

#define	T_PhaseNext(phs)	(t_time = common_timer, t_phase = phs)
#define	T_MvPhaseNext(phs)	(t_time = common_timer, t_mv_phase = phs)
#define	T_PhaseTime		(common_timer - t_time)

#define	L_PhaseNext(phs)	(l_time = common_timer, l_phase = phs)
#define	L_MvPhaseNext(phs)	(l_time = common_timer, l_mv_phase = phs)
#define	L_PhaseTime		(common_timer - l_time)

#define	CK_HpPhaseNext(phs)	(ck_time = common_timer, ck_hp_phase = phs)
#define	CK_MvPhaseNext(phs)	(ck_time = common_timer, ck_mv_phase = phs)
#define	CK_PhaseTime		(common_timer - ck_time)

#define	CutPhaseNext(phs)	(cut_time = common_timer, cutPhase = phs)
#define	CutPhaseTime		(common_timer - cut_time)

#define	mTracePhaseNext(phs) (mtrace_time = common_timer, mtracePhase = phs)
#define	mTracePhaseTime		(common_timer - mtrace_time)

#define	TracePhaseNext(phs)	(trace_time = common_timer, tracePhase = phs)
#define	TracePhaseTime		(common_timer - trace_time)

#define	ThickPhaseNext(phs)	(thick_time = common_timer, thickPhase = phs)
#define	ThickPhaseTime		(common_timer - thick_time)

#define	ChuckPhaseNext(phs)	(chucking_time = common_timer, chuckPhase = phs)
#define	ChuckPhaseTime		(common_timer - chucking_time)

#define	StnAlgPhaseNext(phs) (stnAlg_time = common_timer, stnAlgPhase = phs)
#define	StnAlgPhaseTime		(common_timer - stnAlg_time)

#define	StnAlgChkPhaseNext(phs) (stnAlgChk_time = common_timer, stnAlgChkPhase = phs)
#define	StnAlgChkPhaseTime		(common_timer - stnAlgChk_time)

#pragma endregion

/// <summary>
/// メカの初期化
/// </summary>
/// <param name=""></param>
void MechaInitial(void)
{
	B_OriginKnown = false;
	X_OriginKnown = false;
	Z_OriginKnown = false;
	T_OriginKnown = false;
	L_OriginKnown = false;
	CK_OriginKnown = false;
	b_position = 0;
	x_position = 0;
	z_position = 0;
	ck_position = 0;
	t_position = (-1);	//原点未
	l_position = (-1);	//原点未
	b_motor_dir = MotorDirStop;
	x_motor_dir = MotorDirStop;
	z_motor_dir = MotorDirStop;
	ck_motor_dir = MotorDirStop;

	//初期値はFLASE
	B_FirstOriginFlg = false;
	X_FirstOriginFlg = false;
	Z_FirstOriginFlg = false;

	//基本タイマーセット
	BaseIntervalSet(DefaultPPS); // 800*4=3200	1000000/3200 -> timer_interval=312
//	fprintf(stdout, "1000000(Hz) / %d(pps) = %d(timer_interval)\n", DefaultPPS, timer0_interval);
	
	motor_b_speed_set(MID_SPPED_B); // 800	500000/800 -> timer_interval=625
	motor_x_speed_set(MID_SPPED_X); // 800	500000/800 -> timer_interval=625
	motor_z_speed_set(MID_SPPED_Z); // 800	500000/800 -> timer_interval=625

	b_hp_phase = PhaseIdle;
	x_hp_phase = PhaseIdle;
	z_hp_phase = PhaseIdle;
	ck_hp_phase = PhaseIdle;

	//X,Zの最大、最小チェック用
//	float tmp;
//	tmp = ReadValueData(MinXis);
	xPosMin = X_FEEDmm(ReadValueData(MinXis));
//	tmp = ReadValueData(MaxXis);
	xPosMax = X_FEEDmm(ReadValueData(MaxXis));
//	tmp = ReadValueData(MinZis);
	zPosMin = Z_FEEDmm(ReadValueData(MinZis));
//	tmp = ReadValueData(MaxZis);
	zPosMax = Z_FEEDmm(ReadValueData(MaxZis));
//	fprintf(stdout, "X_MIN:%d X_MAX:%d Z_MIN:%d Z_MAX:%d\n", xPosMin, xPosMax, zPosMin, zPosMax);

	B_StaticPosition = 0; //テスト用 初期化はここだけ
}
	


/// <summary>
/// 基本割込み速度をセットする 
/// </summary>
/// <param name="pps"></param>
void BaseIntervalSet(uint32_t pps)
{
	if (pps < 20 || pps > 5000) return; //設定値を制限した
	timer0_interval = 1000000 / pps;
	sppedStepUp = 0.0;
}

/// <summary>
/// 基本割込み速度を読み出す
/// </summary>
uint32_t BaseIntervalRead(void)
{
	return (1000000 / timer0_interval);
}

/// <summary>
/// 基本割込み速度を変化させる
/// </summary>
/// <param name="pps"></param>
/// <param name="interval">大きいほど滑らか、小さいほど急激</param>
void BaseIntervalControl(uint32_t pps, int interval)
{
	static uint32_t	currentPps; //20261104
	uint32_t nowPps = (1000000 / timer0_interval);

	//最初に１回だけ呼ばれること
	if (sppedStepUp == 0.0) {
		currentPps = nowPps;
		sppedStepUp = ((double)pps - (double)nowPps) / (double)interval;
		//fprintf(stdout, "PPS Increase start\n");
	}
	else {
		if (nowPps < pps) {
			currentPps += (uint32_t)sppedStepUp;
			timer0_interval = 1000000 / currentPps;
		}
		else {
		}
	}
}


/// <summary>
/// Xモータ速度セット 
/// </summary>
void motor_x_speed_set(uint32_t pps)
{
	__disable_irq(); //割り込み禁止 <-あってもなくても変化なし
#if true
	timer6_interval = 500000 / pps;
#else
	timer6_interval = 1000000 / pps;
#endif
	__enable_irq(); //割り込み許可
}

/// <summary>
/// Xモータ速度読み出し
/// </summary>
uint32_t motor_x_speed_read(void)
{
#if true
	return (500000 / timer6_interval);
#else
	return (1000000 / timer6_interval);
#endif
}

/// <summary>
/// Zモータ速度セット 
/// </summary>
void motor_z_speed_set(uint32_t pps)
{
	__disable_irq(); //割り込み禁止
	timer10_interval = 1000000 / pps;
	__enable_irq(); //割り込み許可
}

/// <summary>
/// Zモータ速度読み出し
/// </summary>
uint32_t motor_z_speed_read(void)
{
	return (1000000 / timer10_interval);
}

/// <summary>
/// Bモータ速度セット
/// </summary>
void motor_b_speed_set(uint32_t pps)
{
	__disable_irq(); //割り込み禁止
	timer11_interval = 1000000 / pps;
	__enable_irq(); //割り込み許可
}

/// <summary>
/// Bモータ速度読み出し
/// </summary>
uint32_t motor_b_speed_read(void)
{
	return (1000000 / timer11_interval);
}


//
//	基本割込み
//
void mecha_time0(void)
{
	static int mechaTimeIntCount = 0;
	static int mechaTimeCount = 0;

	//// 3200ppsに設定されたら x5 =5秒で表示されるはず
	//if (++mechaTimeIntCount > (3200 * 3)) {
	//	fprintf(stderr, "MechaTime:%d\n", ++mechaTimeCount);
	//	mechaTimeIntCount = 0;
	//}

	//チャックは常時動かしとく
	chuck_time();

	//デバッグ用停止
	if (IntrFlg == false) {
		return;
	}
	//テストコマンド用モーター駆動アクション
	switch (testCmdAction)
	{
	case ActionStop:
		break;
	case ActionMotorB:
		action_motorB();
		break;
	case ActionMotorX:
		action_motorX();
		break;
	case ActionMotorZ:
		action_motorZ();
		break;
	case ActionMotorT:
		action_motorT();
		break;
	case ActionMotorL:
		action_motorL();
		break;
	case ActionMotorCK:
		action_motorCK();
		break;

	default:
		actionStop();
		break;
	}

	//T HP割込み
	if (t_phase != PhaseIdle) {
		t_thp();	// Tracer原点復帰割り込み
	}

	//T MV割込み
	if (t_mv_phase != PhaseIdle) {
		t_move();	// T軸移動
	}

	//L MV割込み
	if (l_mv_phase != PhaseIdle) {
		l_move();	// L軸移動
	}

	//切削割込み
	if (cutPhase != PhaseExit) {
		actionCut();	//切削 割り込み
	}

	//マテリアル測定
	if (mtracePhase != PhaseExit) {
		actionMaterialTrace();	//マテリアル測定 割り込み
	}

	//形状トレース
	if (tracePhase != PhaseExit) {
		actionTrace();	//形状トレース 割り込み
	}

	//厚み測定
	if (thickPhase != PhaseExit) {
		actionThickness();	//厚み測定 割り込み
	}

	//新チャックのシーケンス
	if (chuckPhase != PhaseExit) {
		actionChuck();	//新チャック割込み
	}

	//砥石のキャリブレーションのシーケンス
	if (stnAlgPhase != PhaseExit) {
		actionStoneAlignment();
	}

	//砥石のキャリブレーションチェックのシーケンス
	if (stnAlgChkPhase != PhaseExit) {
		actionStoneAlignmentCheck();
	}

		/*
	//CK HP割込み
	if (ck_hp_phase != PhaseIdle) {
		ck_thp();	// CK原点復帰割り込み
	}
	//CK MV割込み
	if (ck_mv_phase != PhaseIdle) {
		ck_move();	// CK軸移動
	}
	*/

	++speedIntervalB;
	++speedIntervalX;
	++speedIntervalZ;
}

/// <summary>
/// Xモータ割込み
/// </summary>
void mecha_time6(void)
{
	//static int mechaTimeIntCount = 0;
	//static int mechaTimeCount = 0;
	//デバッグ用停止
	if (IntrFlg == false) {
		return;
	}

	//// x秒で表示された
	//if (++mechaTimeIntCount > (800 * 3)) {
	//	fprintf(stdout, "       MechaTime6:%d\n", ++mechaTimeCount);
	//	mechaTimeIntCount = 0;
	//}
	
	//X HP割込み
	if (x_hp_phase != PhaseIdle) {
		x_thp();	// X原点復帰割り込み
	}
	//X MOVE割込み 
	if (x_mv_phase != PhaseIdle) {
		x_move();	// X_移動割り込み
	}
}

/// <summary>
/// Zモータ割込み
/// </summary>
void mecha_time10(void)
{
	//デバッグ用停止
	if (IntrFlg == false) {
		return;
	}

	//Z HP割込み
	if (z_hp_phase != PhaseIdle) {
		z_thp();	// Z原点復帰割り込み
	}
	//Z MOVE割込み
	if (z_mv_phase != PhaseIdle) {
		z_move();	// X_移動割り込み
	}
}

/// <summary>
/// Bモータ割込み ★チャックも制御する★
/// </summary>
void mecha_time11(void)
{
	//デバッグ用停止
	if (IntrFlg == false) {
		return;
	}
	//B HP割込み
	if (b_hp_phase != PhaseIdle) {
		b_thp();	// B原点復帰割り込み
	}
	//B MOVE割込み
	if (b_mv_phase != PhaseIdle) {
		b_move();	// B_移動割り込み
	}

	//CK HP割込み
	if (ck_hp_phase != PhaseIdle) {
		ck_thp();	// CK原点復帰割り込み
	}

	//CK MV割込み
	if (ck_mv_phase != PhaseIdle) {
		ck_move();	// CK軸移動
	}
}

/// <summary>
/// チェック原点復帰
/// </summary>
static void ck_thp()
{
	enum
	{
		CK_THP_Begin = PhaseBegin,
		CK_THP_Leave_HP,
		CK_THP_Feed,
		CK_THP_Feed_sd,
		CK_THP_Wait,
		CK_THP_Search_HP,
		CK_THP_Adjust,
		CK_THP_Settle,
		CK_THP_Error,
		CK_THP_End,
	};

	switch (ck_hp_phase)
	{
	case CK_THP_Begin:
#if true
		ck_motor_initial_IHOLD_IRUN_TCOOLTHRS_(3, MotDefCurCK, 5000, 10); //通常電流に戻す
#else
		//電流がデフォルトでないならデフォルトにする
		if (MotNowCurCK != MotDefCurCK) {
			ck_motor_initial_SmallCurrent(MotDefCurCK);
		}
#endif
		MotortSpeedB = MIN_SPPED_B;	//速度最低
		MotortSpeedPheseB = true;	//加速フェーズ
		motor_b_speed_set((uint32_t)MotortSpeedB);
	//	fprintf(stdout, "motor_b_speed_set:%d\n", MotortSpeedB);

		ck_error_status = 0;		//Errorステータス=0
		//毎回センサーをチェックする
		if (LHPsens)	//すでにセンサーONなら
		{
			CK_HpPhaseNext(CK_THP_Leave_HP);
		}
		else
		{
			CK_HpPhaseNext(CK_THP_Search_HP);
		}
		break;

	case CK_THP_Leave_HP:	//センサーから離れる
		ck_motor_forward();

		if (!LHPsens)
		{
			CK_HpPhaseNext(CK_THP_Feed);
		}
		else if (CK_PhaseTime >= TIMEms(3000))
		{
			ck_error_status = 1;
			CK_HpPhaseNext(CK_THP_Error);
		}
		break;

	case CK_THP_Feed:
		ck_motor_forward();
		if (LHPsens)
		{
			ck_error_status = 2;
			CK_HpPhaseNext(CK_THP_Error);
			fprintf(stdout, "%d,%d,%d\n", common_timer, b_time, CK_PhaseTime);
		}
		else if (CK_PhaseTime >= TIMEms(200))
		{
			MotortSpeedPheseB = false; //減速フェーズ
			CK_HpPhaseNext(CK_THP_Feed_sd);
		}
		break;

	case CK_THP_Feed_sd:
		ck_motor_forward();
		if (CK_PhaseTime >= TIMEms(300))
		{
			CK_HpPhaseNext(CK_THP_Wait);
		}
		break;

	case CK_THP_Wait:
		if (CK_PhaseTime >= TIMEms(200))
		{
			CK_HpPhaseNext(CK_THP_Search_HP);
			MotortSpeedPheseB = true; //加速フェーズ
			MotortSpeedB = MIN_SPPED_B;//速度最低
		}
		break;

	case CK_THP_Search_HP:
		ck_motor_backward();
		if (LHPsens)
		{
			ck_destination = (150);	//センサー半分 2逓倍で150くらいだった
			CK_HpPhaseNext(CK_THP_Adjust);
			MotortSpeedPheseB = false; //減速フェーズ
		}
		//タイムアウト監視
		else if (CK_PhaseTime >= TIMEms(5000))	//x秒待ち
		{
			ck_error_status = 3;
			CK_HpPhaseNext(CK_THP_Error);	//タイムアウトエラー
		}
		break;

	case CK_THP_Adjust:
		ck_motor_backward();
		--ck_destination;
		if (!LHPsens)
		{
			ck_error_status = 4;
			CK_HpPhaseNext(CK_THP_Error);
		}
		else if (ck_destination == 0)
		{
			CK_HpPhaseNext(CK_THP_Settle);
		}
		break;

	case CK_THP_Settle:
		if (CK_PhaseTime >= TIMEms(100))
		{
			//★ここで原点ズレをチェック
			if (!CK_FirstOriginFlg) {
				CK_FirstOriginFlg = true;
				CK_OriginShift = 0; //最初は不定なので0にする
			}
			else {
				CK_OriginShift = ck_position;
			}
			ck_position = 0;	//ここだけ0
			CK_HpPhaseNext(CK_THP_End);
		}
		break;

	case CK_THP_Error:
		CK_OriginKnown = false;	//非原点にする
		MotortSpeedPheseB = false; //減速フェーズにしておかないと次に低速からスタートしない
		ck_hp_phase = PhaseExit;
		sprintf(ResStr, "HOME_CK_ERROR %d\r\n", ck_error_status);
		Cmd_puts(ResStr);
		break;

	case CK_THP_End:
		ck_hp_phase = PhaseExit;
		PiSerialPuts("CIS,HOME\r\n");
		if (!CK_OriginKnown) fprintf(stdout, "<<<CK_THP Shift[%d]>>>\n", CK_OriginShift); //脱調チェック
		CK_OriginKnown = true;	//原点にする
		break;

	default:	// PhaseIdle はここに来る
		break;
	}
}

/// <summary>
/// チェック軸動作 原点をpos=0としたら、最大pos=8500 まで行く
/// </summary>
static void ck_move()
{
	enum
	{
		CK_Move_Begin = PhaseBegin,
		CK_Move_Move,
		CK_Move_Speed_DOWN,
		CK_Move_Settle,
		CK_Move_Error,
		CK_Move_End
	};

	switch (ck_mv_phase)
	{
	case CK_Move_Begin:
		//電流がデフォルトでないならデフォルトにする
		if (MotNowCurCK != MotDefCurCK) {
			ck_motor_initial_SmallCurrent(MotDefCurCK);
		//	fprintf(stdout, "ck_motor_initial_SmallCurrent:%d\n", MotDefCurCK);
		}
		ck_error_status = 0;
		MotortSpeedB = MIN_SPPED_B;	//速度最低
		MotortSpeedPheseB = true;	//加速フェーズ
		motor_b_speed_set((uint32_t)MotortSpeedB);
	//	fprintf(stdout, "motor_b_speed_set:%d\n", MotortSpeedB);
		CK_MvPhaseNext(CK_Move_Move);

	case CK_Move_Move:
		if (!CK_OriginKnown) {
			CK_MvPhaseNext(CK_Move_Error);
		}
		else if (ck_position < ck_destination)
		{
			ck_motor_forward();
		}
		else if (ck_position > ck_destination)
		{
			ck_motor_backward();
		}
		else // (ck_position == ck_destination)
		{
			CK_MvPhaseNext(CK_Move_Settle);
		}
		//差が??未満になったら減速フェースへ
		if (abs(ck_position - ck_destination) < (50 * 3)) {
			MotortSpeedPheseB = false; //減速フェーズ
			CK_MvPhaseNext(CK_Move_Speed_DOWN);
		}
		break;

	case CK_Move_Speed_DOWN:
		//前進 or 後退
		if (ck_position > ck_destination) {
			ck_motor_backward();
		}
		else if (ck_position < ck_destination) {
			ck_motor_forward();
		}
		else {	//ck_position == ck_destination
			CK_MvPhaseNext(CK_Move_Settle);
		}
		break;

	case CK_Move_Settle:
		if (CK_PhaseTime >= TIMEms(100))
		{
			CK_MvPhaseNext(CK_Move_End);
		}
		break;

	case CK_Move_Error:
		ck_error_status = 1;
		ck_mv_phase = PhaseExit;
		sprintf(ResStr, "MOVE_CK_ERROR %d\r\n", ck_error_status);
		Cmd_puts(ResStr);
		break;

	case CK_Move_End:
		ck_mv_phase = PhaseExit;
		Cmd_puts("MOVE_CK_READY\r\n");
		break;

	default:	// PhaseExit はここに来る
		break;
	}

}


/// <summary>
///	B軸 home position （上から見て時計回りに回ってセンサーを探すこと!）
///  原点はセンサーを踏んだ真ん中、加工はレンズの12時の位置から開始する
///	原点（直角）からマイナス方向（反対時計方向）にセンサーを探す
///	すでにセンサーONならプラス方向（時計方向）に動いてセンサーから離れる
/// B軸は４逓倍でギア比は1/24 なので 200 x 4 x 24 = 19200パルスで1周する（旧）
/// B軸は４逓倍でギア比は1/12 なので 200 x 4 x 24 =  9600パルスで1周する（新）
/// </summary>
static void b_thp()
{
	enum
	{
		B_THP_Begin = PhaseBegin,
		B_THP_Leave_HP,
		B_THP_Feed,
		B_THP_Feed_sd,
		B_THP_Wait,
		B_THP_Search_HP,
		B_THP_Adjust,
		B_THP_Settle,
		B_THP_Wait2,
		B_THP_Origin,
		B_THP_Origin_sd,
		B_THP_Settle2,
		B_THP_Error,
		B_THP_End,
	};


	switch (b_hp_phase)
	{
	case B_THP_Begin:
		//電流がデフォルトでないならデフォルトにする
		if (MotNowCurB != MotDefCurB) {
			b_motor_initial_SmallCurrent(MotDefCurB);
		}
		MotortSpeedPheseB = true;	//加速フェーズ
		MotortSpeedB = MIN_SPPED_B;	//速度最低
		motor_b_speed_set((uint32_t)MotortSpeedB);
		b_error_status = 0;		//Errorステータス=0

#ifdef CHECK_SENSOR_EVERY_TIME
		B_OriginKnown = false;
#endif
		//原点保持しているならいきなり初期位置へ
		if (B_OriginKnown)
		{
			B_HpPhaseNext(B_THP_Wait2);
		}
		//原点保持してないなら
		else 
		{
			if (BHPsens)	//すでにセンサーONなら
			{
				B_HpPhaseNext(B_THP_Leave_HP);
			}
			else
			{
				B_HpPhaseNext(B_THP_Search_HP);
			}
		}
		break;

	case B_THP_Leave_HP:	//センサーから離れる
		b_motor_forward();
		
		if (!BHPsens)
		{
			B_HpPhaseNext(B_THP_Feed);
		}
		else if (B_PhaseTime >= TIMEms(3000))
		{
			b_error_status = 1;
			B_HpPhaseNext(B_THP_Error);
		}
		break;

	case B_THP_Feed:
		b_motor_forward();
		
		if (BHPsens)
		{
			b_error_status = 2;
			B_HpPhaseNext(B_THP_Error);
			fprintf(stdout, "%d,%d,%d\n", common_timer, b_time, B_PhaseTime);
		}
		else if (B_PhaseTime >= TIMEms(200))
		{
			MotortSpeedPheseB = false; //減速フェーズ
			B_HpPhaseNext(B_THP_Feed_sd);
		}
		break;

	case B_THP_Feed_sd:
		b_motor_forward();
		//++b_position;
		if(B_PhaseTime >= TIMEms(300))
		{
			B_HpPhaseNext(B_THP_Wait);
		}
		break;

	case B_THP_Wait:
		if (B_PhaseTime >= TIMEms(200))
		{
			B_HpPhaseNext(B_THP_Search_HP);
			MotortSpeedPheseB = true; //加速フェーズ
			MotortSpeedB = MIN_SPPED_B;//速度最低
		}
		break;

	case B_THP_Search_HP:
		b_motor_backward();
		//--b_position;
		if (BHPsens)
		{
			b_destination = (150);	//センサー半分or BisSwitchDepth
			B_HpPhaseNext(B_THP_Adjust);
			MotortSpeedPheseB = false; //減速フェーズ
		}
		//タイムアウト監視
		else if (B_PhaseTime >= TIMEms(15000))	//x秒待ち
		{
			b_error_status = 3;
			B_HpPhaseNext(B_THP_Error);	//タイムアウトエラー
		}
		break;

	case B_THP_Adjust:
		b_motor_backward();
		//--b_position;
		--b_destination;
		if (!BHPsens)
		{
			b_error_status = 4;
			B_HpPhaseNext(B_THP_Error);
		}
		else if (b_destination == 0)
		{
			B_HpPhaseNext(B_THP_Settle);
		}
		break;

	case B_THP_Settle:
		if (B_PhaseTime >= TIMEms(100))
		{
			//★ここで原点ズレをチェック
			if (!B_FirstOriginFlg) {
				B_FirstOriginFlg = true; 
				B_OriginShift = 0; //最初は不定なので0にする
			}
			else {
				B_OriginShift = b_position;
			}
			b_position = 0;	//ここだけ0
			//移動距離設定
			B_HpPhaseNext(B_THP_Wait2);
		}
		break;

		//原点存知。ならいきなりここへ来る
	case B_THP_Wait2:
		if (B_PhaseTime >= TIMEms(30)) {

#if false	//バグ 20261119
			//切削位置から戻るときの対策、時計回りでなく反時計回りになるように（無駄がないので）
			if((b_position + (B_LAP_COUNT / 4)) % B_LAP_COUNT == 0)
			{
				b_position = -(B_LAP_COUNT / 4); // 逆1/4回転する
			}
			b_position = b_position % B_LAP_COUNT; //何周もしないようにする
#else
		//原点位置をセット
		b_destination = (int)ReadValueData(OriginBis) * StepMultiB; //
		//１周で割ったあまりを現在値にする
		b_position = b_position % B_LAP_COUNT;
		//1/2周より大きかったら
		if (b_position > B_LAP_COUNT / 2) {
			//マイナスにする
			b_position = b_position - B_LAP_COUNT;
		}
#endif
			MotortSpeedPheseB = true; //加速フェーズ
			MotortSpeedB = MIN_SPPED_B;//速度最低
			//初期位置へ 
			B_HpPhaseNext(B_THP_Origin);
		}
		break;

	case B_THP_Origin:
		//初期位置へ
		if (b_destination > b_position) {
			b_motor_forward();
		}
		else if (b_destination < b_position) {
			b_motor_backward();
		}
		else // b_position == b_destination
		{
			B_HpPhaseNext(B_THP_Settle2);
		}
		//差が小さくなったら速度ダウンへ
		if (abs(b_position - b_destination) < BisSwitchDepth) {
			B_HpPhaseNext(B_THP_Origin_sd);
			MotortSpeedPheseB = false; //減速フェーズ
		}
		break;

	case B_THP_Origin_sd:
		if (b_destination > b_position) {
			b_motor_forward();
		}
		else if (b_destination < b_position) {
			b_motor_backward();
		}
		else {	//b_position == b_destination
			B_HpPhaseNext(B_THP_Settle2);
		}
		break;

	case B_THP_Settle2:
		if (B_PhaseTime >= TIMEms(200))
		{
			B_HpPhaseNext(B_THP_End);
		}
		break;

	case B_THP_Error:
		B_OriginKnown = false;	//非原点にする
		b_hp_phase = PhaseExit;
		sprintf(ResStr, "HOME_B_ERROR %d\r\n", b_error_status);
		Cmd_puts(ResStr);
		break;

	case B_THP_End:
		b_hp_phase = PhaseExit;
		MotortSpeedPheseB = false; //減速フェーズにしておかないと次に低速からスタートしない
		PiSerialPuts("BIS,HOME\r\n");
		if(!B_OriginKnown) fprintf(stdout, "<<<B_THP Shift[%d]>>>\n", B_OriginShift); //脱調チェック
		B_OriginKnown = true;	//原点にする
		break;

	default:	// PhaseIdle はここに来る
		break;
	}
}

static void b_move()
{
	enum
	{
		B_Move_Begin = PhaseBegin,
		B_Move_Speed_UP,
		B_Move_Speed_DOWN,
		B_Move_Settle,
//		B_Move_Error,
		B_Move_End
	};
//	const int minSpeed = 3200;
//	++speedIntervalB;

	switch (b_mv_phase)
	{
	case B_Move_Begin:
		//電流がデフォルトでないならデフォルトにする 20260829A
		if (MotNowCurB != MotDefCurB) {
			b_motor_initial_SmallCurrent(MotDefCurB);
		}
		b_error_status = 0;
		MotortSpeedB = MIN_SPPED_B;	//速度最低
		MotortSpeedPheseB = true;	//加速フェーズ
		motor_b_speed_set((uint32_t)MotortSpeedB);
		//fprintf(stdout, "BIS Cur:%d Speed:%d \r\n", MotNowCurB, motor_b_speed_read());

#if false//バグあり 20261119
		//1周以上回っている場合はあまり差分で動かす
		if (abs(b_position) > (B_ROUND_STEP * StepMultiB + (int)ReadValueData(OriginBis) * StepMultiB)) //20261117
		{
			b_position = b_position % (B_ROUND_STEP * StepMultiB + (int)ReadValueData(OriginBis) * StepMultiB); //20261117
		}
#else
		//１周で割ったあまりを現在値にする
		b_position = b_position % B_LAP_COUNT;
		//1/2周より大きかったら
		if (b_position > B_LAP_COUNT / 2) {
			//マイナスにする
			b_position = b_position - B_LAP_COUNT;
		}
#endif
		B_MvPhaseNext(B_Move_Speed_UP);

	case B_Move_Speed_UP:
		//前進 or 後退
		if (b_destination > b_position) {
			b_motor_forward();
		}
		else  if (b_destination < b_position) {
			b_motor_backward();
		}
		else // (b_position == b_destination)
		{
			B_MvPhaseNext(B_Move_Settle);
		}
		//差が??未満になったら減速フェースへ
		if (abs(b_position - b_destination) < (50 * 3)) {
			MotortSpeedPheseB = false; //減速フェーズ
			B_MvPhaseNext(B_Move_Speed_DOWN);
		}
		break;

	case B_Move_Speed_DOWN:
		//前進 or 後退
		if (b_position > b_destination) {
			b_motor_backward();
			//--b_position;
		}
		else if (b_position < b_destination) {
			b_motor_forward();
			//++b_position;
		}
		else {	//b_position == b_destination
			B_MvPhaseNext(B_Move_Settle);
		}
		break;

	case B_Move_Settle:
		if (B_PhaseTime >= TIMEms(10))
		{
			B_MvPhaseNext(B_Move_End);
		}
		break;

	//case B_Move_Error:
	//	b_error_status = 1;
	//	b_mv_phase = PhaseExit;
	//	sprintf(ResStr, "MOVE_B_ERROR %d\r\n", b_error_status);
	//	Cmd_puts(ResStr);
	//	break;

	case B_Move_End:
		b_mv_phase = PhaseExit; // PhaseExitにしないと他プロセスから完了が確認できない;
		MotortSpeedPheseB = false; //減速フェーズにしておかないと次に低速からスタートしない 
	//	Cmd_puts("MOVE_B_READY\r\n");
		break;

	default:	// PhaseExit はここに来る
		break;
	}
}

/// <summary>
/// Bモータ速度コントロール
/// </summary>
void MotorSpeedControlB(void)
{
//	static bool sw = false;
//	const int INTERVAL = (1 * StepMultiB);	//0.02mm毎に変化させる
	const int INTERVAL = (2 * StepMultiB);	//0.04mm毎に変化させる
	//インターバル待ち
	if (speedIntervalB > INTERVAL) {
		speedIntervalB = 0;
	//	__disable_irq(); //割り込み禁止
		//加速フェーズ
		if (MotortSpeedPheseB) {
			if (MotortSpeedB <= MAX_SPPED_B) {
		//	if (MotortSpeedB <= (1200 * 6)) { チャックはこれでも動く
					MotortSpeedB += StepMultiB * 20; // 20
				motor_b_speed_set((uint32_t)MotortSpeedB);
				// Debug
				//if (MotortSpeedB >= MAX_SPPED_B && !sw) {
				//	fprintf(stdout, "MotortSpeedB!!\n");
				//	sw = true; //１回だけ表示するように
				//}
			}
		}
		//減速フェーズ
		else {
		//	sw = false;
			if (MotortSpeedB > MID_SPPED_B) {
				MotortSpeedB -= StepMultiB * 40;
				motor_b_speed_set((uint32_t)MotortSpeedB);
			}
			//加速フェーズ時間が少なかったら最低速のままになるので対策 20260831
			else {
				MotortSpeedB = MID_SPPED_B + 1;
			}
		}
	//	__enable_irq(); //割り込み許可
	}
}

/// <summary>
/// Xモータ速度コントロール ☆これらは割込みじゃないメインループで回っている☆ 
/// </summary>
void MotorSpeedControlX(void)
{
//	const int INTERVAL = (2 * StepMultiX);	//0.04mm毎に変化させる
	const int INTERVAL = (4 * StepMultiX);	//0.08mm毎に変化させる

	//インターバル待ち
	if (speedIntervalX > INTERVAL) {
		speedIntervalX = 0;
	//	__disable_irq(); //割り込み禁止
			//加速フェーズ
		if (MotortSpeedPheseX) {
			if (MotortSpeedX < MAX_SPPED_X) {
				MotortSpeedX += StepMultiX * 20; //大きくしたら変化が速い  6->20
				motor_x_speed_set((uint32_t)MotortSpeedX);
			}
		}
		//減速フェーズ
		else {
			if (MotortSpeedX > MID_SPPED_X) {
				MotortSpeedX -= StepMultiX * 10; //大きくしたら変化が速い 15->40->30
				motor_x_speed_set((uint32_t)MotortSpeedX);
			}
			//加速フェーズ時間が少なかったら最低速のままになるので対策 20260831
			else {
				MotortSpeedX = MID_SPPED_X + 1;
			}
		}
	//	__enable_irq(); //割り込み許可
	}
}

/// <summary>
/// Zモータ速度コントロール
/// </summary>
void MotorSpeedControlZ(void)
{
//	const int INTERVAL = (2 * StepMultiZ);	//0.04mm毎に変化させる 
	const int INTERVAL = (4 * StepMultiZ);	//0.08mm毎に変化させる

	//インターバル待ち
	if (speedIntervalZ > INTERVAL) {
		speedIntervalZ = 0;
	//	__disable_irq(); //割り込み禁止
		//加速フェーズ
		if (MotortSpeedPheseZ) {
			if (MotortSpeedZ < MAX_SPPED_Z) {
				MotortSpeedZ += StepMultiZ * 10; // 6->20->10
				motor_z_speed_set((uint32_t)MotortSpeedZ);
				//fprintf(stdout, "Up:%d\n", MotortSpeedZ / StepMultiX);
			}
		}
		//減速フェーズ
		else {
			if (MotortSpeedZ > MID_SPPED_Z) {
				MotortSpeedZ -= StepMultiZ * 10;  // 15->40->30
				motor_z_speed_set((uint32_t)MotortSpeedZ);
			}
			//加速フェーズ時間が少なかったら最低速のままになるので対策 20260831
			else {
				MotortSpeedZ = MID_SPPED_Z + 1;
			}
		}
	//	__enable_irq(); //割り込み許可
	}
}


/// X軸 原点復帰（センサーを踏んで重なったところ）
/// 加工原点はそこから15mm
static void x_thp()
{
	static int senserCount;
	enum
	{
		X_THP_Begin = PhaseBegin,
	//	X_THP_BeginWait,
		X_THP_Leave_HP,
		X_THP_Wait,
		X_THP_Search_HP,
		X_THP_Settle,
		X_THP_Wait2,
		X_THP_Origin,
		X_THP_Origin_sd,
		X_THP_Settle2,
		X_THP_Error,
		X_THP_End
	};

//	++speedIntervalX;

	switch (x_hp_phase)
	{
	case X_THP_Begin:
		//電流がデフォルトでないならデフォルトにする
		if (MotNowCurX != MotDefCurX) {
			x_motor_initial_SmallCurrent(MotDefCurX);
		}
		MotortSpeedX = MIN_SPPED_X;	//速度最低
		MotortSpeedPheseX = true;	//加速フェーズ
		motor_x_speed_set((uint32_t)MotortSpeedX);
		x_error_status = 0;		//ステータス=0	
	//	fprintf(stdout, "StandbyXis:%0.2f(mm)\n", ReadValueData(StandbyXis));
	//	X_HpPhaseNext(X_THP_BeginWait);
	//	break;

#ifdef CHECK_SENSOR_EVERY_TIME
		X_OriginKnown = false;
#endif
		//原点保持しているならいきなり初期位置へ
		if (X_OriginKnown)
		{
			X_HpPhaseNext(X_THP_Wait2);
		}
		//原点保持してないなら
		else
		{
			//センサーONしてたら…
			if (XHPsens)
			{	//★原点保持してない場合は x_position の代わりに x_destination を使うことにする
				x_destination = 0;	//とりあえず0位置 
				X_HpPhaseNext(X_THP_Leave_HP);	//(+)でセンサーから離れる（右へ）
			}
			//センサーOFFなら…
			else
			{
				X_HpPhaseNext(X_THP_Search_HP);	//(-)でセンサーに近づく
			}
		}
//		}
		break;

		//センサーから離れる（右へ）
	case X_THP_Leave_HP:
		x_motor_forward();	//(+) 
		//++x_position;
		++x_destination;

		//センサー幅だけ進んだら
		if (x_destination > (XisSensorWidth )) {
			X_HpPhaseNext(X_THP_Wait);
		}
		if (X_PhaseTime >= TIMEms(2000)) {
			x_error_status = 2;
			X_HpPhaseNext(X_THP_Error);
		}
		break;

		//休む
	case X_THP_Wait:
		if (X_PhaseTime >= TIMEms(50)) {
			X_HpPhaseNext(X_THP_Search_HP);
			senserCount = 0;
			MotortSpeedPheseX = true; //加速フェーズ
			MotortSpeedX = MIN_SPPED_X;//速度最低
		}
		break;

		//(-)でセンサー探す
	case X_THP_Search_HP:
		x_motor_backward();	//(-)
		//--x_position;
		//タイムアウト監視
		if (X_PhaseTime >= TIMEms(7000)) {	//7sec
			x_error_status = 3;
			X_HpPhaseNext(X_THP_Error);
		}
		//センサーONしたら半分進むプロセスへ…
		if (XHPsens)
		{
			//★下記でめちゃくちゃでるエラーの対策★★
			if (++senserCount > 50) {
				x_destination = (XisSensorWidth / 2); //センサー半分
				X_HpPhaseNext(X_THP_Settle);
				MotortSpeedPheseX = false; //減速フェーズ
			}
		}
		else {
			senserCount = 0;
		}
		break;

		//センサー半分移動しながら
	case X_THP_Settle:
		x_motor_backward();	//(-)
		//--x_position;
		--x_destination;
		//ジャストになったら…
		if (x_destination <= 0) {
			if (XHPsens) {
				//★ここで原点ズレをチェック
				if (!X_FirstOriginFlg) {
					X_FirstOriginFlg = true;
					X_OriginShift = 0; //最初は不定なので0にする
				}
				else {
					X_OriginShift = x_position;
				}
				x_position = 0;	//★★★センサ中心を原点にする★★★
				X_HpPhaseNext(X_THP_Wait2);
			}
			else {
			  //このときセンサーOFFしとったらやり直し★めちゃくちゃでる★★
				Cmd_puts("XHP Error to Retry!\r\n");
				X_HpPhaseNext(X_THP_Begin);
			}
		}
		break;

		//ちょっと休み（これがないと脱調しやすい）
	case X_THP_Wait2:
		if (X_PhaseTime >= TIMEms(50)) {
			X_HpPhaseNext(X_THP_Origin);
			//スタンバイ位置設定 
			x_destination = X_FEEDmm(ReadValueData(StandbyXis));
			MotortSpeedPheseX = true; //加速フェーズ
			MotortSpeedX = MIN_SPPED_X;//速度最低
		}
		break;

	case X_THP_Origin:
		//初期位置へ移動
		if (x_position > x_destination) {
			x_motor_backward();//(-) 
		}
		else if (x_position < x_destination) {
			x_motor_forward();//(+) 
		}
		else {	//x_position == x_destination
			X_HpPhaseNext(X_THP_Settle2);
		}
		//差がセンサー幅より小さくなったら速度ダウンへ
//		if (abs(x_position - x_destination) < XisSensorWidth / 2) { //微調整 
		if (abs(x_position - x_destination) < XisSensorWidth) { //微調整  20261009
			X_HpPhaseNext(X_THP_Origin_sd);
			MotortSpeedPheseX = false; //減速フェーズ
			////加速フェーズ時間が少なかったら最低速のままになるので対策 20260831
			//if (MotortSpeedX < MID_SPPED_X) {
			//	MotortSpeedX = MID_SPPED_X + 300; // StepMultiX * 40 以上でないと速度を切りかえない
			//} 
			// ↑は MotorSpeedControlX() 側で対策する
		}
		break;

		//減速する
	case X_THP_Origin_sd:
		if (x_position > x_destination) {
			x_motor_backward(); // (-)
			//--x_position;
		}
		else if (x_position < x_destination) {
			x_motor_forward(); // (+)
			//++x_position;
		}
		else { 	//if(x_position == x_destination){
			X_HpPhaseNext(X_THP_Settle2);
		}
		break;

		//ちょっと休む
	case X_THP_Settle2:
		if (X_PhaseTime >= TIMEms(50))
		{
			X_HpPhaseNext(X_THP_End);
		}
		break;

	case X_THP_Error:
		X_OriginKnown = false;	//非原点にする
		x_hp_phase = PhaseExit;
		sprintf(ResStr, "HOME_X_ERROR %d\r\n", x_error_status);
		Cmd_puts(ResStr);
		break;

	case X_THP_End:
		x_hp_phase = PhaseExit;
		PiSerialPuts("XIS,HOME\r\n");
		MotortSpeedPheseX = false; //減速フェーズにしておかないと次に低速からスタートしない 
		if(!X_OriginKnown) fprintf(stdout, "<<<X_THP Shift[%d]>>>\n", X_OriginShift); //脱調チェック
		X_OriginKnown = true;	//原点にする
		break;

	default:	// PhaseIdle はここに来る
		break;
	}
}

/// <summary>
/// X軸移動	800Spte:1mm
/// </summary>
static void x_move()
{
	enum
	{
		X_Move_Begin = PhaseBegin,
	//	X_Move_BeginWait,
		X_Move_Speed_UP,
		X_Move_Speed_DOWN,
		X_Move_Settle,
		X_Move_Error,
		X_Move_End,
		X_Move_Stop = PhaseStop
	};

//	++speedIntervalX;

	switch (x_mv_phase)
	{
	case X_Move_Begin:
		//電流がデフォルトでないならデフォルトにする ★たぶん通らない
		if (MotNowCurX != MotDefCurX) {
			x_motor_initial_SmallCurrent(MotDefCurX);
			fprintf(stdout, "X Current Set:%d\n", MotDefCurX);
		}
		MotortSpeedX = MIN_SPPED_X;	//速度最低
		MotortSpeedPheseX = true;	//加速フェーズ
		motor_x_speed_set((uint32_t)MotortSpeedX);
		x_error_status = 0;
		X_MvPhaseNext(X_Move_Speed_UP);
		break;

	//case X_Move_BeginWait:
	//	if (X_PhaseTime >= TIMEms(100))
	//	{
	//		X_MvPhaseNext(X_Move_BeginWait);
	//	}
	//	break;

	case X_Move_Speed_UP:
		//前進 or 後退
		if (x_position > x_destination) {
			x_motor_backward();
			//--x_position;
		}
		else if (x_position < x_destination) {
			x_motor_forward();
			//++x_position;
		}
		else {	//x_position == x_destination
			X_MvPhaseNext(X_Move_Settle);
			break;
		}
		//差が3m未満になったら減速フェースへ
	//	if (abs(x_position - x_destination) < X_FEEDmm(3)) {
		if (abs(x_position - x_destination) < (XisSensorWidth / 2)) { //20261009
			////加速フェーズ時間が少なかったら最低速のままになるので対策 20260831
			//if (MotortSpeedX < MID_SPPED_X) {
			//	MotortSpeedX = MID_SPPED_X + 300; // StepMultiX * 40 以上でないと速度を切りかえない
			////	fprintf(stdout, "MotortSpeedX:%d\n", MotortSpeedX);
			//}
			MotortSpeedPheseX = false; //減速フェーズ
			X_MvPhaseNext(X_Move_Speed_DOWN);
		}
		break;

	case X_Move_Speed_DOWN:
		//前進 or 後退
		if (x_position > x_destination) {
			x_motor_backward();
			//--x_position;
		}
		else if (x_position < x_destination) {
			x_motor_forward();
			//++x_position;
		}
		else {	//x_position == x_destination
			X_MvPhaseNext(X_Move_Settle);
		}
		break;

	case X_Move_Settle:
		if (X_PhaseTime >= TIMEms(10))
		{
			X_MvPhaseNext(X_Move_End);
		}
		break;

	case X_Move_Error: //通らない
		x_error_status = 1;
		X_MvPhaseNext(X_Move_End);
		sprintf(ResStr, "MOVE_X_ERROR %d\n", x_error_status);
		Cmd_puts(ResStr);
		break;

	case X_Move_End:
		x_mv_phase = PhaseExit;	// PhaseExitにしないと他プロセスから完了が確認できない;
		MotortSpeedPheseX = false; //減速フェーズにしておかないと次に低速からスタートしない 
	//	Cmd_puts("MOVE_X_READY\r\n");
		break;
	
		//緊急停止 20260710
	case X_Move_Stop:
		MotortSpeedPheseX = false; //減速フェーズ
		if (x_position < x_destination) {
			//x_motor_forward();
			x_destination = x_position + X_FEEDmm(3);
		}
		else if (x_position > x_destination) {
			//x_motor_backward();
			x_destination = x_position - X_FEEDmm(3);
		}
		else {	//x_position == x_destination
		}
		X_MvPhaseNext(X_Move_Speed_DOWN);
		break;

	default:	// PhaseIdle はここに来る
		break;
	}
}



///	Z軸 原点復帰 （センサーを踏んで重なったところ）
/// 加工原点はそこから30mm
static void z_thp()
{
	enum
	{
		Z_THP_Begin = PhaseBegin,
		Z_THP_Leave_HP,
		Z_THP_Wait,
		Z_THP_Search_HP,
	//	Z_THP_Settle_wait,
		Z_THP_Settle,
		Z_THP_Wait2,
		Z_THP_Origin,
	//	Z_THP_Origin_sd_wait,
		Z_THP_Origin_sd,
		Z_THP_Settle2,
		Z_THP_Error,
		Z_THP_End
	};

//	++speedIntervalZ;

	switch (z_hp_phase)
	{
	case Z_THP_Begin:
		//電流がデフォルトでないならデフォルトにする
		if (MotNowCurZ != MotDefCurZ) {
			z_motor_initial_SmallCurrent(MotDefCurZ);
		}
		MotortSpeedZ = MIN_SPPED_Z;	//速度最低
		MotortSpeedPheseZ = true; //加速フェーズ
		motor_z_speed_set((uint32_t)MotortSpeedZ);
		z_error_status = 0;		//ステータス=0	

#ifdef CHECK_SENSOR_EVERY_TIME
		Z_OriginKnown = false;
#endif
		//原点保持しているならいきなり高速で初期位置へ移動
		if (Z_OriginKnown)
		{
			Z_HpPhaseNext(Z_THP_Wait2);
		}
		//原点保持してないなら
		else
		{
			//センサーONしてたら…
			if (ZHPsens)
			{
				z_destination = 0;	//とりあえず0位置 
				Z_HpPhaseNext(Z_THP_Leave_HP);	//(+)でセンサーから離れる（下へ）
			}
			//センサーOFFなら…
			else
			{
				Z_HpPhaseNext(Z_THP_Search_HP);	//(-)でセンサーに近づく
			}
		}
		break;

		//センサーから離れる（下へ）
	case Z_THP_Leave_HP:
		z_motor_forward();	//(+) 
		//++z_position;
		++z_destination;
		//センサー幅だけ進んだら
		if (z_destination > ZisSensorWidth) {
			Z_HpPhaseNext(Z_THP_Wait);
		}
		//タイムアウト
		if (Z_PhaseTime > TIMEms(2000)) {
			z_error_status = 2;
			Z_HpPhaseNext(Z_THP_Error);
		}
		break;

		//休む
	case Z_THP_Wait:
		if (Z_PhaseTime > TIMEms(50)) {
			Z_HpPhaseNext(Z_THP_Search_HP);
			MotortSpeedPheseZ = true; //加速フェーズ
			MotortSpeedZ = MIN_SPPED_Z;//速度最低
		}
		break;

		//(-)でセンサー探す
	case Z_THP_Search_HP:
		z_motor_backward();
		//--z_position;
		//タイムアウト監視
		if (Z_PhaseTime > TIMEms(7000)) {	//7sec
			z_error_status = 3;
			Z_HpPhaseNext(Z_THP_Error);
		}
		//センサーONしたら半分進むプロセスへ…
		if (ZHPsens)
		{
			z_destination = (ZisSensorWidth / 2); //センサー半分
			Z_HpPhaseNext(Z_THP_Settle);
			MotortSpeedPheseZ = false; //減速フェーズ
		}
		break;

		//センサー半分移動しながら減速
	case Z_THP_Settle:
		z_motor_backward();	//(-)
		//--z_position;
		--z_destination;
		//ジャストになったら…
		if (z_destination <= 0) {
			if (ZHPsens) {
				//★ここで原点ズレをチェック
				if (!Z_FirstOriginFlg) {
					Z_FirstOriginFlg = true;
					Z_OriginShift = 0; //最初は不定なので0にする
				}
				else {
					Z_OriginShift = z_position;
				}
				z_position = 0;	//★★★センサ中心を原点にする★★★
				Z_HpPhaseNext(Z_THP_Wait2);
			}
			else {
				//このシーンでセンサーOFFしたらやり直し
				Cmd_puts("ZHP Error to Retry!\r\n");
				Z_HpPhaseNext(Z_THP_Begin);
			}
		}
		break;

		//ちょっと休み（これがないと脱調しやすい）
	case Z_THP_Wait2:
		if (Z_PhaseTime >= TIMEms(50)) {
			z_destination = Z_FEEDmm(ReadValueData(StandbyZis));//z_origin 初期位置設定 
			Z_HpPhaseNext(Z_THP_Origin);
			MotortSpeedPheseZ = true; //加速フェーズ
			MotortSpeedZ = MIN_SPPED_Z;//速度最低
		}
		break;

		//初期位置へ
	case Z_THP_Origin:
		//初期位置へ移動
		if (z_position > z_destination) {
			z_motor_backward();//(-) 
			//--z_position;
		}
		else if (z_position < z_destination) {
			z_motor_forward();//(+) 
			//++z_position;
		}
		else {	//z_position == z_destination
			Z_HpPhaseNext(Z_THP_Settle2);
		}
		//差がセンサー幅より小さくなったら速度ダウンへ
//		if (abs(z_position - z_destination) < ZisSensorWidth / 2) { //微調整 
		if (abs(z_position - z_destination) < ZisSensorWidth) { //微調整 20261009
			Z_HpPhaseNext(Z_THP_Origin_sd);
			MotortSpeedPheseZ = false; //減速フェーズ
		}
		break;

		//減速する
	case Z_THP_Origin_sd:
		if (z_position > z_destination) {
			z_motor_backward(); // (-)
			//--z_position;
		}
		else if (z_position < z_destination) {
			z_motor_forward(); // (+)
			//++z_position;
		}
		else { 	//if(z_position == z_destination){
			Z_HpPhaseNext(Z_THP_Settle2);
		}
		break;

		//ちょっと休む
	case Z_THP_Settle2:
		if (Z_PhaseTime >= TIMEms(50))
		{
			Z_HpPhaseNext(Z_THP_End);
		}
		break;

	case Z_THP_Error:
		Z_OriginKnown = false;	//非原点にする
		z_hp_phase = PhaseExit;
		sprintf(ResStr, "HOME_Z_ERROR %d\r\n", z_error_status);
		Cmd_puts(ResStr);
		break;

	case Z_THP_End:
		z_hp_phase = PhaseExit;
		MotortSpeedPheseZ = false; //減速フェーズにしておかないと次に低速からスタートしない 
		PiSerialPuts("ZIS,HOME\r\n");
		if(!Z_OriginKnown) fprintf(stdout, "<<<Z_THP Shift[%d]>>>\n", Z_OriginShift); //脱調チェック
		Z_OriginKnown = true;	//原点にする
		break;

	default:	// PhaseIdle はここに来る
		break;
	}
}

/// <summary>
/// Z軸移動	800Spte:1mm
/// </summary>
static void z_move()
{
	enum
	{
		Z_Move_Begin = PhaseBegin,
		Z_Move_Speed_UP,
	//	Z_Move_Speed_DOWN_wait,
		Z_Move_Speed_DOWN,
		Z_Move_Settle,
		Z_Move_Error,
		Z_Move_End,
		Z_Move_Stop = PhaseStop
	};

//	++speedIntervalZ;

	switch (z_mv_phase)
	{
	case Z_Move_Begin:
		//電流がデフォルトでないならデフォルトにする 20260829A
		if (MotNowCurZ != MotDefCurZ) {
			z_motor_initial_SmallCurrent(MotDefCurZ);
			sprintf(ResStr, "z_move Current Set: %d\n", MotDefCurZ);
		}
		MotortSpeedZ = MIN_SPPED_Z;	//速度最低
		MotortSpeedPheseZ = true; //加速フェーズ
		motor_z_speed_set((uint32_t)MotortSpeedZ);
		z_error_status = 0;
		Z_MvPhaseNext(Z_Move_Speed_UP);
		break;

	case Z_Move_Speed_UP:
		//前進 or 後退
		if (z_position > z_destination) {
			z_motor_backward();
		}
		else if (z_position < z_destination) {
			z_motor_forward();
		}
		else {	//z_position == z_destination
			Z_MvPhaseNext(Z_Move_Settle);
			break;
		}
		//差がXm未満になったら減速フェーズへ
	//	if (abs(z_position - z_destination) < X_FEEDmm(3)) {
		if (abs(z_position - z_destination) < (ZisSensorWidth / 2)) { //20261009
			MotortSpeedPheseZ = false; //減速フェーズ
			Z_MvPhaseNext(Z_Move_Speed_DOWN);
		}
		break;

	case Z_Move_Speed_DOWN:
		//前進 or 後退
		if (z_position > z_destination) {
			z_motor_backward();
			//--z_position;
		}
		else if (z_position < z_destination) {
			z_motor_forward();
			//++z_position;
		}
		else {	//z_position == z_destination
			Z_MvPhaseNext(Z_Move_Settle);
		}
		break;

	case Z_Move_Settle:
		if (Z_PhaseTime >= TIMEms(10))
		{
			Z_MvPhaseNext(Z_Move_End);
		}
		break;

	case Z_Move_Error: //通らない
		x_error_status = 1;
		Z_MvPhaseNext(Z_Move_End);
		sprintf(ResStr, "MOVE_Z_ERROR %d\n", z_error_status);
		Cmd_puts(ResStr);
		break;

	case Z_Move_End:
		z_mv_phase = PhaseExit;	// PhaseExitにしないと他プロセスから完了が確認できない;
		MotortSpeedPheseZ = false; //減速フェーズにしておかないと次に低速からスタートしない
	//	Cmd_puts("MOVE_Z_READY\r\n");
		break;

		//緊急停止 20260714
	case Z_Move_Stop:
		MotortSpeedPheseZ = false; //減速フェーズ
		if (z_position < z_destination) {
			//x_motor_forward();
			z_destination = z_position + X_FEEDmm(3);
		}
		else if (x_position > x_destination) {
			//x_motor_backward();
			z_destination = z_position - X_FEEDmm(3);
		}
		else {	//z_position == z_destination
		}
		Z_MvPhaseNext(Z_Move_Speed_DOWN);
		break;


	default:	// PhaseIdle はここに来る
		break;
	}
}

///// <summary>
///// ロックモータ原点復帰
///// </summary>
//static void l_thp()
//{
//
//}


/// <summary>
/// ////////
/// </summary>
/// <param name="dir"></param>

void mecha_b_motor(int dir)
{
	b_motor_dir = dir;
	testCmdAction = ActionMotorB;
}

void mecha_x_motor(int dir)
{
	x_motor_dir = dir;
	testCmdAction = ActionMotorX;
}

void mecha_z_motor(int dir)
{
	z_motor_dir = dir;
	testCmdAction = ActionMotorZ;
}

void mecha_t_motor(int dir)
{
	t_motor_dir = dir;
	testCmdAction = ActionMotorT;
}

void mecha_l_motor(int dir)
{
	l_motor_dir = dir;
	testCmdAction = ActionMotorL;
}

void mecha_ck_motor(int dir)
{
	ck_motor_dir = dir;
	testCmdAction = ActionMotorCK;
}


///アクションを停止
static void actionStop(void)
{
	testCmdAction = ActionStop;
}


/// Bモーターテストコマンド制御
static void action_motorB()
{
	//停止なら…停止
	if (b_motor_dir == MotorDirStop)
	{
		actionStop();
		BaseIntervalSet(DefaultPPS);
		return;
	}

	//原点未なら強制的に移動
//	if (B_OriginKnown == false)
	{
		if (b_motor_dir == MotorDirForward && abs(b_manual_count) > 0) {
			b_motor_forward();
			//++b_position; 
			if (--b_manual_count == 0) //設定されたカウント数だけ動かしたら停止
			{
				b_motor_dir = MotorDirStop;
				motorB_active = false;
			}
		}
		if (b_motor_dir == MotorDirBackward && abs(b_manual_count) > 0) {
			b_motor_backward();
			//--b_position;
			if (--b_manual_count == 0) //設定されたカウント数だけ動かしたら停止
			{
				b_motor_dir = MotorDirStop;
				motorB_active = false;
			}
		}
	}
}

/// Xモーターテストコマンド制御
static void action_motorX()
{
	//停止なら…停止
	if (x_motor_dir == MotorDirStop)
	{
		actionStop();
		BaseIntervalSet(DefaultPPS);
		return;
	}

	//原点未なら強制的に移動
//	if (X_OriginKnown == false)
	{
		if (x_motor_dir == MotorDirForward && abs(x_manual_count) > 0) {
			x_motor_forward();
			//++x_position; 
			if (--x_manual_count == 0) //設定されたカウント数だけ動かしたら停止
			{
				x_motor_dir = MotorDirStop;
				motorX_active = false;
			}
		}
		if (x_motor_dir == MotorDirBackward && abs(x_manual_count) > 0) {
			x_motor_backward();
			//--x_position;
			if (--x_manual_count == 0) //設定されたカウント数だけ動かしたら停止
			{
				x_motor_dir = MotorDirStop;
				motorX_active = false;
			}
		}
	}

	////原点済なら
	//else {
	//	//MAX未満なら前進
	//	if (x_motor_dir == MotorDirForward && x_position < x_position_max && x_manual_count > 0)
	//	{
	//		x_motor_forward();
	//		x_position += 1;
	//		if (--x_manual_count == 0)
	//		{
	//			x_motor_dir = MotorDirStop;
	//			motorX_active = false;
	//		}
	//	}
	//	//MIN以上なら前進
	//	if (x_motor_dir == MotorDirBackward && x_position > x_position_min && x_manual_count > 0)
	//	{
	//		x_motor_backward();
	//		x_position -= 1;
	//		if (--x_manual_count == 0)
	//		{
	//			x_motor_dir = MotorDirStop;
	//			motorX_active = false;
	//		}
	//	}
	//}
}

/// Zモーターテストコマンド制御
static void action_motorZ()
{
	//停止なら…停止
	if (z_motor_dir == MotorDirStop)
	{
		actionStop();
		BaseIntervalSet(DefaultPPS);
		return;
	}

	//原点未なら強制的に移動
//	if (X_OriginKnown == false)
	{
		if (z_motor_dir == MotorDirForward && abs(z_manual_count) > 0) {
			z_motor_forward();
			//++z_position; 
			if (--z_manual_count == 0) //設定されたカウント数だけ動かしたら停止
			{
				z_motor_dir = MotorDirStop;
				motorZ_active = false;
			}
		}
		if (z_motor_dir == MotorDirBackward && abs(z_manual_count) > 0) {
			z_motor_backward();
			//--z_position;
			if (--z_manual_count == 0) //設定されたカウント数だけ動かしたら停止
			{
				z_motor_dir = MotorDirStop;
				motorZ_active = false;
			}
		}
	}
}

/// Tモーターテストコマンド制御
static void action_motorT()
{
	//停止なら…停止
	if (t_motor_dir == MotorDirStop)
	{
		actionStop();
		BaseIntervalSet(DefaultPPS);
		return;
	}

	//原点未なら強制的に移動
//	if (T_OriginKnown == false)
	{
		if (t_motor_dir == MotorDirForward && abs(t_manual_count) > 0) {
			t_motor_forward();
			++t_position; //
			if (--t_manual_count == 0) //設定されたカウント数だけ動かしたら停止
			{
				t_motor_dir = MotorDirStop;
				motorT_active = false;
			}
		}
		if (t_motor_dir == MotorDirBackward && abs(t_manual_count) > 0) {
			t_motor_backward();
			--t_position; //
			if (--t_manual_count == 0) //設定されたカウント数だけ動かしたら停止
			{
				t_motor_dir = MotorDirStop;
				motorZ_active = false;
			}
		}
	}
}

/// Lモーターテストコマンド制御
static void action_motorL()
{
	//停止なら…停止
	if (l_motor_dir == MotorDirStop)
	{
		actionStop();
		BaseIntervalSet(DefaultPPS);
		return;
	}

	//原点未なら強制的に移動
//	if (L_OriginKnown == false)
	{
		if (l_motor_dir == MotorDirForward && abs(l_manual_count) > 0) {
			l_motor_forward();	//ロック方向
			++l_position; //
			if (--l_manual_count == 0) //設定されたカウント数だけ動かしたら停止
			{
				l_motor_dir = MotorDirStop;
				motorL_active = false;
			}
		}
		if (l_motor_dir == MotorDirBackward && abs(l_manual_count) > 0) {
			l_motor_backward();	//アンロック方向
			--l_position; //
			if (--l_manual_count == 0) //設定されたカウント数だけ動かしたら停止
			{
				l_motor_dir = MotorDirStop;
				motorL_active = false;
			}
		}
	}
}

/// ChucKモーターテストコマンド制御
static void action_motorCK()
{
	//停止なら…停止
	if (ck_motor_dir == MotorDirStop)
	{
		actionStop();
		BaseIntervalSet(DefaultPPS);
		return;
	}

	//原点未なら強制的に移動
//	if (CK_OriginKnown == false)
	{
		if (ck_motor_dir == MotorDirForward && abs(ck_manual_count) > 0) {
			ck_motor_forward();
			if (--ck_manual_count == 0) //設定されたカウント数だけ動かしたら停止
			{
				ck_motor_dir = MotorDirStop;
				motorCK_active = false;
			}
		}
		if (ck_motor_dir == MotorDirBackward && abs(ck_manual_count) > 0) {
			ck_motor_backward();
			if (--ck_manual_count == 0) //設定されたカウント数だけ動かしたら停止
			{
				ck_motor_dir = MotorDirStop;
				motorCK_active = false;
			}
		}
	}
}


///////////////////////////////////////////////////////
///////////////////////////////////////////////////////
///以下、トレーサー原点復帰を動かすためのとりあえず////
static void t_motor_stop(void) { ; }
static void t_motor_keep(void) { ; }
static void l_motor_stop(void) { ; }
static void l_motor_keep(void) { ; }
static void status_output(int mecha_status)
{
	fprintf(stdout, "t_thp status_output:%d\n", mecha_status);
}

#define	TraceArmRetract	((2880 * 4 * 3 + 360 / 2) / 360)
#define	RSensorWidth	380
#define	TraceSwingMax	800

static volatile int action_next = 3;
static volatile int t_counter;

static enum
{
	ActionEdgeFront,
	ActionEdgeRear,
	ActionEdgeBreak,
	ActionEdgeAlignFront,
	ActionEdgeAlignRear,
} action_T;

extern enum mecha_status mecha_status;

/// <summary>
/// トレーサー原点復帰
/// </summary>
/// <param name=""></param>
static void t_thp()
{
#define	LArmSwing	240
#define	LSensorWidth	180
	enum
	{
		//T_THP_Lock_Begin = PhaseBegin,
		//T_THP_Lock_Escape_HP,
		//T_THP_Lock_Forward,
		//T_THP_Lock_Wait,
		//T_THP_Lock_Search_HP,
		//T_THP_Lock_Adjust,
		//T_THP_Lock_Error,
		T_THP_Begin = PhaseBegin,
		T_THP_Escape_Term,
		T_THP_Forward_HP,
		T_THP_Forward,
		T_THP_Wait,
		T_THP_Search_HP,
		T_THP_Backward_HP,
		T_THP_Retract,
		T_THP_Error,
		T_THP_End
	};

	switch (t_phase)
	{
	//case T_THP_Lock_Begin:
	//	action_T = ActionEdgeFront;
	//	t_motor_stop();
	//	if (l_position == 0 && LHPsens)
	//	{
	//		T_PhaseNext(T_THP_Begin);
	//	}
	//	else if (!LHPsens)
	//	{
	//		if (l_position >= LArmSwing / 2)
	//		{
	//			t_counter = l_position;
	//			T_PhaseNext(T_THP_Lock_Search_HP);
	//		}
	//		else
	//		{
	//			t_counter = 0;
	//			T_PhaseNext(T_THP_Lock_Forward);
	//		}
	//	}
	//	else // (LHPsens)
	//	{
	//		t_counter = 0;
	//		T_PhaseNext(T_THP_Lock_Escape_HP);
	//	}
	//	break;
	//case T_THP_Lock_Escape_HP:
	//	l_motor_forward();
	//	if (!LHPsens)
	//	{
	//		t_counter = LSensorWidth / 2;
	//		T_PhaseNext(T_THP_Lock_Forward);
	//	}
	//	else if (++t_counter >= LSensorWidth * 5 / 4)
	//	{
	//		mecha_status = MS_Error_LHP;
	//		T_PhaseNext(T_THP_Lock_Error);
	//	}
	//	break;
	//case T_THP_Lock_Forward:
	//	l_motor_forward();
	//	if (++t_counter >= LArmSwing / 2)
	//	{
	//		T_PhaseNext(T_THP_Lock_Wait);
	//	}
	//	else if (LHPsens)
	//	{
	//		t_counter = 0;
	//		T_PhaseNext(T_THP_Lock_Escape_HP);
	//	}
	//	break;
	//case T_THP_Lock_Wait:
	//	l_motor_keep();
	//	if (T_PhaseTime >= TIMEms(100))
	//	{
	//		T_PhaseNext(T_THP_Lock_Search_HP);
	//	}
	//	break;
	//case T_THP_Lock_Search_HP:
	//	l_motor_backward();
	//	if (LHPsens)
	//	{
	//		t_counter = LSensorWidth / 2 - 1;
	//		T_PhaseNext(T_THP_Lock_Adjust);
	//	}
	//	else if (--t_counter < (0 - LArmSwing))
	//	{
	//		mecha_status = MS_Error_LHP;
	//		T_PhaseNext(T_THP_Lock_Error);
	//	}
	//	break;
	//case T_THP_Lock_Adjust:
	//	l_motor_backward();
	//	if (--t_counter == 0)
	//	{
	//		l_position = 0;
	//		T_PhaseNext(T_THP_Begin);
	//	}
	//	else if (!LHPsens)
	//	{
	//		mecha_status = MS_Error_LHP;
	//		T_PhaseNext(T_THP_Lock_Error);
	//	}
	//	break;
	//case T_THP_Lock_Error:
	//	status_output(mecha_status);
	//	l_motor_stop();
	//	l_position = (-1);
	//	t_phase = PhaseExit;
	//	fprintf(stdout, "T_THP_Lock_Error\r\n");
	//	PiSerialPuts("TIS,ERROR,LOCK\r\n");
	//	break;

	case T_THP_Begin:
	//	fprintf(stdout, "system pps:%d Cur:%d\r\n", BaseIntervalRead(), MotNowCurT);
		action_T = ActionEdgeFront;
	//	l_motor_stop();
		if (action_T == ActionEdgeFront
			|| action_T == ActionEdgeRear
			|| action_T == ActionEdgeAlignFront
			|| action_T == ActionEdgeAlignRear)
		{
			if (action_next == ActionStop)
			{
				t_phase = PhaseExit;
				fprintf(stdout, "T_THP_Begin ActionStop\r\n");
				break;
			}
		}
		if (t_position == 0 && !RHPsens) //
		{	//t_position = 0 は原点復帰済みという意味 
			t_phase = T_THP_End;
			fprintf(stdout, "Tis home\r\n");
			PiSerialPuts("TIS,HOME\r\n");
		}
		else if (RHPsens)
		{
			t_counter = 0;
			T_PhaseNext(T_THP_Forward_HP);
		}
		else if (t_position >= TraceArmRetract + RSensorWidth * 2)
		{
			t_counter = 3600;
			T_PhaseNext(T_THP_Search_HP);
		}
		else
		{
			EncoderR_Clear();
			t_counter = 0;
			T_PhaseNext(T_THP_Escape_Term);
		}
		break;

	case T_THP_Escape_Term:
		t_motor_forward();
		++t_position; //
		if (RHPsens)
		{
			t_counter = 0;
			T_PhaseNext(T_THP_Forward_HP);
		}
		else if (++t_counter >= TraceArmRetract + RSensorWidth * 2)
		{
			T_PhaseNext(T_THP_Wait);
		}
		else if (t_counter * 25 / 18 - EncoderR >= TraceSwingMax / 2)
		{
			T_PhaseNext(T_THP_Wait);
		}
		break;

	case T_THP_Forward_HP:
		t_motor_forward();
		++t_position; //
		if (!RHPsens)
		{
			EncoderR_Clear();
			t_counter = 0;
			T_PhaseNext(T_THP_Forward);
		}
		else if (++t_counter >= RSensorWidth * 2)
		{
			mecha_status = MS_Error_THP;
			T_PhaseNext(T_THP_Error);
			fprintf(stdout, "T_THP_Error:A\r\n");
		}
		break;

	case T_THP_Forward:
		t_motor_forward();
		++t_position; //
		if (++t_counter >= RSensorWidth)
		{
			T_PhaseNext(T_THP_Wait);
		}
		else if (t_counter * 25 / 18 - EncoderR >= TraceSwingMax / 2)
		{
			T_PhaseNext(T_THP_Wait);
		}
		else if (RHPsens)
		{
			mecha_status = MS_Error_THP;
			T_PhaseNext(T_THP_Error);
			fprintf(stdout, "T_THP_Error:B\r\n");
		}
		break;

	case T_THP_Wait:
		t_motor_keep();
		if (T_PhaseTime >= TIMEms(200))
		{
			t_counter = 3600;
			T_PhaseNext(T_THP_Search_HP);
		}
		break;

	case T_THP_Search_HP:
		t_motor_backward();
		--t_position; //
		if (RHPsens)
		{
			t_counter = RSensorWidth * 5 / 4;
			T_PhaseNext(T_THP_Backward_HP);
		}
		else if (--t_counter < TraceArmRetract)
		{
			mecha_status = MS_Error_THP;
			T_PhaseNext(T_THP_Error);
			fprintf(stdout, "T_THP_Error:C\r\n");
		}
		break;

	case T_THP_Backward_HP:
		t_motor_backward();
		--t_position; //
		if (!RHPsens)
		{
			EncoderR_Clear();
			t_counter = TraceArmRetract;
			T_PhaseNext(T_THP_Retract);
		}
		else if (--t_counter < 0)
		{
			mecha_status = MS_Error_THP;
			T_PhaseNext(T_THP_Error);
			fprintf(stdout, "T_THP_Error:D\r\n");
		}
		break;

	case T_THP_Retract:
		t_motor_backward();
		--t_position; //
		if (--t_counter == 0)
		{
			T_PhaseNext(T_THP_End);
		}
		break;

	case T_THP_Error:
		T_OriginKnown = false;
		L_OriginKnown = false;
		status_output(mecha_status);
		t_motor_stop();
		t_position = (-1);
		t_phase = PhaseExit;
		break;

	case T_THP_End:
		t_motor_stop();
		enc_setval(ENC_R, 0);	//Rエンコーダリセット
		enc_setval(ENC_L, 0);	//Lエンコーダリセット
		T_OriginKnown = true;
		L_OriginKnown = true;
		t_position = 0;
		t_phase = PhaseExit;
		PiSerialPuts("TIS,HOME\r\n");
		break;

	default:
		t_phase = PhaseExit;
		break;
	}
}

/// <summary>
/// T軸移動
/// </summary>
static void t_move()
{
	enum
	{
		T_Move_Begin = PhaseBegin,
		T_Move_Forward,
		T_Move_Backward,
		T_Move_Settle,
		T_Move_Error,
		T_Move_End
	};

	switch (t_mv_phase)
	{
	case T_Move_Begin:
		t_error_status = 0;

		if (!T_OriginKnown) {
			T_MvPhaseNext(T_Move_Error);
		}
		else if (t_position < t_destination)
		{
			T_MvPhaseNext(T_Move_Forward);
		}
		else if (t_position > t_destination)
		{
			T_MvPhaseNext(T_Move_Backward);
		}
		else // (t_position == t_destination)
		{
			T_MvPhaseNext(T_Move_End);
		}
		break;

	case T_Move_Forward:
		t_motor_forward();
		if (++t_position >= t_destination)
		{
			T_MvPhaseNext(T_Move_Settle);
		}
		break;

	case T_Move_Backward:
		t_motor_backward();
		if (--t_position <= t_destination)
		{
			T_MvPhaseNext(T_Move_Settle);
		}
		break;

	case T_Move_Settle:
		if (T_PhaseTime >= TIMEms(10))
		{
			T_MvPhaseNext(T_Move_End);
		}
		break;

	case T_Move_Error:
		t_error_status = 1;
		t_mv_phase = PhaseExit;
		sprintf(ResStr, "MOVE_T_ERROR %d\r\n", t_error_status);
		Cmd_puts(ResStr);
		break;

	case T_Move_End:
		t_mv_phase = PhaseExit;
		Cmd_puts("MOVE_T_READY\r\n");
		break;

	default:	// PhaseExit はここに来る
		break;
	}
}

/// <summary>
/// ロックモータ移動 
/// ★380 ステップでロック位置★
/// </summary>
static void l_move()
{
	enum
	{
		L_Move_Begin = PhaseBegin,
		L_Move_Forward,
		L_Move_Backward,
		L_Move_Settle,
		L_Move_Error,
		L_Move_End
	};

	switch (l_mv_phase)
	{
	case L_Move_Begin:
		t_error_status = 0;

		if (!L_OriginKnown) {
			L_MvPhaseNext(L_Move_Error);
		}
		else if (l_position < l_destination)
		{
			L_MvPhaseNext(L_Move_Forward);
		}
		else if (l_position > l_destination)
		{
			L_MvPhaseNext(L_Move_Backward);
		}
		else // (l_position == l_destination)
		{
			L_MvPhaseNext(L_Move_End);
		}
		break;

	case L_Move_Forward:
		l_motor_forward();
		if (++l_position >= l_destination)
		{
			L_MvPhaseNext(L_Move_Settle);
		}
		break;

	case L_Move_Backward:
		l_motor_backward();
		if (--l_position <= l_destination)
		{
			L_MvPhaseNext(L_Move_Settle);
		}
		break;

	case L_Move_Settle:
		if (B_PhaseTime >= TIMEms(10))
		{
			L_MvPhaseNext(L_Move_End);
		}
		break;

	case L_Move_Error:
		l_error_status = 1;
		l_mv_phase = PhaseExit;
		sprintf(ResStr, "MOVE_L_ERROR %d\r\n", l_error_status);
		Cmd_puts(ResStr);
		break;

	case L_Move_End:
		l_mv_phase = PhaseExit;
		Cmd_puts("MOVE_L_READY\r\n");
		break;

	default:	// PhaseExit はここに来る
		break;
	}

}


///
/// 普通のカット
/// 
/// PathDataType （1:シングル、2:溝、3:ダブル、4:仕上2回、5:仕上3回）をチェックする 
void actionCut(void)
{
	static int tblP;	//パステーブルのインデックス
	static int lapCount; //周回数 1から始まる
	static int tblCol;	//ToolPathStepX/Z/T の列（通常は lapCount-1、粗N回は 0/1 交互）
	static int xStep;	//X単ステップ
	static int zStep;	//Z単ステップ
	static int intTime; //T単ステップ
	static int zTotal;
	static int xTotal;
	static int time;
	static int mn;
	static int ttimes[3200 / 80]; //40分割	//3200
	static int hiSpeedStep; //最後の10mmはゆっくり動かす仕組み
	static int b_total, x_total, z_total; //軸の合計ステップ数、デバッグ用
	static int now_speed;	//現在の速度を記憶
	static int dvX, dvZ;	//各軸の分割数カウンタ
	static int apploachSpeed;
	static int apploachUmX;
	static int apploachUmX1;	//(a)アプローチ位置X (um) 
	static int apploachUmX2;	//(b)  切削開始位置X (um)
	static int apploachSpX;		// (a)と(b)の差分Step
	static int apploachSpZ;		//周回間のZ差分Step（粗N回/1周ずつ送信のみ）
	static int lapZumPrev;		//前の周回の始点Z(um)
	static int intr_us, pps, _pps;
	static int bStep;
	static double speedTotal;

	switch (cutPhase) {
		//起動時
	case CUT_Begin:
		fprintf(stdout, "***CUT_Begin PATH DATA TYPE ***");
		     if (PathDataType == Rough1st)  fprintf(stdout, "[Rough1st]\n");
		else if (PathDataType == Rough2nd)  fprintf(stdout, "[Rough2nd]\n");
		else if (PathDataType == Rough3rd)  fprintf(stdout, "[Rough3rd]\n");
		else if (PathDataType == Finish1st) fprintf(stdout, "[Finish1st]\n");
		else if (PathDataType == Finish2nd) fprintf(stdout, "[Finish2nd]\n");
		else if (PathDataType == Grooveing) fprintf(stdout, "[Grooveing]\n");
		else if (PathDataType == Polish)    fprintf(stdout, "[Polish]\n");
		else if (PathDataType == RoughMulti) fprintf(stdout, "[RoughMulti %d]\n", RoughPassTotal);
		else if (PathDataType == FinishMulti) fprintf(stdout, "[FinishMulti %d d=%dum]\n", FinishPassTotal, FinishPassStepUm);
		else  fprintf(stdout, "[!!!!!!ERROR!!!!!!]\n");

		CutErrStatus = 0;
		b_total = 0;
		lapCount = 1; //１から始まる
		apploachSpZ = 0;
		lapZumPrev = CutApproach[1].approachZ;	//1周目の始点Z（RoughMulti）
		//起動時のアプローチ
#if false
		apploachUmX1 = CutApproach[0].approachX;	// FirstCutTable[0][0];		//JOB アプローチX ※JOBで動いた現在位置
		apploachUmX2 = CutApproach[1].approachX;	// FirstCutTable[1][0];		//1stメカアプローチX
		apploachUmX = abs(apploachUmX1 - apploachUmX2);
#else
		apploachUmX = CutApproach[lapCount].differenX;
#endif
		apploachSpeed = CutApproach[1].approachT;	// FirstCutTable[0][2];	//1stアプローチT 
		apploachSpeed = apploachSpeed * 1000;	//ここだけmsにしたのでusにするため1000倍する 'TOOL_PATH_ADJ'
		fprintf(stdout, "First Apploach X:%d(um) T:%d(us)\n", apploachUmX, apploachSpeed);
		//モータ電流
		b_motor_initial_SmallCurrent(15); // B軸は変化させない -> 15
		z_motor_initial_SmallCurrent(10); //脱調しないか要確認 18 -> 15 -> 10
		x_motor_initial_SmallCurrent(12); //脱調しないか要確認 18 -> 15 -> 12
		CutPhaseNext(CUT_firstApploachSet);
		break;
#if false
		//粗削り2回目のアプローチ
	case CUT_Rough2:
		apploachUmX1 = CutApproach[1].approachX;	// FirstCutTable[1][0];		//1stメカアプローチX★現在位置
		apploachUmX2 = CutApproach[2].approachX;	// FirstCutTable[2][0];		//2ndメカアプローチX
		apploachUmX = abs(apploachUmX1 - apploachUmX2);
		apploachSpeed = CutApproach[2].approachT;  //FirstCutTable[0][5];	//2ndアプローチT
		apploachSpeed = apploachSpeed * 1000;	//ここだけmsにしたのでusにするため1000倍する 'TOOL_PATH_ADJ'
		fprintf(stdout, "Rough 2nd Apploach X:%d(um) T:%d(us)\n", apploachUmX, apploachSpeed);
		CutPhaseNext(CUT_firstApploachSet);
		break;

		//粗削り3回目のアプローチ
	case CUT_Rough3:
		apploachUmX1 = CutApproach[2].approachX; //FirstCutTable[2][0];		//2ndメカアプローチX
		apploachUmX2 = CutApproach[3].approachX; //FirstCutTable[3][0];		//3rdメカアプローチX
		apploachUmX = abs(apploachUmX1 - apploachUmX2);
		apploachSpeed = CutApproach[3].approachT; //FirstCutTable[0][8];	//3rdアプローチT
		apploachSpeed = apploachSpeed * 1000;	//ここだけmsにしたのでusにするため1000倍する 'TOOL_PATH_ADJ'
		fprintf(stdout, "Rough 3rd Apploach X:%d(um) T:%d(us)\n", apploachUmX, apploachSpeed);
		CutPhaseNext(CUT_firstApploachSet);
		break;
#else
		//粗削りn回目のアプローチ
	case CUT_RoughN:
	{
		//粗N回は CutApproach[1]/[2] を交互に使う（列0/列1に対応）
		int apIdx = (PathDataType == RoughMulti) ? (1 + ROUGH_LAP_COL(lapCount)) : lapCount;
#if false
		apploachUmX1 = CutApproach[lapCount - 1].approachX;	// n-1メカアプローチX★現在位置
		apploachUmX2 = CutApproach[lapCount    ].approachX;	// n  メカアプローチX
		apploachUmX = abs(apploachUmX1 - apploachUmX2);
#else
		apploachUmX = CutApproach[apIdx].differenX;
#endif
		apploachSpeed = CutApproach[apIdx].approachT;    // n  アプローチT
		apploachSpeed = apploachSpeed * 1000;	//ここだけmsにしたのでusにするため1000倍する 'TOOL_PATH_ADJ'
		//1周ずつ送信: 前の周回の始点Zとこの周回の始点Zが違えばZも寄せる（テーブルと同じ向き: +でforward）
		if (PathDataType == RoughMulti) {
			apploachSpZ = Z_FEEDum(CutApproach[apIdx].approachZ) - Z_FEEDum(lapZumPrev);
			lapZumPrev = CutApproach[apIdx].approachZ;
		}
		fprintf(stdout, "Rough [%d] Apploach X:%d(um) Z:%d(step) T:%d(us)\n", lapCount, apploachUmX, apploachSpZ, apploachSpeed);
		CutPhaseNext(CUT_firstApploachSet);
		break;
	}
#endif
		//仕上げ２回目のアプローチ
	case CUT_Finish2:
#if false
		apploachUmX1 = CutApproach[1].approachX; //FirstCutTable[1][0];		//1stメカアプローチX★現在位置
		apploachUmX2 = CutApproach[2].approachX; //FirstCutTable[2][0];		//2ndメカアプローチX
		apploachUmX = abs(apploachUmX1 - apploachUmX2);
#else
		apploachUmX = CutApproach[2].differenX;	//FinishMulti は d
#endif
		apploachSpeed = 1000 * 1000;	//時間=１sにする
		fprintf(stdout, "Finish %d Apploach X:%d(um) T:%d(ms)\n", lapCount, apploachUmX, apploachSpeed / 1000);
		CutPhaseNext(CUT_firstApploachSet);
		break;

		//ポリッシュ2ラップ以降のアプローチ lapCount= 2,3,4
	case CUT_Polish:
#if false
		apploachUmX1 = CutApproach[lapCount - 1].approachX;	// n-1メカアプローチX★現在位置
		apploachUmX2 = CutApproach[lapCount    ].approachX;	// n  メカアプローチX
		apploachUmX = abs(apploachUmX1 - apploachUmX2);
#else
		apploachUmX = CutApproach[lapCount].differenX;
#endif
		apploachSpeed = 1000 * 1000;	//時間 =１sにする
		fprintf(stdout, "*** POLISH %d Apploach X:%d(um) T:%d(ms)\n", lapCount, apploachUmX, apploachSpeed / 1000);
		CutPhaseNext(CUT_firstApploachSet);
		break;

		//--------------------------------------//
		// 各アプローチの設定共通処理			//
		//--------------------------------------//
	case CUT_firstApploachSet:
		//現在位置とアプローチ位置のStep差は…
		apploachSpX = X_FEEDum(apploachUmX);
		//寄せ量0（鏡面の同じ位置での繰り返しなど）はアプローチなしで切削へ（0割り防止）
		if (apploachSpX == 0 && apploachSpZ == 0) {
			CutPhaseNext(CUT_firstApploach);
			break;
		}
		//アプローチまでの割込み時間は…（X/Zの多い方のステップ数で割る）
		intr_us = apploachSpeed / ((abs(apploachSpX) > abs(apploachSpZ)) ? abs(apploachSpX) : abs(apploachSpZ));	//(具体例)1083
		pps = 1000000 / intr_us;		// (具体例)923
		fprintf(stdout, "APPLOACH PPS:%d, Time:%d, StepX:%d\r\n", pps, (apploachSpeed / 1000), apploachSpX); // ->3690
		BaseIntervalSet(pps);	// (具体例)923
		CutPhaseNext(CUT_firstApploach);
		break;

		//毎回の切り込み
	case CUT_firstApploach:
		//X軸を動かす	★Zは動かさない★
		if (apploachSpX > 0) {
			x_motor_forward();
			--apploachSpX;
		}
		else if (apploachSpX < 0) { //たぶんここは通らない
			x_motor_backward();
			++apploachSpX;
		}
		//Z軸（粗N回/1周ずつ送信の周回間のみ。それ以外は0）
		if (apploachSpZ > 0) {
			z_motor_forward();
			--apploachSpZ;
		}
		else if (apploachSpZ < 0) {
			z_motor_backward();
			++apploachSpZ;
		}
		if (apploachSpX == 0 && apploachSpZ == 0) {
			//X軸切込み動作が終わったら切削へ…
			tblP = 0;	//テーブルインデックス=0
			fprintf(stdout, "Apploach Time[%d]ms\r\n", (CutPhaseTime) / 1000);
			speedTotal = 0.0;
			time = common_timer; //時間計測…
			fprintf(stdout, "\t<<<=== Cut B[%d] X[%d] Z[%d] ===>>>\n", b_position, x_position, z_position);
			//粗N回: JOBにn周目の切削開始を知らせる → n+1周目を要求
			//★割込み内のfprintf(アプローチ時)が終わってから知らせる。受信中に割込みで長く止まらないように★
			if (PathDataType == RoughMulti) RoughLapStarted = lapCount;
			CutPhaseNext(CUT_ToolPathRead);
		}
		break;

		//ツールパステーブル読み出し //////
	case CUT_ToolPathRead:

	#ifdef NEW_B_GEAR_RATIO
		bStep = 2;	//  9600/4800=2 新機構 ギア比1/12CUT PRE DONE
	#else
		bStep = 4;	// 19200/4800=4 旧機構 ギア比1/24
	#endif
		//周回の最初にテーブルの列を決める
		if (tblP == 0) {
			tblCol = (PathDataType == RoughMulti) ? ROUGH_LAP_COL(lapCount)
				   : (PathDataType == FinishMulti) ? 0	//仕上げ/鏡面N回は全周回で列0を使い回す
				   : (lapCount - 1);
			CutLapNow = lapCount;	//JOBに周回を知らせる（給水の切り替え）
		}
		if (tblP <  FULL_DATA_LEN) //0-4799のデータ読み出し
		{
			intTime =    ToolPathStepT[tblP][tblCol]; //T成分  速度を固定したかったらこれを固定すればいい
			xStep = (int)ToolPathStepX[tblP][tblCol]; //X成分を均等4800に配置したテーブル
			zStep = (int)ToolPathStepZ[tblP][tblCol]; //Z成分を均等4800に配置したテーブル
		}
		else if (tblP == FULL_DATA_LEN) //4800のデータ 最後のワンステップもあるので注意 
		{
			intTime = intTime; //時間はその変更しない
			xStep = (int)ToolPathStepX[0][tblCol]; //X成分はテーブルの0
			zStep = (int)ToolPathStepZ[0][tblCol]; //Z成分はテーブルの0
		}
		//xTotal += xStep;
		//zTotal += zStep;
		//if(abs(zStep) > 10) fprintf(stdout, "ERROR!!! zStep OVER  :%d , %d\n", tblP, zStep);

		{	//X,Bの大きいほうを時T分割比にする
			int tdiv = (xStep > bStep) ? xStep : bStep;
			//脱調しない最短時間 -> 最大ppsを決める 
			//1テーブル処理するのにかかる時間  =   T / 4.8(テーブル拡張分[1000ポイントの時間を4800に拡張しているので]) / T分割比  
			intr_us = (int)((double)intTime / 4.8 / tdiv);
			//★ maxPps(最大速度) が XXXXを超えないようにする★
			if (intr_us < 600) intr_us = 600;	// 312 -> 450 -> 600
#if(true)
			_pps = (1000000 / intr_us);	//1000000/600=1666
#else
			// 17s/1周に固定 1000000/ (17000000/4800) * 4
			_pps = 1129; // 1129;
#endif
			speedTotal += (double)intTime;//デバッグ
			//速度が違うならセット
		//	if (pps != _pps && tblP % 4 == 0) {	// 1200回 速度変更する場合(4800/4=1200)
			if (pps != _pps && tblP % 2 == 0) {	// 2400回 速度変更（コクコクいうので細かくした） 
			//	__disable_irq();//割り込みの禁止
				BaseIntervalSet(_pps);
			//	__enable_irq();//割り込み許可
				pps = _pps;
			}
		}
		//fprintf(stdout, "%d\n", xStep); 問題無し
		xTotal = 0;
		zTotal = 0;
		//マイクロステップ動作へ移行
		CutPhaseNext(CUT_SingleStep);

		//一周が終りなら(★4800★)  最後に１ステップ追加で回さないといけない
		if (++tblP >  FULL_DATA_LEN)
		{
			fprintf(stdout, "Now pos B:%d X:%d Z:%d\n", b_position, x_position, z_position);
			fprintf(stdout, "LAP[%d] ActualTime[%d]ms CalcTime:[%.0f]ms\n", lapCount, (common_timer - time) / 1000, speedTotal / 4.8 / 1000.0);
			fprintf(stdout, "b_total: [%d]\n", b_total);
			fprintf(stdout, "/_/_/_/_/_/_ Total X=%d z=%d /_/_/_/_/_/_\n", xTotal, zTotal);

			speedTotal = 0.0;		//2周目計測の為のリセット
			time = common_timer;	//2周目計測の為のリセット
			tblP = 0;				//テーブルインデックス=0
		//	tblJP = FULL_DATA_LEN * lapCount;	//ジャンプインデックス 4800 * ラップ数
			// 終了の条件								>>>下記の時は終わる
			if ((PathDataType == Finish1st || PathDataType == Rough1st)	//粗1回 or 仕上げ1回
				|| (PathDataType == Rough2nd && lapCount == 2)			//粗2回で周回2
				|| (PathDataType == Rough3rd && lapCount == 3)	 		//粗3回で周回3
				|| (PathDataType == Grooveing && lapCount == 2)			//溝で周回2
				|| (PathDataType == Finish2nd && lapCount == 2)			//仕上2回で周回2
				|| (PathDataType == Polish && lapCount == POLOSH_LAP)	//ポリッシュはとりあえず周回3
				|| (PathDataType == RoughMulti && lapCount >= RoughPassTotal)	//粗N回で周回N
				|| (PathDataType == FinishMulti && lapCount >= FinishPassTotal))	//仕上げ/鏡面N回で周回N
			{
				//--->終了、X軸退避
				fprintf(stdout, "***CUT End ->");
				x_motor_initial_SmallCurrent(MotDefCurX);
		#if false	// 10mm後退させる 
				x_destination = x_position - X_FEEDmm(10);
		#else		//スタンバイ位置まで後退 
				x_destination = X_FEEDmm(ReadValueData(StandbyXis));
		#endif
				x_mv_phase = PhaseBegin; //x_move()起動
				CutPhaseNext(CUT_WaitForJob); //JOBタスクからの指示待ち
			}
			// 溝切削かつ周回=1 の時は次の周回へ（ツールパステーブル読み出し）
			else if (PathDataType == Grooveing && lapCount == 1) {
				fprintf(stdout, "***GROOVE 1 End ->");
				++lapCount;
				CutPhaseNext(CUT_ToolPathRead); //ツールパステーブル読み出し
			}
#if false
			// 粗2回粗削りの1周目終り
			else if (PathDataType == Rough2nd) {
				fprintf(stdout, "***ROUGH(2) 1 End***\n");
				++lapCount;
				CutPhaseNext(CUT_Rough2); //粗削り2回目
			}
			// 粗3回粗削りの1周目終り
			else if (PathDataType == Rough3rd && lapCount == 1) {
				fprintf(stdout, "***ROUGH(3) 1 End***\n");
				++lapCount;
				CutPhaseNext(CUT_Rough2); //粗削り2回目
			}
			// 粗3回粗削りの2周目終り
			else if (PathDataType == Rough3rd && lapCount == 2) {
				fprintf(stdout, "***ROUGH(3) 2 End***\n");
				++lapCount;
				CutPhaseNext(CUT_Rough3); //粗削り3回目
			}
#else
			// 粗N回(ストリーミング)のn周目終り → 次の周回が展開済みなら続ける、まだなら待つ
			else if (PathDataType == RoughMulti) {
				if (RoughLapReady >= lapCount + 1) {
					fprintf(stdout, "***ROUGH(N) %d/%d End ->", lapCount, RoughPassTotal);
					++lapCount;
					CutPhaseNext(CUT_RoughN); //粗削りn回目
				}
				else {
					fprintf(stdout, "***ROUGH(N) %d/%d End, wait next pass ->", lapCount, RoughPassTotal);
					CutPhaseNext(CUT_RoughWaitNext); //次の周回データ待ち
				}
			}
			// 粗n回粗削りのn周目終り
			else if (PathDataType == Rough2nd || PathDataType == Rough3rd) {
				fprintf(stdout, "***ROUGH(2 or 3) %d End ->", lapCount);
				++lapCount;
				CutPhaseNext(CUT_RoughN); //粗削りn回目
			}
#endif
			// 仕上げ/鏡面N回: 次の周回へ（X を d だけ寄せてから同じテーブルを読む）
			else if (PathDataType == FinishMulti) {
				fprintf(stdout, "***FINISH(N) %d/%d End ->", lapCount, FinishPassTotal);
				++lapCount;
				CutPhaseNext(CUT_Finish2);
			}
			// 仕上げ2回設定で周回数が1の時は次の周回へ（ツールパステーブル読み出し）
			else if (PathDataType == Finish2nd && lapCount == 1) {
				fprintf(stdout, "***FINISH(Bevel/Flat) 1/2 End ->");
				++lapCount;
				CutPhaseNext(CUT_Finish2); //仕上げの2周目
			}
			//☆ポリッシュのテスト☆
			else if (PathDataType == Polish) {
				fprintf(stdout, "*** POLISH %d End ->", lapCount);
				++lapCount;
				CutPhaseNext(CUT_Polish); //ポリッシュのN周目
			}
			break;
		}
	//	★ここでbeakしたらダメ★

		/////////////////////////////////	
		/////マイクロステップ動作 ///////
		/////////////////////////////////	
	case CUT_SingleStep:

		//B軸を1step動かす
		if (bStep > 0) {
			b_motor_forward();
			++b_total; //デバッグ
			--bStep;
		}
		//X軸を動かす
		if (xStep > 0) {
			x_motor_forward();
			--xStep;
			--xTotal; //ゼロに戻っているか検証
		}
		else if (xStep < 0) {
			x_motor_backward();
			++xStep;
			++xTotal; //ゼロに戻っているか検証
		}
		//Z軸を動かす
		if (zStep > 0) {
			z_motor_forward();
			--zStep;
			--zTotal; //ゼロに戻っているか検証
		}
		else if (zStep < 0) {
			z_motor_backward();
			++zStep;
			++zTotal; //ゼロに戻っているか検証
		}
		//X,Z軸 = 0 なら…
		if (bStep == 0 && xStep == 0 && zStep == 0)
		{	//次の単ステップ読み出し
			CutPhaseNext(CUT_ToolPathRead);
		}
		break;

		//粗N回: 次の周回データ待ち（全軸その場で停止。タイムアウトはJOB側で見る）
	case CUT_RoughWaitNext:
		if (RoughLapReady >= lapCount + 1) {
			++lapCount;
			CutPhaseNext(CUT_RoughN); //粗削りn回目
		}
		break;

		//JOBタスクからの指示待ち
	case CUT_WaitForJob:
		//ここでJOBタスクからの指示を待つ… CUT_XisLeave
		break;

		//終了へ(JOBタスクから飛ばされる)
	case CUT_XisLeave:	
		CutPhaseNext(CUT_XisLeaveWait); //X軸後退を待つ
		break;

		//緊急停止
	case CUT_Stop:
		//X軸退避 XXmm後退させる
		x_destination = x_position - X_FEEDmm(10); //これを入れないと前進する場合がある★
		x_mv_phase = PhaseStop; //x_move() X軸 停止
		CutPhaseNext(CUT_XisLeaveWait);
		break;

		//X軸後退を待つ
	case CUT_XisLeaveWait:
		if (x_mv_phase == PhaseExit){
			BaseIntervalSet(DefaultPPS);//速度を戻す
			CutPhaseNext(CUT_End);
		}
		break;

	case CUT_Error:	//現在未使用
		CutPhaseNext(PhaseExit);
		DebugPrint("<Cutt Error!>\n");
		break;

	case CUT_End:
		CutPhaseNext(PhaseExit);
		//デバッグ
		DebugPrint("<Mecha Cutt done>\n");
		break; // → *** JobCut() ***に戻る

	default:	// PhaseExit(-) はここに来る
		break;
	}
}


/// <summary>
/// マテリアル測定
/// </summary>
/// <param name=""></param>
void actionMaterialTrace(void)
{
	enum
	{
		MTRC_Begin = PhaseBegin,
		MTRC_BXZ_MoveWait,
		MTRC_T_MoveWait,
	//	MTRC_X_BackAdjust,
		MTRC_T_MoreDdjust,
		MTRC_X_Pause0,
		MTRC_X_MoveWait,
		MTRC_X_Pause1,
		MTRC_TraceB,
		MTRC_TraceX,
		MTRC_X_Pause2,
		MTRC_TraceDone,
		MTRC_T_OriginWait,
		MTRC_XB_OriginWait,
	//	MTRC_Error,
		MTRC_End
	};

	static int time;
	static int16_t encR, encRsave;
//#ifndef NEW_B_GEAR_RATIO
//	const int B_OVERLAP = 384;
//#else
//	const int B_OVERLAP = 192;	//新機構 ギア比1/12 20260804
//#endif
	const int T_ORIGIN = 0;
	static int T_VERTICAL;		//アームを90度動かすT軸ステップ
	const int T_PULS = 109;		//エンコーダーRの150ステップ分T軸ステップ（ 150 * (1 / 1.37) = 109 ）
	static int encr_base;
	//                          4800
	const int B_VERTICAL = (FULL_DATA_LEN / 2 + (int)ReadValueData(OriginBis) * StepMultiB); //初期位置含む 20271117
	const int B_ROUND =    (FULL_DATA_LEN * 2); // 20261119
	const double X_MESURE = 20.0; //原点から20mm右
	const double Z_MESURE = 70.0; //原点から70mm下
	static int loopCount;
	static int bStep, xStep, zStep, tStep, preSetR;
	static int encRmax, encRmin;
	static int bInterval = 1;
	static int xInterval = 1;
	static int x_base;
	static int trace_data_p;
	double trace_data;
	const double rncRBytStep = 1.37;	// EncR/T軸ステップ= 1.37
	static int checkCnt;
	const int ppsBase = 3200;	// 2600で 11.5s
	const int B_MOTR_A = 28;	//B軸電流
	const int X_MOTR_A = 7;		//X軸電流 8->7
	static int r_vertical;	//★これがアームが直角の時の想定エンコーダR★
//	bool MaterialTraceAuto;	//オートでスタート（終了時Z軸はそのままにする）
 
	//状態遷移
	switch (mtracePhase) {

		//ここから起動
	case MTRC_Begin:
		MtraceErrStatus = 0;
		BaseIntervalSet(ppsBase); 
	//	bStep = -B_OVERLAP;
		bStep = 0;
		loopCount = 0;
		//B軸を90度回す
		b_destination = B_VERTICAL;
		b_mv_phase = PhaseBegin;
		//X軸を原点からXXmm右にする
		x_destination = X_FEEDmm(X_MESURE);
		x_mv_phase = PhaseBegin;
		//Z軸を原点からXXmm下にする
		z_destination = Z_FEEDmm(Z_MESURE);
		z_mv_phase = PhaseBegin;
		mTracePhaseNext(MTRC_BXZ_MoveWait);
		break;

	case MTRC_BXZ_MoveWait:
		if (b_mv_phase == PhaseExit && x_mv_phase == PhaseExit && z_mv_phase == PhaseExit) {

			//T軸が直角になるアライメントを取得
			T_VERTICAL = (int)ReadValueData(AlgnTis);
			//そのときのエンコーダRの値（想定）
			r_vertical = (int)((double)T_VERTICAL * rncRBytStep);
			fprintf(stdout, "r_vertical[%d]\r\n", r_vertical);

			//それにマイナス与圧（アームの押し代）を与える 
			// //T_VERTICAL += (int)((double)ENCR_BASE * 0.726); //☆☆☆ EncR：Tstep = 0.726:1 ☆☆☆

			BaseIntervalSet(ppsBase / 2); //move()だけど遅くしとく
			checkCnt = 0;
			encRsave = enc_getval(ENC_R);	//エンコーダRを記録
			mTracePhaseNext(MTRC_T_MoveWait);
		}
		break;

		//T軸アームをレンズに当たるまで前進
		//エンコーダRが動かなくなるポイント（レンズに当たった）を探る
	case MTRC_T_MoveWait:
		t_motor_forward();
		++t_position;	
		++checkCnt;
	//	TRCのあとだとエンコーダーRが最初から大きな値(2893など)になっているのでいきなりビンゴになるので形状トレースが終わったらリセットしておくこと
		//エンコーダR変化したら0からカウント（動き始めはなかなか動かないので100以上を条件）
		if (abs(enc_getval(ENC_R)) < 100 || encRsave != enc_getval(ENC_R)) {
			checkCnt = 0;
			encRsave = enc_getval(ENC_R);
		}
		//エンコーダRが10回以上停止したらビンゴ!とする
		else if(checkCnt > 10){
			fprintf(stdout, "BINGO!! [%d]\n", enc_getval(ENC_R));
		//	IntrFlg = false; fprintf(stdout, "Hit F2\n");
			encr_base = enc_getval(ENC_R); //新しいエンコーダR基準
			//T軸さらに前進
			t_destination = t_position + T_PULS;
			t_mv_phase = PhaseBegin;
			mTracePhaseNext(MTRC_T_MoreDdjust);
			fprintf(stdout, "BEFORE t_p[%d] encR[%d] \n", t_position, enc_getval(ENC_R));
		}
		//マテリアルレンズが無いときのエラーチェック
	//	if (-3480 > enc_getval(ENC_R)) {	
		if (t_position > (int)ReadValueData(AlgnTis) + 500) {
			//アームが直角まで来たらマテリアルが小さすぎです
			MtraceErrStatus = 1;	//エラー番号
			mTracePhaseNext(MTRC_TraceDone);
			fprintf(stdout, "No Lens Error!! [%d]\n", enc_getval(ENC_R));
		//	IntrFlg = false;  fprintf(stdout, "Hit F2\n");
		}
		break;

		//T軸をさらに前進させて
	case MTRC_T_MoreDdjust:
		if (t_mv_phase == PhaseExit) {
			mTracePhaseNext(MTRC_X_Pause1);
			fprintf(stdout, "AFTER  t_p[%d] encR[%d] \n", t_position, enc_getval(ENC_R));
		//	IntrFlg = false;  fprintf(stdout, "Hit F2\n");
		}
		break;

		//休憩1
	case MTRC_X_Pause1:
		if (mTracePhaseTime > TIMEms(300)) {
			b_motor_initial_SmallCurrent(B_MOTR_A);	//B軸の消音モード
			x_motor_initial_SmallCurrent(X_MOTR_A);	//X軸の消音モード
			encRmax = 0, encRmin = 1000;
			x_base = (int)ReadValueData(AlgnTrcXp);
			trace_data_p = 0;
			fprintf(stdout, "EncR[%d] TargetX[%d] AlgnX[%d]\r\n", enc_getval(ENC_R), x_position, x_base);
			time = common_timer; //時間計測…
			//B軸脱調対策で最初は遅く
			BaseIntervalSet(ppsBase / 3);
			mTracePhaseNext(MTRC_TraceB);
		}
		break;

		//ここからトレース
	case MTRC_TraceB:
		++loopCount;
		// Enc_R   : 0.02  mm / Step 
		// Xモータ : 0.005 mm / Step
		BaseIntervalControl(ppsBase, 400); //徐々に速度戻す
		//エンコーダRを読む
		encR = enc_getval(ENC_R);
		//EncR最大チェック
		if (-3480 > encR) {
			fprintf(stdout, "==== Material Trace Error EnR too Small!! [%d] ======\r\n", encR);
			MtraceErrStatus = 2;	//エラー番号
			mTracePhaseNext(MTRC_TraceDone);
			break;
		}
		xStep = (encR - encr_base) * 4;
		//if (loopCount % 100 == 0) { ガタガタゆう
		//	fprintf(stdout, "encR[%d] xStep[%d]\r\n", encR, xStep);
		//}
		//偏差によってXインターバルを変える
		if ((abs(xStep / 4) > 100)) {
			xInterval = 2;	//★X間引きは2以上でないとうるさい★
		}
		else if ((abs(xStep / 4) > 70)) { //150
			xInterval = 3;
		}
		else if ((abs(xStep / 4) > 50)) {
			xInterval = 4;
		}
		else if ((abs(xStep / 4) > 25)) {
			xInterval = 8;
		}
		else if ((abs(xStep / 4) > 10)) {
			xInterval = 32;
		}
		else {
			xInterval = 128;
		}

		//偏差によってBインターバルを変える
#ifndef NEW_B_GEAR_RATIO
		if ((abs(xStep / 4) > 100)) {
			//bInterval = 2;
		}
		else if ((abs(xStep / 4) > 70)) {
			bInterval = 2;
		}
		else { //if ((abs(xStep / 4) < 50)) {
			bInterval = 1;
		}
#else   //B軸ギア比1/12 新機構
		if ((abs(xStep / 4) > 100)) {
			bInterval = 5;
		}
		else if ((abs(xStep / 4) > 70)) {
			bInterval = 3;
		}
		else { //if ((abs(xStep / 4) < 50)) {
			bInterval = 2;
		}
#endif
		//for Debug
		if (encR > encRmax) encRmax = encR;
		if (encR < encRmin) encRmin = encR;
		////デバッグ表示   19200 / 48 = 400
		//if (bStep % 48 == 0)  fprintf(stdout, "%d,%d\r\n", (360 * bStep / 19200), encR);

		//間欠でB軸を動かす(A)
		if (loopCount % bInterval == 0) {
			b_motor_forward();
			//++b_position;
			++bStep;
			//トレースデータ採取 ☆オーバーラップしているので "bStep>=0" の条件を入れている☆ 
		//	if (bStep >= 0 && bStep % 16 == 0) { 	// 19200 / 16 = 1200
			if (bStep >= 0 && bStep %  8 == 0) { 	//  9600 /  8 = 1200
				//エンコーダRの差分を求めて mm変換
			//	int encRdiff = (encr_base - encR);
				int encRdiff = (r_vertical + encR); //直角との差分  2883 + (-2400) = 400
				double enc_r_diff = R_FEEDstp(encRdiff); //mm変換
				//Xステップ差分を…mm変換
				int x_diff_step = x_position - x_base;
				double x_diff = X_FEEDstp(x_diff_step);	//mm変換
				//エンコーダ差分とX軸差分を足して、ジグの半径（加算）
				trace_data = x_diff + enc_r_diff + (double)(ReadValueData(AlgnJigRad));
				// um変換してマテリアルテーブルに格納
				MaterialData[trace_data_p++] = (int)(trace_data * 1000.0); //um
			//	if(trace_data_p == 40)	fprintf(stdout, "%0.2f,%0.2f,%0.2f\r\n", trace_data, enc_r_diff, x_diff);
			}
		}
		//間欠でX軸を動かす(A)
		if (loopCount % xInterval == 0) { // 2=ok , 4=遅い 
			//fprintf(stdout, "%d,%d,%d\r\n", (360 * bStep / 19200), encR, xStep);
			//(+)
			if (xStep > 0) {
				x_motor_forward();
				//++x_position;
				//Xがスタンバイ位置の2.5倍にきたらエラー!★いびつな形のマテリアルの場合、砥石にぶつかる対策
				if (x_position > X_FEEDmm(ReadValueData(StandbyXis) * 2.5)) {
					MtraceErrStatus = 3;	//エラー番号
					mTracePhaseNext(MTRC_X_Pause2);
					break;
				}
			}
			//(-)
			else if (xStep < 0) {
				x_motor_backward();
				//--x_position;
			}
		}

		//トレース終わったら
		if (bStep > B_ROUND) {
			fprintf(stdout, "Lap time[%d]ms\r\n", (common_timer - time) / 1000);
			mTracePhaseNext(MTRC_X_Pause2);
		}
		break;

		//休憩2
	case MTRC_X_Pause2:
		if (mTracePhaseTime > TIMEms(300)) {
			mTracePhaseNext(MTRC_TraceDone);
			fprintf(stdout, "encR  MAX:%d, MIN:%d\r\n", encRmax, encRmin);
		}
		break;

		//トレース終わり…T軸戻す
	case MTRC_TraceDone:
		//BaseIntervalSet(DefaultPPS); //速度戻す
		//T軸を戻す
		t_destination = T_ORIGIN;
		t_mv_phase = PhaseBegin;
		mTracePhaseNext(MTRC_T_OriginWait);
		break;

		//T軸が戻るのを待つ
	case MTRC_T_OriginWait:
		if (t_mv_phase == PhaseExit) {
			//X軸、Z軸、B軸を戻す
			BaseIntervalSet(DefaultPPS); //速度戻す
			b_motor_initial();	//Bモータ設定戻す
			x_motor_initial();	//Xモータ設定戻す
			z_motor_initial();	//Zモータ設定戻す
			b_destination = (int)ReadValueData(OriginBis) * StepMultiB;	// B_ORIGIN;
			x_destination = X_FEEDmm(ReadValueData(StandbyXis));		// X_ORIGIN;
			//マニュアルで動かすときはZ軸を戻す。オートの時はZ軸はそのまま
			if (!MaterialTraceAuto) {
				z_destination = Z_FEEDmm(ReadValueData(StandbyZis));	// Z_ORIGIN;
			}
			x_mv_phase = PhaseBegin;
			z_mv_phase = PhaseBegin;
			b_mv_phase = PhaseBegin;
			mTracePhaseNext(MTRC_XB_OriginWait);
		}
		break;

		//X軸、Z軸、B軸が戻るのを待つ
	case MTRC_XB_OriginWait:
		if (x_mv_phase == PhaseExit && z_mv_phase == PhaseExit && b_mv_phase == PhaseExit) {
			mTracePhaseNext(MTRC_End);
		}
		break;

		//終了（エラーでもここを通る）
	case MTRC_End:
		mTracePhaseNext(PhaseExit);
		//エラーメッセージはJobタスクがする
		break; // → *** Job ***に戻る

	default:	// PhaseExit(-1) はここに来る
		break;
	}
}

/// <summary>
/// 形状トレース（アライメント動作も含む）
/// TraceAlignment = 0 の時はトレース
/// TraceAlignment = 1 の時はアライメント(AlgnTrcXp, AlgnThiZup, AlgnThiZdn)
/// TraceAlignment = 2 の時は厚み表示テスト
/// </summary>
/// <param name=""></param>
void actionTrace(void)
{
	enum
	{
		TRC_Begin = PhaseBegin,
		TRC_BXZ_MoveWait,
		TRC_T_MoveWait,
		TRC_X_Pause0,
		TRC_X_MoveWait,
		TRC_X_Pause1,
		TRC_AlignPre1,		//厚みアライメント準備
		TRC_AlignPre2,		//厚みアライメント準備
		TRC_AlignPre3,		//厚みアライメント準備
		TRC_UpAlign,		//上厚みアライメント
		TRC_UpAlignPause,	//ちょっと待つ
		TRC_DnAlign,		//下厚みアライメント
		TRC_DnAlignPause,	//ちょっと待つ
		TRC_TraceB,
		TRC_TraceX,
		TRC_X_Pause2,
		TRC_TraceDone,
		TRC_T_OriginWait,
		TRC_XB_OriginWait,
		TRC_End
	};

	static int time;
	static int16_t encR;
#ifndef NEW_B_GEAR_RATIO
	const int B_OVERLAP = 384;
	const int B_VERTICAL = (FULL_DATA_LEN - B_OVERLAP);
	const int B_ROUND = (FULL_DATA_LEN * 4);
#else
//	const int B_OVERLAP = 192;	//新機構 ギア比1/12 たぶん要らないので外す
	//                          4800                             
	const int B_VERTICAL = (FULL_DATA_LEN / 2 + (int)ReadValueData(OriginBis) * StepMultiB); //初期位置含む 20271117
	const int B_ROUND =    (FULL_DATA_LEN * 2); // 20261119
#endif
	const int T_ORIGIN = 0;
	static int T_VERTICAL;
	const int ENCR_BASE = 150;
	const double X_MESURE = 30.0; //原点から30mm右	形状測定
	const double Z_MESURE = 70.0; //原点から70mm下
	static int loopCount;
	static int bStep, xStep; // , zStep;
	static int encRmax, encRmin;
	static int bInterval = 1;
	static int xInterval = 1;
	static int x_base;
	static int trace_data_p;
	double trace_data;
	static int PPS_BASE; // 2800(トレース時）、3200（アライメント時）
	///	B軸だけなら行ける X軸動かすと脱調する?? ただしB軸を動かしっぱなしにすると行ける。答え）B軸を動かしたり止めたりしたら脱調する
	const int B_MOTR_A = 28;	//B軸電流
	const int X_MOTR_A = 7;		//X軸電流 8->7
	const int Z_MOTR_A = 20;	//Z軸電流アライメント用  10-> 20 20261104
	const int Z_MOTR_B = 10;	//Z軸電流トレース用（トレースではZを動かさないのでどうでもいい）
	const int16_t ENCL_BASE = 200; // 100->200
	static double setVal;

	//状態遷移
	switch (tracePhase) {

		//起動時
	case TRC_Begin:
		TraceErrStatus = 0;
	//	bStep = -B_OVERLAP;
		bStep = 0;
		loopCount = 0;
		//トレースアライメント／テストの時はB軸は初期位置
		if (TraceAlignment != 0) {
			b_destination = (int)ReadValueData(OriginBis) * StepMultiB;
			PPS_BASE = 3200; //20261104
		}
		//トレースの時はB軸を(1/2回転)直角にする
		else { //==0
			b_destination = B_VERTICAL;
			PPS_BASE = 2800;
		}
		b_mv_phase = PhaseBegin;
		//X軸を原点からXXmm右にする
		x_destination = X_FEEDmm(X_MESURE);
		x_mv_phase = PhaseBegin;
		//Z軸を原点からXXmm下にする
		z_destination = Z_FEEDmm(Z_MESURE);
		z_mv_phase = PhaseBegin;
		TracePhaseNext(TRC_BXZ_MoveWait);
		break;

	case TRC_BXZ_MoveWait:
		if (b_mv_phase == PhaseExit && x_mv_phase == PhaseExit && z_mv_phase == PhaseExit) {
			//T軸が直角になるアライメントを取得
			T_VERTICAL = (int)ReadValueData(AlgnTis);
		//	fprintf(stdout, "T_VERTICAL[%d]\r\n", T_VERTICAL);
			//それにマイナス与圧（アームの押し代）を与える
			T_VERTICAL += (int)((double)ENCR_BASE * 0.726); //☆☆☆ EncR：Tstep = 0.726:1 ☆☆☆
		//	fprintf(stdout, "T_VERTICAL[%d]\r\n", T_VERTICAL);
			t_destination = T_VERTICAL;
			t_mv_phase = PhaseBegin;
			TracePhaseNext(TRC_T_MoveWait);
			fprintf(stdout, "\t<<<===Trace B[%d]===>>>\n", b_position);
		}
		break;

	case TRC_T_MoveWait:
		if (t_mv_phase == PhaseExit) {
			TracePhaseNext(TRC_X_Pause0);
		}
		break;

		//ちょっと休憩
	case TRC_X_Pause0:
		if (TracePhaseTime > TIMEms(300)) {
		//	fprintf(stdout, "befor reset EncR[%d] [%d]\r\n", enc_getval(ENC_R), enc_getval(ENC_R) + ENCR_BASE);
			//★ここで Rエンコーダリセット★
			enc_setval(ENC_R, 0);
			//X軸をバックさせる(アームを押す)
			xStep = 0;
			BaseIntervalSet(PPS_BASE / 3); //最初は遅く
			TracePhaseNext(TRC_X_MoveWait);
			//IntrFlg = false;  fprintf(stdout, "Hit F2\n");
		}
		break;

		//X軸をアームが反応するまで寄せて行って
	case TRC_X_MoveWait:
		BaseIntervalControl(PPS_BASE, 400); //徐々に速度戻す
		x_motor_backward();
		//エンコーダが基準になったら…
		if (enc_getval(ENC_R) > ENCR_BASE) {
		//	IntrFlg = false;
			TracePhaseNext(TRC_X_Pause1);
		}
		break;

		//休憩1
	case TRC_X_Pause1:
		if (TracePhaseTime > TIMEms(300)) {
			encR = enc_getval(ENC_R);//エンコーダRを読む
			b_motor_initial_SmallCurrent(B_MOTR_A);	//B軸の消音モード
			encRmax = 0, encRmin = 1000;
			x_base = (int)ReadValueData(AlgnTrcXp);
			trace_data_p = 0;
			//トレースアライメント／テスト ならアームを当てて１点の厚み計って終わり…
			if (TraceAlignment == 1 || TraceAlignment == 2) {
				//アライメントならパラメータを記録
				if (TraceAlignment == 1) {
					fprintf(stdout, "<<<Trace Alignment>>> EncR[%d] NewAlgnX[%d] OldAlgnX[%d]\r\n", encR, x_position, x_base);
					//初期位置デバッグ表示 ★ジグを測定したときの x_position が AlgnTrcXp になる★
					//書き込みは下側(AlgnThiZdn)を測ったあとに3つまとめて（範囲チェックのため）2026-12-11
					trcAlgnPendXp = (float)x_position;
				}
				//テストなら1点のShapeデータとしてX値も記録する
				else { //TraceAlignment == 2
					//エンコーダRの差分を求めて mm変換
					int encRdiff = (ENCR_BASE - encR);
					double enc_r_diff = R_FEEDstp(encRdiff); //mm変換
					//Xステップ差分を…mm変換
					int x_diff_step = x_position - x_base;
					double x_diff = X_FEEDstp(x_diff_step);	//mm変換
					//エンコーダ差分とX軸差分を足して、ジグの半径（加算）
					trace_data = x_diff - enc_r_diff + (double)(ReadValueData(AlgnJigRad));
					//グローバルに格納
					TraceTestRR = trace_data; //mm
				}
				//x_motor_initial_SmallCurrent(X_MOTR_B); 退避はx_move()を使うので電流設定は無意味
				//encRがフリー＋4mmになるまでXを前進
				x_destination = x_position + (int)((double)ENCR_BASE * (double)(1.0 / 0.726)) + X_FEEDmm(4); //
				x_mv_phase = PhaseBegin;
				TracePhaseNext(TRC_AlignPre1); //厚みアライメントへ…
			}
			//トレースなら…
			else {
				x_motor_initial_SmallCurrent(X_MOTR_A);//弱め
			//	fprintf(stdout, "EncR[%d] TargetX[%d] AlgnX[%d]\r\n", encR, x_position, x_base);
				time = common_timer; //時間計測…
				//B軸脱調対策で最初は遅く
				BaseIntervalSet(PPS_BASE / 3);
				z_motor_initial_SmallCurrent(Z_MOTR_B);	//トレース用Z軸電流 20261104 
				TracePhaseNext(TRC_TraceB); 
			}
		}
		break;

		//厚みアライメント準備１
	case TRC_AlignPre1:
		if (x_mv_phase == PhaseExit) {
			z_destination = z_position - Z_FEEDmm(35);
			z_mv_phase = PhaseBegin;
			TracePhaseNext(TRC_AlignPre2);
		//	IntrFlg = false;
		}
		break;

		//厚みアライメント準備２
	case TRC_AlignPre2:
		if (z_mv_phase == PhaseExit) {
			//アライメントのときだけジグの奥まで突っ込む
			if (TraceAlignment == 1) x_destination = x_position - X_FEEDmm(7); //要調整
			else                     x_destination = x_position - X_FEEDmm(5); //要調整
			x_mv_phase = PhaseBegin;
			TracePhaseNext(TRC_AlignPre3);
		//	IntrFlg = false;
		}
		break;

		//厚みアライメント準備3
	case TRC_AlignPre3:
		if (x_mv_phase == PhaseExit) {
			enc_setval(ENC_L, 0);	//エンコーダLをリセット
			TracePhaseNext(TRC_UpAlign);
			BaseIntervalSet(PPS_BASE / 3); //最初は遅く
			z_motor_initial_SmallCurrent(Z_MOTR_A);	//厚みアライメント用 Z軸電流  @@@@
		//	IntrFlg = false;
		}
		break;

		//上厚みアライメントのためZを上へ
	case TRC_UpAlign:
		BaseIntervalControl(PPS_BASE, 1600); //徐々に速度戻す 1600->3200
		z_motor_backward();

		//Zが原点付近にきたらエラー!!!
		if (z_position < zPosMin + 400) {
			TraceErrStatus = 2;	//エラー番号
			TracePhaseNext(TRC_TraceDone);
			break;
		}
		//ちょっと多めに凹ます
		if (enc_getval(ENC_L) > ENCL_BASE) {
			TracePhaseNext(TRC_UpAlignPause);
		}
		break;

		//ちょっと休憩してからUPデータ決定
	case TRC_UpAlignPause:
		if (TracePhaseTime > TIMEms(300)) {
			//アライメントならパラメータを記録
			if (TraceAlignment == 1) {
				//1)現在のZ位置をmmに変換
			//	int zStep = z_position + ENCL_BASE;
				int zStep = z_position + enc_getval(ENC_L); // エンコーダを凹ました分をマイナス? プラス?
				setVal = Z_FEEDstp(zStep);
				//2)ジグの厚みマイナス
				setVal = setVal - (double)ReadValueData(AlgnJigThic);
				//3)サクションカップ差分をマイナス
				setVal = setVal - DIFF_SUCTIONCUP;
				//3)上側厚みアライメント(AlgnThiZup)は下側を測ったあとにまとめて書く 2026-12-11
				trcAlgnPendZup = (float)setVal;
				zStep = X_FEEDmm(setVal); //デバッグ用
				//fprintf(stdout, "<<<Thickness Alignment Up  >>> Z:%d [%0.2f]\r\n", zStep, setVal);
			}
			//テストなら
			else { //TraceAlignment == 2
				TraceTestUp = Z_FEEDstp(z_position) + L_FEEDstp(enc_getval(ENC_L)); //エンコーダ補正
				TraceTestUp = TraceTestUp - ReadValueData(AlgnThiZup);					  //アライメントで補正 (mm)
			//	fprintf(stdout, "<<<Thickness Up  >>> [%0.2f] ENC_L:%d\n", TraceTestUp, enc_getval(ENC_L));
			}
			BaseIntervalSet(PPS_BASE / 3); //最初は遅く 20260829B
			TracePhaseNext(TRC_DnAlign);
		}
		break;

		//下厚みアライメントのためZを下へ
	case TRC_DnAlign:
		BaseIntervalControl(PPS_BASE, 1600); //徐々に速度戻す 1600->3200
		z_motor_forward();
		//Zが最大付近にきたらエラー!!!
		if (z_position > zPosMax - 400) {
			TraceErrStatus = 3;	//エラー番号
			TracePhaseNext(TRC_TraceDone);
			break;
		}
		//ちょっと多めに凹ます
		if (enc_getval(ENC_L) < -ENCL_BASE) {
			TracePhaseNext(TRC_DnAlignPause);
		}
		break;

		//ちょっと休憩してからDWONデータ決定
	case TRC_DnAlignPause:
		if (TracePhaseTime > TIMEms(300)) {
			//アライメントならパラメータを記録
			if (TraceAlignment == 1) {
				//1)現在のZ位置をmmに変換
			//	int zStep = z_position - ENCL_BASE;
				int zStep = z_position + enc_getval(ENC_L); //エンコーダを凹ました分をマイナス? プラス? 
				setVal = Z_FEEDstp(zStep);
				//2)サクションカップ差分をマイナス
				setVal = setVal - DIFF_SUCTIONCUP;
				//3)今の値から±5mm以上違うものがあれば、3つとも書き込まないでエラー 2026-12-11
				//  AlgnTrcXp は X のステップ数なので mm に直して比べる
				{
					const double LIM = 5.0;
					double dXp  = X_FEEDstp((int)trcAlgnPendXp) - X_FEEDstp((int)ReadValueData(AlgnTrcXp));
					double dZup = trcAlgnPendZup - ReadValueData(AlgnThiZup);
					double dZdn = setVal - ReadValueData(AlgnThiZdn);
					//まだ一度も設定されていない（0）ものはチェックしない
					if (ReadValueData(AlgnTrcXp) == 0.0) dXp = 0.0;
					if (ReadValueData(AlgnThiZup) == 0.0) dZup = 0.0;
					if (ReadValueData(AlgnThiZdn) == 0.0) dZdn = 0.0;
					if (fabs(dXp) >= LIM || fabs(dZup) >= LIM || fabs(dZdn) >= LIM) {
						fprintf(stdout, "Thickness alignment range over!! dXp:%0.2f dZup:%0.2f dZdn:%0.2f (mm) -> not changed\r\n", dXp, dZup, dZdn);
						TraceErrStatus = 9;	//エラー番号（範囲外）
						TracePhaseNext(TRC_TraceDone);
						break;
					}
					SetValueData(AlgnTrcXp, trcAlgnPendXp);
					SetValueData(AlgnThiZup, trcAlgnPendZup);
				}
				//下側厚みアライメント(AlgnThiZdn)をセット
				SetValueData(AlgnThiZdn, (float)setVal);
				zStep = X_FEEDmm(setVal); //デバッグ用
				//fprintf(stdout, "<<<Thickness Alignment Down>>> Z:%d [%0.2f]\r\n", zStep, setVal);
			}
			//テストなら
			else { //TraceAlignment == 2
				TraceTestDown = Z_FEEDstp(z_position) + L_FEEDstp(enc_getval(ENC_L)); //エンコーダ補正
				TraceTestDown = TraceTestDown - ReadValueData(AlgnThiZdn);			 //アライメントで補正 (mm)
				//fprintf(stdout, "<<<Thickness>>> R:%0.2f U:%0.2f D:%0.2f T:%0.2f\n", TraceTestRR, TraceTestUp, TraceTestDown, TraceTestUp - TraceTestDown);
			}
			BaseIntervalSet(PPS_BASE); //速度戻す
			TracePhaseNext(TRC_X_Pause2);
		}
		break;

		//ここからトレース
	case TRC_TraceB:
		++loopCount;
		// Enc_R   : 0.02  mm / Step 
		// Xモータ : 0.005 mm / Step
		BaseIntervalControl(PPS_BASE, 400); //徐々に速度戻す
		//エンコーダRを読む
		encR = enc_getval(ENC_R);
		if (encR < 10) {
			fprintf(stdout, "==== EncoderR Too Small!! [%d] ======\r\n", encR);
			TraceErrStatus = 4;	//エラー番号
			TracePhaseNext(TRC_TraceDone);
			break;
		}
		xStep = (encR - ENCR_BASE) * 4;
		//偏差によってXインターバルを変える
		if ((abs(xStep / 4) > 100)) {
			xInterval = 2;	//★X間引きは2以上でないとうるさい★
		}
		else if ((abs(xStep / 4) > 70)) {
			xInterval = 3;
		}
		else if ((abs(xStep / 4) > 50)) {
			xInterval = 4;
		}
		else if ((abs(xStep / 4) > 25)) {
			xInterval = 8;
		}
		else if ((abs(xStep / 4) > 10)) {
			xInterval = 32;
		}
		else {
			xInterval = 128;
		}
		//偏差によってBインターバルを変える
#ifndef NEW_B_GEAR_RATIO
		if ((abs(xStep / 4) > 100)) {
			//bInterval = 2;
		}
		else if ((abs(xStep / 4) > 70)) {
			bInterval = 2;
		}
		else { //if ((abs(xStep / 4) < 50)) {
			bInterval = 1;
		}
#else   //B軸ギア比1/12 新機構
		if ((abs(xStep / 4) > 100)) {
			bInterval = 6;
		}
		else if ((abs(xStep / 4) > 70)) {
			bInterval = 3;
		}
		else { //if ((abs(xStep / 4) < 50)) {
			bInterval = 2;
		}
#endif
		//for Debug
		if (encR > encRmax) encRmax = encR;
		if (encR < encRmin) encRmin = encR;
		////デバッグ表示   19200 / 48 = 400
		//if (bStep % 48 == 0)  fprintf(stdout, "%d,%d\r\n", (360 * bStep / 19200), encR);

		//間欠でB軸を動かす(A)
		if (loopCount % bInterval == 0) {
			b_motor_forward();
			//++b_position;
			++bStep;
			//トレースデータ採取 ☆オーバーラップしているので注意☆
		//	if (bStep >= 0 && bStep % 16 == 0) { 	// 19200 / 16 = 1200
			if (bStep >= 0 && bStep % 8 == 0)  { 	//  9600 /  8 = 1200 20260804
				//エンコーダRの差分を求めて mm変換
				int encRdiff = (ENCR_BASE - encR);
				double enc_r_diff = R_FEEDstp(encRdiff); //mm変換
				//Xステップ差分を…mm変換
				int x_diff_step = x_position - x_base;
				double x_diff = X_FEEDstp(x_diff_step);	//mm変換
				//エンコーダ差分とX軸差分を足して、ジグの半径（加算）
				trace_data = x_diff - enc_r_diff + (double)(ReadValueData(AlgnJigRad));
				// um変換してトレースデータテーブルに格納
				TraceData[trace_data_p++] = (int)(trace_data * 1000.0); //um
			//	fprintf(stdout, "%d,%d\n", trace_data_p - 1,TraceData[trace_data_p - 1]);
				//if(trace_data_p < 40)	fprintf(stdout, "%0.2f,%0.2f,%0.2f\r\n", trace_data, enc_r_diff, x_diff);
			}
		}
		//間欠でX軸を動かす(A)
		if (loopCount % xInterval == 0) { // 2=ok , 4=遅い 
			//fprintf(stdout, "%d,%d,%d\r\n", (360 * bStep / 19200), encR, xStep);
			//(+)
			if (xStep > 0) {
				x_motor_forward();
			}
			//(-)
			else if (xStep < 0) {
				x_motor_backward();
			}
		}

		//トレース終わったら
		if (bStep > B_ROUND) {
			fprintf(stdout, "bStep=%d  LapTime[%d]ms\r\n", bStep, (common_timer - time) / 1000);
			TracePhaseNext(TRC_X_Pause2);
		}
		break;

		//休憩2
	case TRC_X_Pause2:
		if (TracePhaseTime > TIMEms(300)) {
			TracePhaseNext(TRC_TraceDone);
			//fprintf(stdout, "encR  MAX:%d, MIN:%d\r\n", encRmax, encRmin);
		}
		break;

		//トレース終わり…T軸戻す
	case TRC_TraceDone:
		//BaseIntervalSet(DefaultPPS); //速度戻す
		//T軸を戻す
		t_destination = T_ORIGIN;
		t_mv_phase = PhaseBegin;
		TracePhaseNext(TRC_T_OriginWait);
		break;

		//T軸が戻るのを待つ
	case TRC_T_OriginWait:
		if (t_mv_phase == PhaseExit) {
			enc_setval(ENC_R, 0);	//Rエンコーダリセット ★次にマテリアルトレースするときにおかしくなるのでここでリセットしておく★
			//X軸、Z軸、B軸を戻す
			BaseIntervalSet(DefaultPPS); //速度戻す
			b_motor_initial();	//Bモータ設定戻す
			x_motor_initial();	//Xモータ設定戻す
			z_motor_initial();	//Xモータ設定戻す
			b_destination = (int)ReadValueData(OriginBis) * StepMultiB;	// B_ORIGIN;
			x_destination = X_FEEDmm(ReadValueData(StandbyXis));		// X_ORIGIN;
			z_destination = Z_FEEDmm(ReadValueData(StandbyZis));		// Z_ORIGIN;
			x_mv_phase = PhaseBegin;
			z_mv_phase = PhaseBegin;
			b_mv_phase = PhaseBegin;
			TracePhaseNext(TRC_XB_OriginWait);
		}
		break;

		//X軸、Z軸、B軸が戻るのを待つ
	case TRC_XB_OriginWait:
		if (x_mv_phase == PhaseExit && z_mv_phase == PhaseExit && b_mv_phase == PhaseExit) {
			TracePhaseNext(TRC_End);
		}
		break;

		//終了（エラーでもここを通る）
	case TRC_End:
		TracePhaseNext(PhaseExit);
		//エラーメッセージはJobタスクがする
		break; // → *** Job ***に戻る

	default:	// PhaseExit(-) はここに来る
		break;
	}
}


/// <summary>
/// 新チャックのシーケンス
/// モーター1周（400step）で2.48mm動く→ 400/2.48mm → 161.3(Step) / 1mm  		
/// 
/// 追加StepとkNの関係
/// chu 40	で 0.11
/// chu 50	で 0.16
/// chu 70	で 0.19
/// chu 80	で 0.22
/// chu 85	で 0.22
/// chu 90	で 0.23
/// chu 95	で 0.20
/// chu 97	で 0.26
/// chu 99	で 0.26
/// chu 100	で 0.26
/// chu 105	で 0.25
/// chu 110	で 脱調
/// 従来のチャック： Close：0.22 kN、最大(10) ：0.40 kN
/// 新チャック	  ： STALL：0.15 kN、最大(+50)：0.25 kN	
/// 	
/// </summary>
/// <param name="ChuckTightenStep">締め付ける時の追加ステップ、0=原点に戻る、-1=OPEN</param>
/// <param name="ChuckAlifnFlg"> 1=キャリブレーション、2=レンズ厚み測定</param>
void actionChuck(void)
{
#if true
	//本チャン 約10mm隙間あり
	const int apploach = 2305;	//原点から測定開始まで進むステップ量
#else
	//テスト 圧力計を入れるため
	const int apploach = 1500;	//原点から測定開始まで進むステップ量
#endif
	const int irun = 25;		//電流が大きいほど鈍感
								//10:4126, 15:4160, 25:4193 
	const uint32_t ppm = 300;	//STALL測定の回転数 低すぎるとSTALL検出しない 
								// 300:4126 250:4128 
	const uint32_t TCOOLTHRS = 5000;
	const uint32_t SGT = 3;		//threhold 大きくすると鈍感に
								//0:すぐ検出して使えない、6：STALL検出しない、4：少し脱調してからSTALL検出
	enum
	{
		Chuck_Begin = PhaseBegin,
		Chuck_Aploach,
		Chuck_stall_search,
		Chuck_t_wait,
		Chuck_tighten,
		Chuck_home,
		Chuck_Error,
		Chuck_End,
	};

	switch (chuckPhase)
	{
	case Chuck_Begin:
		//ChuckTightenStep = -1 ならOpen
		if (ChuckTightenStep < 0) {
			//原点復帰起動
			ck_hp_phase = PhaseBegin;
			ChuckPhaseNext(Chuck_home);
			break;
		}
		//原点でないならエラー
		if (CK_OriginKnown != true) {
			fprintf(stdout, "Chuck Error Not ORIGIN\r\n");
			ChuckPhaseNext(Chuck_Error);
			break;
		}
		ChuckErrStatus = 0;
		//直前まで普通に移動
		ck_destination = apploach;
		ck_mv_phase = PhaseBegin;
		ChuckPhaseNext(Chuck_Aploach);
		break;

	case Chuck_Aploach:
		if (ck_mv_phase == PhaseExit) {
			//速度セット
			BaseIntervalSet((int)((double)ppm * 2.0 * StepMultiCK));
		//	BaseIntervalSet(ppm * StepMultiCK);
			//ストール検出の各種設定
			ck_motor_initial_IHOLD_IRUN_TCOOLTHRS_(30, irun, TCOOLTHRS, SGT);
			ChuckMotorStall = false; //STALL検出フラグをOFF
			//前進開始
			ChuckPhaseNext(Chuck_stall_search);
		}
		break;

	case Chuck_stall_search:
		ck_motor_forward();	//前進させる
		//STALLを検出したら…  ★ex 3576 付近でSTALL
		if (ChuckMotorStall) {
			fprintf(stdout, "CK STALL Position:%d\r\n", ck_position);
		//	if(){}
			//締め付け数が0なら原点復帰
			if (ChuckTightenStep == 0) {
				//キャリブレーションなら値をパラメータに設定
				if (ChuckAlifnFlg == 1) {
					SetValueData(AlgnChuck, (float)ck_position);

				}
				//厚み測定なら…
				else if (ChuckAlifnFlg == 2) {
					double zeroS = (double)ReadValueData(AlgnChuck); //パラメータ読み出し
					double thi = (zeroS - ck_position) / 161.3;
					fprintf(stdout, "LENS THICKNESS:%02f\r\n", thi);
				}
			//	ck_motor_initial_IHOLD_IRUN_TCOOLTHRS_(3, 30, TCOOLTHRS, 10); //通常電流に戻す
				//原点復帰起動
				ck_hp_phase = PhaseBegin;
				ChuckPhaseNext(Chuck_home);
			}
			//締め付け指定があれば
			else{
				BaseIntervalSet(ppm / 15 * StepMultiCK); //速度をめっちゃ遅く ppm / 20
				ck_motor_initial_IHOLD_IRUN_TCOOLTHRS_(30, 30, TCOOLTHRS, 10); //停止電流も最大にする
				ChuckPhaseNext(Chuck_t_wait); //少し待ってから締め付け
			}
		}
		//３秒以上STALL検出しなければエラー
		else if (ChuckPhaseTime > TIMEms(6000)) {
			fprintf(stdout, "Chuck Error Cant't STALL!!\r\n");
		//	ck_motor_initial_IHOLD_IRUN_TCOOLTHRS_(3, 30, TCOOLTHRS, 10); //通常電流に戻す
			//原点復帰起動
			ck_hp_phase = PhaseBegin;
			ChuckPhaseNext(Chuck_home);
		}
		break;

	case Chuck_t_wait:
		if (ChuckPhaseTime > TIMEms(500)) {
			ChuckPhaseNext(Chuck_tighten); //少し待ってから締め付け
		}
		break;

	case Chuck_tighten:
		ck_motor_forward();	//締め付け前進させる
		if (--ChuckTightenStep <= 0) {
			ChuckPhaseNext(Chuck_End);
		}
		break;

	case Chuck_home:
		//原点復帰したら
		if (ck_hp_phase == PhaseExit) {
			ChuckPhaseNext(Chuck_End);
		}
		break;

	case Chuck_Error:
		chuckPhase = PhaseExit;
		DebugPrint("<actionChuck ERROR!!>\n");
		break;

	case Chuck_End:
		chuckPhase = PhaseExit;
		BaseIntervalSet(ppm* StepMultiCK); //速度戻す
		DebugPrint("<actionChuck END>\n");
		break;

	default:	// PhaseIdle はここに来る
		break;
	};
}



/// <summary>
/// 砥石の自動キャリブレーション
/// ・平砥石の場合は1回だけ測定して終わり。Zは変化しない
/// ・頂点から上下別々に測定する
/// ・5点測定してXの変化が0.2未満なら平坦とみなして測定を中止する（ヤゲン砥石の場合。溝は適用しない）
/// ・前回のX値よりも0.8mm大きくならないように制限し、制限オーバーの場合は砥石無しとして測定を中止（面取り砥石、溝砥石対策）
/// ★カップ高さの差を補正する
/// ★上の方がX軸がかたいみたいで当たらないのにSTALLする SGTを-1から0にした
/// ・
/// </summary>
/// <param name="WheelSelect">砥石番号0-8 </param> 
/// <param name="StalTabelX, StalTabelZ">結果のテーブルをJobStoneAlignment()に渡す </param> 
void actionStoneAlignment(void)
{
	const int IHOLD = 1;		 
	const int IRUN = 6;			//電流が大きいほど鈍感 6 -> 4(敏感すぎ) -> 6 
	const uint32_t PPM = 500;	//回転数 低すぎるとSTALL検出しない 300->400->500
	const uint32_t TCOOLTHRS = 5000;
	const uint32_t SGT = 0;	// 大きくすると鈍感になる。 3:鈍感すぎ 2->1->0 -> -2 -> -3(敏感すぎ) -> -2 -> -1 -> 0
	const int ATT_CENTER = 19;
	const double Z_STEP = 0.2; //Z移動の刻み距離(mm)
	static int startXpos, startZpos, nextXpos;
	static double minX;		//溝、面取り用のX制限 ★頂点(min)より0.8mm大きかったら無駄なのでやめる）
	static int attCount;	//回数 UPは0～19、DOWNは1～20
	static bool up_down;	//true:UP false:DOWN
	static double sampleX[6];	//直近のn回のデータを記録する
	static int preStepX; //前回と今回の値の比較用
	static int curXalign;	//現在設定されているXアライメント - ジグ半径(step) 
	static int ONE_STEP_OVER;	//１回あたりのX差が大きすぎる行き過ぎ防止 ★空振り防止1★
	static int STEP_OVER;		//前回キャリブレーションと大きく違う時    ★空振り防止2★
	static int ATT_MAX;		// = 19;
	static int safetyIndex;	//面取り砥石専用ダウンカウンタ
	//----溝砥石: 粗い測定で山を探してから、そのまわりを細かく測る 2026-12-11----
	//  前の方法（今のZoffsetから上下に0.2mm刻み、2次式で近似）は、Zoffsetが数mmずれていると山が測定範囲の端にしか入らず、
	//  平らな胴や空振りの点まで近似に入って見当違いの値になっていた
	//  1) 粗い測定: 今のZoffset ±4.0mm を 0.5mm 刻み（17点）。山の片側の落ち込みが確かめられなければ、その側へ 0.5mm ずつ最大8点延長
	//  2) 細かい測定: 山の上の平らな所 ±1.0mm を 0.2mm 刻み
	//  3) 中心: 両側の斜面で X が「最小X + 0.3mm」になるZの真ん中（山の上が平らでもずれない）
	#define GRV_COARSE_N	17		//粗い測定の点数
	#define GRV_COARSE_STEP	0.5		//粗い測定の刻み(mm)
	#define GRV_EXT_MAX		8		//粗い測定の延長の最大点数
	#define GRV_FINE_STEP	0.2		//細かい測定の刻み(mm)
	#define GRV_FINE_MARGIN	1.0		//細かい測定: 平らな所の外側へ(mm)
	#define GRV_RISE_MIN	0.6		//山の両側で最小Xよりこれ以上大きい所が必要(mm)（溝の落差は約1.4mm）
	#define GRV_LEVEL		0.3		//中心を求める斜面の高さ: 最小X + これ(mm)
	#define GRV_BACK		1.3		//当たったあとに X を下げる量(mm)。ほかの砥石と同じ 1.0（前は 1.8）2026-12-11 -> 1.3にしたashida
	static int grvPhase;			//0:粗い測定 1:細かい測定
	static int grvIdx;				//測定の番号
	static int grvN;				//粗い測定の点数（延長を含む）
	static int grvExt;				//延長した点数
	static int grvFineN;			//細かい測定の点数
	static double grvC;				//粗い測定の中心(mm)
	static double grvFineStart;		//細かい測定の最初のZ(mm)
	static double grvNextZmm;		//次に測るZ(mm)
	static double grvZ[40], grvX[40];	//粗い測定（Zの小さい順）
	//誤検出（当たっていないのにSTALL）対策 2026-12-11:
	//  最初に当たった点と、それまでの最小Xより GRV_SUSPECT 以上小さい点は、同じZでもう一度当てて確かめる
	#define GRV_SUSPECT		0.1		//(mm)
	#define GRV_AGREE		0.15	//2回の差がこれ以内なら本物(mm)
	static double grvRefMin;		//それまでに当たった点の最小X(mm)
	static int grvRetry;			//0:通常 1:確かめ直し中
	static double grvSuspectX;		//確かめ直す前の値
	static double grvCoarseCenter;	//粗い測定の山の中心(mm)（細かい測定の結果と比べる）
	static double grvCoarseMin;		//粗い測定の最小X(mm)

	enum
	{
		SALG_BEGIN = PhaseBegin,
		SALG_INI_X_MOVE,	//B,X初期位置へ
		SALG_INI_Z_MOVE,	//Z初期位置へ
		SALG_XZ_WAIT,		//移動待ち
		SALG_APP_ZMOV,		//Z移動
		SALG_APP_ZPOS_W,	//Z移動待ち
		SALG_STALL_F,		//平用    STALL検出
		SALG_STALL_V,		//ヤゲン用STALL検出
		SALG_STALL_G,		//溝用    STALL検出
		SALG_STALL_S,		//面取り用STALL検出
		SALG_STALL_WAIT1,	//待ち1
		SALG_STALL_XBAK,	//X後退
		SALG_STALL_WAIT2,	//待ち21
		SALG_ERROR,
		SALG_END,
	};

	//状態遷移
	switch (stnAlgPhase) {

	//起動時
	case SALG_BEGIN:
		stnAlgStatus = 0;	//0:成功 それ以外:エラー（Job側で値を書き込まない）2026-12-11
		memset(StalTabelX, 0, sizeof(StalTabelX)); // Xバッファクリア
		memset(StalTabelZ, 0, sizeof(StalTabelZ)); // Zバッファクリア
		up_down = true;	//最初はUP
		startXpos = x_position - X_FEEDmm(0.0);	 //最初のX位置を記憶 
		startZpos = z_position;					 //最初のZ位置を記憶
		//現在のXキャリブレーション値 - ジグ半径(step) 空振り防止2で使う
		curXalign = X_FEEDmm(ReadValueData(Wheel1_Xoffset + WheelSelect)) - X_FEEDmm(ReadValueData(AlgnJigRad));
	//	fprintf(stdout, "curXalign:%0.2f,%d\r\n", ReadValueData(Wheel1_Xoffset + WheelSelect), curXalign);
		//頂点検出用の初期化
		minX = 100.0;

		//砥石によって初期値が違う
		//平の砥石なら
		if (WheelSelect == PlasticRough || WheelSelect == GlassRough || WheelSelect == FinishFlat || WheelSelect == PolishFlat) {
			ATT_MAX = 5;
			ONE_STEP_OVER = X_FEEDmm(0.8); //★空振り防止1★
			STEP_OVER = X_FEEDmm(2.0);     //★空振り防止2★
		}
		//ヤゲン砥石
		else if (WheelSelect == FinishBevel || WheelSelect == PolishBevel) {
			ONE_STEP_OVER = X_FEEDmm(0.8);	//★空振り防止1★
			STEP_OVER = X_FEEDmm(2.0);		//★空振り防止2★
			ATT_MAX = 19;

		}
		//溝の砥石なら
		else if (WheelSelect == Groove) {
			ONE_STEP_OVER = X_FEEDmm(1.8);	//★空振り防止1★ 溝は段差が大きいのでここだけ大きい
			STEP_OVER = X_FEEDmm(3.0);		//★空振り防止2★ ここまで進んで当たらなければ「当たらない」として次へ
			ATT_MAX = 19;
			grvPhase = 0;
			grvIdx = 0;
			grvN = 0;
			grvExt = 0;
			grvC = Z_FEEDstp(startZpos);	//粗い測定は 今のZoffset を中心に
			grvRefMin = GRV_MISS;
			grvRetry = 0;
			grvNextZmm = grvC - GRV_COARSE_STEP * (GRV_COARSE_N / 2);

		}
		//面取り砥石なら
		else if (WheelSelect == SafetyLower || WheelSelect == SafetyUpper) {
			ONE_STEP_OVER = X_FEEDmm(0.8);	//★空振り防止1★
			STEP_OVER = X_FEEDmm(2.0);		//★空振り防止2★
			ATT_MAX = 19 * 2 + 1;  //バッファの最後39
			safetyIndex = ATT_MAX; //バッファインデクス
			double offset = 1.5 + 0.75;
			//Zは                     Upper(裏面)               +  1.5mm + 0.75mm(ジグ先端厚み/2)下から始める
			startZpos = Z_FEEDmm(ReadValueData(Wheel9_Zoffset)) + Z_FEEDmm(offset); //最初のZ位置
		//	fprintf(stdout, "startZpos:%0.2f(mm)\r\n", X_FEEDstp(startZpos));
		}
		stnAlgPhase = SALG_INI_X_MOVE;
		break;

	//Xを先に初期位置へ移動
	case SALG_INI_X_MOVE:
		x_destination = startXpos;	//最初の位置 
		x_mv_phase = PhaseBegin;
		StnAlgPhaseNext(SALG_INI_Z_MOVE);
		break;

	//次にZを初期位置へ移動
	case SALG_INI_Z_MOVE:
		if (x_mv_phase == PhaseExit) {
			z_destination = startZpos;	//最初の位置 
			z_mv_phase = PhaseBegin;
			StnAlgPhaseNext(SALG_XZ_WAIT);
		}
		break;

	case SALG_XZ_WAIT:
		//Z軸の移動完了を待つ
		if (x_mv_phase == PhaseExit && z_mv_phase == PhaseExit) {
			attCount = 0;  //カウンタ=0 から
			//完了したらZ刻み移動
			StnAlgPhaseNext(SALG_APP_ZMOV);
		}
		//失敗だったら原点復帰へ
		if (false) { //（未実装）
			stnAlgStatus = 1;
			stnAlgStatus = SALG_ERROR;
		}
		break;

	//Z移動の刻み移動
	case SALG_APP_ZMOV:
		//溝: 測定の番号から Z を決める（一方向に進める）
		if (WheelSelect == Groove) {
			z_destination = Z_FEEDmm(grvNextZmm);
		}
		//カウンタアップして規定数実行すると終わり
		//UP
		else if (up_down) {
			if (attCount == 0) {
				z_destination = z_position; //カウンタ=0の時はZ移動なし
			}
			else {
				z_destination = z_position - Z_FEEDmm(Z_STEP); //Z移動 アップ
			}
		}
		//DOWN
		else {
			z_destination = z_position + Z_FEEDmm(Z_STEP); //Z移動 ダウン
		}
		z_mv_phase = PhaseBegin;
		StnAlgPhaseNext(SALG_APP_ZPOS_W);
		break;

	//Z移動待ち
	case SALG_APP_ZPOS_W:
		if (z_mv_phase == PhaseExit) {
			//STALLの速度セット
			BaseIntervalSet((int)((double)PPM * StepMultiX));
			//ストール検出の各種設定
			x_motor_initial_IHOLD_IRUN_TCOOLTHRS_(IHOLD, IRUN, TCOOLTHRS, SGT);
			XisMotorStall = false; //STALL検出フラグをOFF
			//---STALL開始 ----------------//
			//平の砥石なら
			if (WheelSelect == PlasticRough || WheelSelect == GlassRough || WheelSelect == FinishFlat || WheelSelect == PolishFlat) {
					StnAlgPhaseNext(SALG_STALL_F);
			}
			//ヤゲン砥石なら
			else if (WheelSelect == FinishBevel || WheelSelect == PolishBevel) {
				StnAlgPhaseNext(SALG_STALL_V);
			}
			//溝の砥石なら
			else if (WheelSelect == Groove) {
				StnAlgPhaseNext(SALG_STALL_G);
			}
			//面取り砥石なら
			else if (WheelSelect == SafetyLower || WheelSelect == SafetyUpper) {
				StnAlgPhaseNext(SALG_STALL_S);
			}
			//fprintf(stdout, "Count[%d]\r\n", attCount);
		}
		break;

	//***STALL検出中… *************************
#pragma region 平砥石
	//平砥石 （5点）
	case SALG_STALL_F:
		//X前進
		x_motor_forward();
		//現在のXキャリブレーション値を大きく上回ったときはエラーに
		if (x_position > curXalign + STEP_OVER) {
			fprintf(stdout, "X Over_1![%0.2f]\r\n", X_FEEDstp(x_position));
			StnAlgPhaseNext(SALG_ERROR); //Error
			break;
		}
		//☆----- STALLを検出した-------☆
		if (XisMotorStall) {
			preStepX = x_position; //STALL検出したときのX_Step
			//結果テーブルの頭から5個、データ格納
			StalTabelX[attCount] = X_FEEDstp(x_position);
			StalTabelZ[attCount] = Z_FEEDstp(z_position);
			//★次は今より 1.0mm 後退する
			nextXpos = x_position - X_FEEDmm(1.0); //次回 = 今回 - 1.0mm

			//===終了条件======================================
			//回数が規定になったら終わり…
			if (++attCount >= ATT_MAX) {
				StnAlgPhaseNext(SALG_END);
				break;
			}
			//X後退のために電流を戻して…
			x_motor_initial_SmallCurrent(MotDefCurX);
			StnAlgPhaseNext(SALG_STALL_WAIT1); //wait
		}
		//***砥石が無いなどの原因で行き過ぎ対策****
		//前回より今回の方がXXstep大きい場合は行き過ぎ判定
		if (attCount > 1 && x_position - preStepX > ONE_STEP_OVER) {
			fprintf(stdout, "Step Over!![%d %d]\r\n", x_position, preStepX);
			//UP中ならDOWNへ
			if (up_down) {
				up_down = false; //DOWN
				StnAlgPhaseNext(SALG_INI_X_MOVE); //X,Z初期位置へ 
				break;
			}
			//DOWN中なら終わり
			else {
				StnAlgPhaseNext(SALG_END);
				break;
			}
		}
		break;
#pragma endregion

#pragma region 溝砥石 Groobe
	//溝砥石
	case SALG_STALL_G:
		x_motor_forward();	//前進
		{
			bool hit  = XisMotorStall;									//当たった
			bool miss = (!hit && x_position > curXalign + STEP_OVER);	//ここまで進んで当たらない（砥石が無い所）
			if (!hit && !miss) break;
			double zv = Z_FEEDstp(z_position);
			double xv = hit ? X_FEEDstp(x_position) : GRV_MISS;
			//---誤検出の確かめ直し---
			if (grvRetry == 0 && hit && (grvRefMin >= GRV_MISS || xv < grvRefMin - GRV_SUSPECT)) {
				//それまでより急に小さい → 同じZでもう一度当てる（Zは動かさない）
				fprintf(stdout, "G%c[%2d] Z:%0.2f X:%0.2f suspect (min %0.2f) -> retry\r\n", grvPhase ? 'F' : 'C', grvIdx, zv, xv, grvRefMin);
				grvRetry = 1;
				grvSuspectX = xv;
				nextXpos = x_position - X_FEEDmm(GRV_BACK);
				x_motor_initial_SmallCurrent(MotDefCurX);
				StnAlgPhaseNext(SALG_STALL_WAIT1);
				break;
			}
			if (grvRetry == 1) {
				grvRetry = 0;
				//2回がほぼ同じなら本物。違ったら1回目は誤検出なので、大きい方（あとの値など）を使う
				if (!(hit && fabs(xv - grvSuspectX) <= GRV_AGREE)) {
					fprintf(stdout, "  retry X:%s -> first value %0.2f was a false stall\r\n", hit ? "hit" : "no contact", grvSuspectX);
					if (hit && xv < grvSuspectX) xv = grvSuspectX;	//あとの値も小さければ大きい方
				}
			}
			if (hit && xv < grvRefMin) grvRefMin = xv;
			if (hit) fprintf(stdout, "G%c[%2d] Z:%0.2f X:%0.2f\r\n", grvPhase ? 'F' : 'C', grvIdx, zv, xv);
			else     fprintf(stdout, "G%c[%2d] Z:%0.2f X:----(no contact)\r\n", grvPhase ? 'F' : 'C', grvIdx, zv);
			//次に Z を動かす前の X: 当たったら GRV_BACK 後退、当たらなければ最初の位置まで戻す
			nextXpos = hit ? x_position - X_FEEDmm(GRV_BACK) : startXpos;
			++grvIdx;

			//===== 1) 粗い測定 =====
			if (grvPhase == 0) {
				if (grvN < 40) grvN = GrooveInsertSorted(grvZ, grvX, grvN, zv, xv);
				if (grvIdx < GRV_COARSE_N) {
					grvNextZmm = grvC - GRV_COARSE_STEP * (GRV_COARSE_N / 2) + GRV_COARSE_STEP * grvIdx;
				}
				else {
					double zLo = 0.0, zHi = 0.0, xm = 0.0;
					int r = GrooveCoarsePick(grvZ, grvX, grvN, GRV_RISE_MIN, &zLo, &zHi, &xm);
					if (r == 0) {
						//山が見つかった → 細かい測定へ
						fprintf(stdout, "Groove coarse: ridge Z:%0.2f-%0.2f minX:%0.2f\r\n", zLo, zHi, xm);
						grvPhase = 1;
						grvIdx = 0;
						grvCoarseCenter = (zLo + zHi) / 2.0;
						grvCoarseMin = xm;
						grvFineStart = zLo - GRV_FINE_MARGIN;
						grvFineN = (int)((zHi - zLo + 2.0 * GRV_FINE_MARGIN) / GRV_FINE_STEP + 0.5) + 1;
						if (grvFineN > 40) grvFineN = 40;
						grvNextZmm = grvFineStart;
						nextXpos = startXpos;	//Zを大きく動かすので最初の位置まで戻す
						memset(StalTabelX, 0, sizeof(StalTabelX));
						memset(StalTabelZ, 0, sizeof(StalTabelZ));
					}
					else if ((r == -2 || r == -3) && grvExt < GRV_EXT_MAX && grvN < 40) {
						//山の片側が範囲の外 → その側へ延長
						++grvExt;
						if (r == -2) {
							grvNextZmm = grvZ[0] - GRV_COARSE_STEP;			//Zの小さい側へ
							nextXpos = startXpos;							//反対側へ戻るので最初の位置まで戻す
						}
						else {
							grvNextZmm = grvZ[grvN - 1] + GRV_COARSE_STEP;	//Zの大きい側へ
						}
						fprintf(stdout, "Groove coarse: extend to Z:%0.2f\r\n", grvNextZmm);
					}
					else {
						fprintf(stdout, (r == -1) ? "Groove: no contact in Z range!!\r\n"
						                          : "Groove: ridge not found in Z range (%d)!!\r\n", r);
						stnAlgStatus = 2;
						StnAlgPhaseNext(SALG_ERROR);
						break;
					}
				}
			}
			//===== 2) 細かい測定 =====
			else {
				StalTabelZ[grvIdx - 1] = zv;	//Zの小さい順に入る。Job.c でログに出す
				StalTabelX[grvIdx - 1] = xv;
				if (grvIdx < grvFineN) {
					grvNextZmm = grvFineStart + GRV_FINE_STEP * grvIdx;
				}
				else {
					//3) 中心を求めて終わり（値の書き込みは Job.c）
					double zc = 0.0, xm = 0.0;
					int q = GrooveFineCenter(StalTabelZ, StalTabelX, grvFineN, GRV_LEVEL, &zc, &xm);
					if (q != 0) {
						fprintf(stdout, "Groove: ridge slope not found in fine range (%d)!!\r\n", q);
						stnAlgStatus = 3;
						StnAlgPhaseNext(SALG_ERROR);
						break;
					}
					//粗い測定と細かい測定が合わない → 誤検出が混ざった可能性があるのでエラー（見当違いの値を書かない）
					if (fabs(zc - grvCoarseCenter) > 0.5 || fabs(xm - grvCoarseMin) > 0.3) {
						fprintf(stdout, "Groove: coarse/fine mismatch (Z %0.2f/%0.2f, X %0.2f/%0.2f)!!\r\n", grvCoarseCenter, zc, grvCoarseMin, xm);
						stnAlgStatus = 4;
						StnAlgPhaseNext(SALG_ERROR);
						break;
					}
					GrooveRidgeZ = zc;
					GrooveRidgeX = xm;
					GrooveFineN = grvFineN;
					fprintf(stdout, "Groove fine: ridge center Z:%0.3f minX:%0.3f\r\n", zc, xm);
					StnAlgPhaseNext(SALG_END);
					break;
				}
			}
			//電流を戻して次の測定へ
			x_motor_initial_SmallCurrent(MotDefCurX);
			StnAlgPhaseNext(SALG_STALL_WAIT1); //wait
		}
		break;
#pragma endregion

#pragma region 面取り砥石
	///仕様:一度のキャリブレーションでUper/Lowerの両方をやってしまう
	///		面取り砥石Opper（裏面用）の少し下から開始して上に検索していく。一方通行
	///		頂点(X最小値）を通り過ぎたと確認したら適当にやめる
	///		砥石の形状から、Uper/Lowerの位置を計算してキャリブレーション値に書き込む
	///		面取り砥石の上下には砥石が無いことも想定する
	//面取り砥石
	case SALG_STALL_S:
		x_motor_forward();	//前進
		//現在のXキャリブレーション値を大きく超えたときはエラーにせずに次の検査へ ★砥石が無いときの対策になる★
		if (x_position > curXalign + STEP_OVER) { // over 2.0mm
			fprintf(stdout, "X Over_0\r\n");
			//★次は今より 1.0mm - STEP_OVER 後退する
			nextXpos = x_position - X_FEEDmm(1.0) - STEP_OVER; //次回
			//電流を戻して次の検査…
			x_motor_initial_SmallCurrent(MotDefCurX);
			StnAlgPhaseNext(SALG_STALL_WAIT1); //wait
			break;
		}
		//☆----- STALLを検出した-------☆
		if (XisMotorStall) {
			////当たらないでSTALL検出したときの対策 これはダメ
			//if (x_position < curXalign + STEP_OVER) { // under 2.0mm
			//	fprintf(stdout, "X Under_0\r\n");
			//	//★次は今と同じだけ後退する
			//	nextXpos = x_position; //次回
			//	//電流を戻して次の検査…
			//	x_motor_initial_SmallCurrent(MotDefCurX);
			//	StnAlgPhaseNext(SALG_STALL_WAIT1); //wait
			//	break;
			//}
			preStepX = x_position; //STALL検出したときのX_Step
			//下からUP方向のみです safetyIndex
			StalTabelX[safetyIndex] = X_FEEDstp(x_position);
			StalTabelZ[safetyIndex] = Z_FEEDstp(z_position);
			fprintf(stdout, ">>%0.2f\r\n", StalTabelX[safetyIndex]);
			//★次は今より 1.0mm 後退する
			nextXpos = x_position - X_FEEDmm(1.0); //次回 = 今回 - 1.0mm

			//頂点を探る
			if (++attCount > 1 && minX > X_FEEDstp(x_position)) minX = X_FEEDstp(x_position);
			//====片側の終了条件======================================
			//回数が最大、または頂点(min)より1.2mm大きいなら頂点は検出したので次へ…
			if (attCount > 4 && --safetyIndex < 0 || X_FEEDstp(x_position) - minX > 1.2) {
				if (safetyIndex < 0) fprintf(stdout, "Buffer End\r\n");
			//	if (X_FEEDstp(x_position) - minX > 0.8) fprintf(stdout, "Stone Top found! [%0.2f]\r\n", X_FEEDstp(x_position), minX);
				StnAlgPhaseNext(SALG_END);
				break;
			}
			//=======================================================
			//電流を戻して…
			x_motor_initial_SmallCurrent(MotDefCurX);
			StnAlgPhaseNext(SALG_STALL_WAIT1); //wait
		}
		////***砥石が無いなどの原因で行き過ぎ対策****
		////前回より今回の方がXXstep大きい場合は行き過ぎ判定
		//if (attCount > 1 && x_position - preStepX > ONE_STEP_OVER) {
		//	fprintf(stdout, "Step Over!![%d %d]\r\n", x_position, preStepX);
		//	//UP中ならDOWNへ
		//	if (up_down) {
		//		up_down = false; //DOWN
		//		StnAlgPhaseNext(SALG_INI_X_MOVE); //X,Z初期位置へ 
		//		break;
		//	}
		//	//DOWN中なら終わり
		//	else {
		//		StnAlgPhaseNext(SALG_END);
		//		break;
		//	}
		//}
		break;
#pragma endregion

#pragma region ヤゲン砥石
	//ヤゲン砥石のSTALL検出
	case SALG_STALL_V:
		x_motor_forward();	//前進
		//現在のXキャリブレーション値を大きく上回ったときはエラーに
		if (x_position > curXalign + STEP_OVER) {
			fprintf(stdout, "X Over_1![%0.2f]\r\n", X_FEEDstp(x_position));
			StnAlgPhaseNext(SALG_ERROR); //Error
			break;
		}
		//☆----- STALLを検出した-------☆
		if (XisMotorStall) {
			preStepX = x_position; //STALL検出したときのX_Step
			//中心からUPなら
			if (up_down) {
				StalTabelX[ATT_CENTER - attCount + 0] = X_FEEDstp(x_position);
				StalTabelZ[ATT_CENTER - attCount + 0] = Z_FEEDstp(z_position);
			}
			//中心からDOWNなら
			else {
				StalTabelX[ATT_CENTER + attCount + 1] = X_FEEDstp(x_position);;
				StalTabelZ[ATT_CENTER + attCount + 1] = Z_FEEDstp(z_position);
			}
			//fprintf(stdout, "%d,%0.2f,%0.2f\r\n", attCount, X_FEEDstp(x_position), Z_FEEDstp(z_position));
			//★次は今より 1.0mm 後退する
			nextXpos = x_position - X_FEEDmm(1.0); //次回 = 今回 - 1.0mm

			//直近の6データを記録して max,minを求める
			sampleX[(attCount + 1) % 6] = X_FEEDstp(x_position);
			double max = 0.0, min = 100.0;
			for(int i = 0; i < 6; ++i) {
				if (sampleX[i] > max) max = sampleX[i];
				if (sampleX[i] < min) min = sampleX[i];
			}
			//====片側の終了条件======================================
			//回数が最大、または変化が0.2mm以下ならば次へ…
			if (++attCount > ATT_MAX || (attCount > 10 && (max - min) <= 0.2)) {
				if ( (max - min) <= 0.2) fprintf(stdout, "Stone Flat![%0.2f, %0.2f]\r\n", max, min);
				//UPならDOWNへ移行
				if (up_down) {
					up_down = false; //DOWN
					StnAlgPhaseNext(SALG_INI_X_MOVE); //X,Z初期位置へ
				}
				//DOWNなら終了
				else {
					StnAlgPhaseNext(SALG_END);
				}
				break;
			}
			//=======================================================
			//電流戻して…
			x_motor_initial_SmallCurrent(MotDefCurX);
			StnAlgPhaseNext(SALG_STALL_WAIT1); //wait
		}

		//***砥石が無いなどの原因で行き過ぎ対策****
		//前回より今回の方がXXstep大きい場合は行き過ぎ判定
		if (attCount > 1 && x_position - preStepX > ONE_STEP_OVER) {
			fprintf(stdout, "Step Over!![%d %d]\r\n", x_position, preStepX);
			//UP中ならDOWNへ
			if (up_down) {
				up_down = false; //DOWN
				StnAlgPhaseNext(SALG_INI_X_MOVE); //X,Z初期位置へ 
				break;
			}
			//DOWN中なら終わり
			else {
				StnAlgPhaseNext(SALG_END);
				break;
			}
		}
		break;
#pragma endregion

	//*******************************************//
	//ちょっと待ち
	case SALG_STALL_WAIT1:
		if (StnAlgPhaseTime >= TIMEms(50)) {
			x_destination = nextXpos; //次の位置へX軸を後退
			x_mv_phase = PhaseBegin;
			StnAlgPhaseNext(SALG_STALL_XBAK); //X後退
		}
		break;

	//X軸後退待ち…
	case SALG_STALL_XBAK:
		//後退が終わったら…
		if (x_mv_phase == PhaseExit) {
			//待ちへ
			StnAlgPhaseNext(SALG_STALL_WAIT2);
		}
		break;

		//ちょっと待ち
	case SALG_STALL_WAIT2:
		if (StnAlgPhaseTime >= TIMEms(150)) {
			//Z移動の刻み
			StnAlgPhaseNext(SALG_APP_ZMOV);
		}
		break;

	case SALG_ERROR:
		if (stnAlgStatus == 0) stnAlgStatus = 1;	//エラー（Job側で値を書き込まない）
		StnAlgPhaseNext(SALG_END);
		fprintf(stdout, "Stone Algnment Error!!\r\n");
		break;

		//終了（エラーでもここを通る）
	case SALG_END:
		StnAlgPhaseNext(PhaseExit);
		//エラーメッセージはJobタスクがする
		break; // → *** Job ***に戻る

	default:	// PhaseExit(-) はここに来る
		break;
	}
}

/// <summary>
/// 砥石のキャリブレーションをチェック 
/// </summary>
/// <param name="WheelSelect">砥石番号0-8 </param>
/// <param name="StoneCalibCheckLens">レンズでチェック</param>
void actionStoneAlignmentCheck(void)
{
	static double x_step, z_step, b_step;
	static int stoneN; // 砥石 0 - 8
	const double jigThickness = 0.75; // 1.5mm / 2
	static double zoffset;

	enum
	{
		SAC_Begin = PhaseBegin,
		SAC_STN_SELECT,
		SAC_BZ_WAIT,
		SAC_X_WAIT,
		SAC_JOGS_WAIT,
		SAC_X_BACK_WAIT,
		SAC_Error,
		SAC_End
	};

	//状態遷移
	switch (stnAlgChkPhase)
	{
	case SAC_Begin:
		stoneN = WheelSelect;
		StnAlgChkPhaseNext(SAC_STN_SELECT);
		break;

		//砥石の位置を設定
	case SAC_STN_SELECT:
		////実装していない砥石はパス
		//     if (stoneN == GlassRough) stoneN = FinishBevel;
		//else if (stoneN == PolishBevel) stoneN = Groove;
		//else if (stoneN == PolishFlat) stoneN = Groove;
	
		//砥石のZ位置をGet
		z_step = Z_FEEDmm(ReadValueData(Wheel1_Zoffset + stoneN));

		//通常のカップを使うなら…
		if (StoneCalibCheckLens) {  // "L"
			//カップの高さ差分をプラス これはキャリブレーション時に補正されているので不要
			//z_step = z_step + Z_FEEDmm(DIFF_SUCTIONCUP);
			//面取り砥石 Lower(表)の時
			if (stoneN == SafetyLower) {
				z_step += Z_FEEDmm(TraceTestDown); //事前に測定した試料のおもて面高さをプラス
			}
			//面取り砥石 Upper(裏)の時
			else if (stoneN == SafetyUpper) {
				z_step += Z_FEEDmm(TraceTestUp); //事前に測定した試料のうら面高さをプラス
			}
			//それ以外の砥石は厚みの???を狙う
			else {
			//	zoffset = (TraceTestUp - TraceTestDown) / 2.0 + TraceTestDown; //厚みの中心
				zoffset = TraceTestDown;	//おもて面			
			//	zoffset = TraceTestUp;		//うら面			
				z_step += Z_FEEDmm(zoffset);
				fprintf(stdout, "zoffset:%0.2f\n", zoffset);
			}
		}
		//ジグを使うなら…（0.4mm高い）
		else {
			//カップ高さ補正
			z_step = z_step + Z_FEEDmm(DIFF_SUCTIONCUP); //プラスだよ!
			//ジグの中心を当てるため、ヤゲンと溝と面取り砥石はジグ厚みをプラスする
			if (stoneN == FinishBevel || stoneN == PolishBevel || stoneN == Groove || stoneN == SafetyLower || stoneN == SafetyUpper) {
				double z_off = ReadValueData(AlgnJigThic) / 2.0; //ジグの厚み半分(1.25mm)
				z_step = z_step + Z_FEEDmm(z_off); //補正
			}
			//ジグを使う場合で、
			else {
			//	b_destination = b_destination; //B軸はそのまま
				//かつ、面取り砥石は表と裏でジグの先端の厚みを調整
				if (stoneN == SafetyLower) {
					//Lower(表)の時
					z_step -= Z_FEEDmm(jigThickness);
				}
				else if (stoneN == SafetyUpper) {
					//Upper(裏)の時
					z_step += Z_FEEDmm(jigThickness);
				}
			}
		}

		//Z軸を前進、B軸を反転
	//	fprintf(stdout, "z_destination:%0.2f\n", Z_FEEDstp(z_step));
		z_destination = z_step;
		z_mv_phase = PhaseBegin;
		b_destination = (B_LAP_COUNT / 2 + (int)ReadValueData(OriginBis) * StepMultiB); //B軸 1/2回転する
		b_mv_phase = PhaseBegin;
		StnAlgChkPhaseNext(SAC_BZ_WAIT);
		break;

		//B反転, Z前進待ち
	case SAC_BZ_WAIT:
		if (z_mv_phase == PhaseExit && b_mv_phase == PhaseExit) {
			//X軸の位置を求める
			x_step = X_FEEDmm(ReadValueData(Wheel1_Xoffset + stoneN));	//砥石のX位置
			//ジグを使うなら（レンズを使わない）
			if (!StoneCalibCheckLens) {
				x_step = x_step - X_FEEDmm(ReadValueData(AlgnJigRad));	//ジグの半径をマイナス
			}
			//レンズを使う
			else {
				x_step = x_step - X_FEEDmm(TraceTestRR); //レンズの半径をマイナス
			}
			x_step = x_step - X_FEEDmm(0.5);	//当たらないように ??mmmマイナス
			//X軸を前進
			x_destination = x_step;
			x_mv_phase = PhaseBegin;
			StnAlgChkPhaseNext(SAC_X_WAIT);
		}
		break;

		//X前進待ち
	case SAC_X_WAIT:
		if (x_mv_phase == PhaseExit) {
			StnAlgChkPhaseNext(SAC_JOGS_WAIT);
			//デバッグ表示
			switch (stoneN) {
			case PlasticRough:
				fprintf(stdout, ">>> Plastic Rough\n");
				break;
			case GlassRough:
				fprintf(stdout, ">>> Glass Rough\n");
				break;
			case FinishBevel:
				fprintf(stdout, ">>> Finish Bevel\n");
				break;
			case FinishFlat:
				fprintf(stdout, ">>> Finish Flat\n");
				break;
			case PolishBevel:
				fprintf(stdout, ">>> Polish Bevel\n");
				break;
			case PolishFlat:
				fprintf(stdout, ">>> Polish Flat\n");
				break;
			case Groove:
				fprintf(stdout, ">>> Groove\n");
				break;
			case SafetyLower:
				fprintf(stdout, ">>> Safety Lower(Front)\n");
				break;
			case SafetyUpper:
				fprintf(stdout, ">>> Safety Upper(Rear)\n");
				break;
			}
		}
		break;

		//JOGスイッチ待ち
	case SAC_JOGS_WAIT:
		//JOGスイッチが押されたらX退避へ
		if (digital_read(GPIO_JOG_S)) {
			x_destination = X_FEEDmm(ReadValueData(StandbyXis));
			x_mv_phase = PhaseBegin;
			StnAlgChkPhaseNext(SAC_X_BACK_WAIT);
		}
		break;

		//X退避待ち
	case SAC_X_BACK_WAIT:
		if (x_mv_phase == PhaseExit) {
			StnAlgChkPhaseNext(SAC_End); //終わり

			////最後までいったら終わり
			//if (++stoneN > 8) {
			//	StnAlgChkPhaseNext(SAC_End);
			//}
			////次の砥石へ
			//else {
			//	StnAlgChkPhaseNext(SAC_STN_SELECT);
			//}
		}
		break;

	case SAC_Error:
		StnAlgChkPhaseNext(SAC_End);
		fprintf(stdout, "Stone Algnment Check Error!!\r\n");
		break;

		//終了（エラーでもここを通る）
	case SAC_End:
		StnAlgChkPhaseNext(PhaseExit);
		break; //*** Job ***に戻る

	default:	// PhaseExit(-) はここに来る
		break;
	}

}

/// <summary>
/// 厚み測定
/// </summary>
/// <param name="TraceData">トレースデータ(um)</param>
void actionThickness(void)
{
	enum
	{
		THI_Begin = PhaseBegin,
		THI_B_MoveWait,
		THI_T_MoveWait,
		THI_LockWait,
		THI_X_MoveWait,
		THI_ZU_MoveWait,
		THI_Pause1,
		THI_T_Adjust,
		THI_DataRead,
		THI_TraceUpDn,
		THI_TraceDummy,
		THI_TraceX,
		THI_Pause2,
		THI_T_Free,
//		THI_T_Restor,
		THI_ZD_MoveWait,
		THI_TraceDone,
		THI_UnLockWait,
		THI_T_OriginWait,
		THI_XZB_OriginWait,
		//	THI_Error,
		THI_End
	};

	static int time;
	int16_t encR, encL;
	const int T_ORIGIN = 0;
	const int L_LOCK = 380;
	const int L_UNLOCK = 0;
	static int T_VERTICAL;
#ifndef NEW_B_GEAR_RATIO
	const int B_VERTICAL = FULL_DATA_LEN;
	const int B_ROUND = (FULL_DATA_LEN * 4); //4800*4=19200
#else
	//                               4800 / 2    
	const int B_VERTICAL = (FULL_DATA_LEN / 2 + (int)ReadValueData(OriginBis) * StepMultiB); //初期位置含む 20271117
	const int B_ROUND =    (FULL_DATA_LEN * 2); //初期位置含む 20261119

#endif
	const int B_ORIGIN = 0;
	const int16_t ENCL_BASE = 200;
	static int loopCount;
	static int bStep, bStepItv;
	static int xStep, zStep;
	const int ppsBase = 3200; // 3500->3200 20261104
	/// 2600=11.6s, 3200=9.1s, 3900=B軸脱調  3200で xStep/3 にしたら6.1s
	static int z_pos_, encL_;
	static int trace_point;
	static int bInterval, xInterval, zInterval;
	static bool thickMode;
	const int B_MOTR_A = 28;	//B軸電流
	const int X_MOTR_A = 8;		//X軸電流
	const int Z_MOTR_A = 20;	//Z軸電流 12->14->20 脱調するので大きくした 20261104
	//アームのガタを補正
	const double stepT_by_encR =0.73;	// T軸ステップ / EncR  (1.0 / 1.37)
	static int16_t encR_1, encR_2;
	int tPosOffset;

	//状態遷移
	switch (thickPhase)
	{
		//起動時 BとTを動かす
	case THI_Begin:
		ThickErrStatus = 0;	//エラーなし
		BaseIntervalSet(ppsBase); //速度設定
		//B軸を直角にする
		b_destination = B_VERTICAL;
	//	b_destination = b_position; //20261120
		b_mv_phase = PhaseBegin;
		ThickPhaseNext(THI_B_MoveWait);
		break;

		//B軸の準備完了	
	case THI_B_MoveWait:
		if (b_mv_phase == PhaseExit) {
			fprintf(stdout, "\t<<<===Thickness B[%d]===>>>\n", b_position); 
			//T軸が直角になるアライメントを取得
			// ★ロックできる位置は固定なのでこれは固定でいいかもしれない★
			T_VERTICAL = (int)ReadValueData(AlgnTis);
			//T軸を直角
			t_destination = T_VERTICAL;
			t_mv_phase = PhaseBegin;
			ThickPhaseNext(THI_T_MoveWait);
		}
		break;

	case THI_T_MoveWait:
		if (t_mv_phase == PhaseExit) {
#if false
			//ロックする
			l_destination = L_LOCK;
			l_mv_phase = PhaseBegin;
			ThickPhaseNext(THI_LockWait);
#else
			//ロックしたつもり
			l_mv_phase = PhaseExit;
			ThickPhaseNext(THI_LockWait);
		//	IntrFlg = false;	//for Debug  //20261120
#endif
		}
		break;

	case THI_LockWait:
		//ロックが完了したら…
		if (l_mv_phase == PhaseExit) {
			//	IntrFlg = false;	//for Debug
			//トレースXアライメントをGet
			int xs0 = ReadValueData(AlgnTrcXp); // Xs0
			// (ジグ半径) - (ターゲットの12時位置)  測定子とターゲットの12時の位置が一致するように
			int drum = (int)(ReadValueData(AlgnJigRad)) * 1000 - TraceData[0]; // ⊿R(um)
			// 上記 + ふちマージン um
			drum = drum + (int)(ReadValueData(ThicMargin));//測定マージン(um)
			// これをステップ換算
			int drstep = X_FEEDum(drum);
			int xs1 = xs0 - drstep;
		//	fprintf(stdout, "x_position:%d, AlgnTrcXp:%d, drstep:%d, xs1:%d Edge Margin:%d\r\n", x_position, xs0, drstep, xs1, ThicknessLensEdgeMargin);
			//X軸を移動
			x_destination = xs1;
			x_mv_phase = PhaseBegin;
			ThickPhaseNext(THI_X_MoveWait);
		}
		break;

		//X軸移動完了まち
	case THI_X_MoveWait:
		if (x_mv_phase == PhaseExit) {
			//IntrFlg = false;	//for Debug
			zStep = 0;
			BaseIntervalSet(ppsBase / 3); //最初は遅く
			//ここへ引っ越し 20260829A
		//	b_motor_initial_SmallCurrent(B_MOTR_A);	//B軸の消音モード
			x_motor_initial_SmallCurrent(X_MOTR_A);	//X軸の消音モード
			z_motor_initial_SmallCurrent(Z_MOTR_A);	//Z軸の消音モード
			encR_1 = enc_getval(ENC_R); //encRを記録
			ThickPhaseNext(THI_ZU_MoveWait);
		}
		break;

		//Z軸を上に移動してLエンコーダが反応するまで待つ
	case THI_ZU_MoveWait:
		BaseIntervalControl(ppsBase, 1600); //徐々に速度戻す ★Zが脱調するので400->800
		z_motor_backward();
		encL = enc_getval(ENC_L); //エンコーダLを読む
		//エンコーダLがベースまで動いたら…
		if (encL > ENCL_BASE) {
			thickMode = false;	//上面測定           80      100
#if true
			encR_2 = enc_getval(ENC_R);	//そんときのencRを記録 20261106
			//アームが動いた分を補正する 20261106
			tPosOffset = (encR_2 - encR_1) * stepT_by_encR;
			t_destination = t_position + tPosOffset;
			fprintf(stdout, "< UP > encR dif:%d tPosOffset:%d\n", encR_2 - encR_1, tPosOffset); // = -34くらいだった
#else
			t_destination = t_destination;
#endif
			ThickPhaseNext(THI_Pause1);
		}
		//Zが原点付近にきたらエラー!!!
		if (z_position < zPosMin + 400) {
			sprintf(message, "Z Travel OVER!\r\n"); Cmd_puts(message);
			ThickErrStatus = 3;	//エラー番号
			ThickPhaseNext(THI_TraceDone);
		}
		break;

		//休憩1
	case THI_Pause1:
		if (ThickPhaseTime > TIMEms(200)) {
			//各種カウンタ初期化
			trace_point = 0;
			xStep = 0;
			bStep = 0;
			loopCount = 0;
			BaseIntervalSet(ppsBase / 3); //最初は遅く
			time = common_timer; //時間計測…
			t_mv_phase = PhaseBegin;
			ThickPhaseNext(THI_T_Adjust);
			//	fprintf(stdout, "Angle,encR,encL,zPos\r\n");
		}
		break;

		//アーム補正待ち 20261106
	case THI_T_Adjust:
		if (t_mv_phase == PhaseExit) {
			ThickPhaseNext(THI_DataRead); //測定開始
		}
		break;

		//_/_/_/全1200ステップのトレースデータ(X)を読む_/_/_/_/_//_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/
	case THI_DataRead:
		int um1, um2;
		int umDiff;
		float zPos_mm;
		float zeroP_mm;
		//１個前のデータとの差分を求める
		if (trace_point == 0) {
			umDiff = 0; //初回は差分=0
		}
		else {
			umDiff = TraceData[trace_point] - TraceData[trace_point - 1];
		}
		if (thickMode == false) {
			//上面(後)測定
			zPos_mm = Z_FEEDstp(z_position) + L_FEEDstp(enc_getval(ENC_L)); //エンコーダ補正 @@@
			//アライメントで補正 (mm)
			zPos_mm =  zPos_mm - ReadValueData(AlgnThiZup);
			ThickDataUp[trace_point] = (int)(zPos_mm * 1000.0);
			//if(trace_point % 100 == 0) fprintf(stdout, "%0.2f,%0.2f,%0.2f,%0.2f\r\n", ReadValueData(AlgnThiZup), Z_FEEDstp(z_position), L_FEEDstp(enc_getval(ENC_L)), zPos_mm);
		}
		else {
			//下面(前)測定
			zPos_mm = Z_FEEDstp(z_position) + L_FEEDstp(enc_getval(ENC_L)); //エンコーダ補正 @@@
			//アライメントで補正
			zPos_mm =  zPos_mm - ReadValueData(AlgnThiZdn);		// D=B+C-A
			ThickDataDn[trace_point] = (int)(zPos_mm * 1000.0);	//                                  A                       B                       C                    D                                   
			//if (trace_point % 100 == 0) fprintf(stdout, "%0.2f,%0.2f,%0.2f,%0.2f\r\n", ReadValueData(AlgnThiZdn), Z_FEEDstp(z_position), L_FEEDstp(enc_getval(ENC_L)), zPos_mm);
		}
		++trace_point;

		//for Debug
		//xStep = X_FEEDum(umDiff);	//ステップに変換
		//if(abs(xStep) > 0) fprintf(stdout, "[%d]\r\n", xStep);
		xStep += X_FEEDum(umDiff);	//ステップに変換 ★stepを加算する★

		//偏差によってXインターバルを変える
		if (abs(xStep) > 24)
			xInterval = 2;	//★X間引きは2以上でないとうるさい★
		else if (abs(xStep) > 16)
			xInterval = 3;
		else if (abs(xStep) > 8)
			xInterval = 4;
		else //
			xInterval = 8;

		//偏差によってBインターバルを変える
#ifndef NEW_B_GEAR_RATIO
		if (abs(xStep) > 32)	//24
			bInterval = 3;
		else if (abs(xStep) > 16)	// 8
			bInterval = 2;
		else //if (abs(xStep) < 8)
			bInterval = 1;
#else 	//B軸ギア比1/12 新機構
		if (abs(xStep) > 32)
			bInterval = 5;
		else if (abs(xStep) > 16)
			bInterval = 3;
		else //if (abs(xStep) < 8)
			bInterval = 2;
#endif
		//エンコーダLを読む  0.005 mm / Step
		encL = enc_getval(ENC_L);
		//上面測定モード(+) diff = +?? -??
		if (thickMode == false) {
			zStep = (encL - ENCL_BASE); // 300-200=100 120-200=-100
		}
		//下面測定モード(-)  diff = -?? +??
		else {
			zStep = (encL + ENCL_BASE); // -200+200=0 -210+200=-10
		}
		//スタイラスが外れたか（Zトラベルオーバー）チェック !
		if (abs(zStep) > 150) {
			sprintf(message, "Stylus came off!\r\n"); Cmd_puts(message);
			ThickErrStatus = 5;	//トレース中外れ発生
			ThickPhaseNext(THI_TraceDone);
			break;
		}
		//  fprintf(stdout, "ZStep %d\n", zStep); fprintf(stdout, "%4d,%3d,%3d,%4d,%4d\r\n", (trace_point - 1), umDiff, xStep, loopCount, bStep);
		//そのまま下の処理へ通過する
		bStepItv = 0;
		ThickPhaseNext(THI_TraceUpDn);
		break; //いらんけど

		//レンズ上面／下面トレース
	case THI_TraceUpDn:
		//スタイラスが外れたか（Zトラベルオーバー）チェック!
		if (z_position < zPosMin + 400 || z_position > zPosMax - 400) {
			sprintf(message, "Z Travel OVER!\r\n"); Cmd_puts(message);
			ThickErrStatus = 5;	//トレース中外れ発生
			ThickPhaseNext(THI_TraceDone);
			break; //いらんかも
		}

		// Xモータ : 0.005 mm / Step
		BaseIntervalControl(ppsBase, 400); //徐々に速度戻す

		//間欠でX軸を動かす
		if (loopCount % xInterval == 0) {
			//(+)
			if (xStep > 0) {
				//大きい＝前進
				x_motor_forward();
				--xStep;
			}
			//(-)
			else if (xStep < 0) {
				x_motor_backward();
				++xStep;
			}
			else { //xStep == 0
				; //
			}
		}
		//間欠でB軸を動かす ★B軸は16回だけ動く★
		if (loopCount % bInterval == 0) {
			b_motor_forward();
			++bStep;
			++bStepItv;
		}
		//間欠で Z軸 を調整
		//	zInterval = 1;	1にするとZが脱調する
		//}
		if (abs(zStep) > 75) {
			//	else if (abs(zStep) > 75) {
			zInterval = 2;
		}
		else if (abs(zStep) > 50) {
			zInterval = 4;
		}
		else if (abs(zStep) < 25) {
			zInterval = 8;
		}
		//else {
		//	zInterval = 8;
		//}
		if (loopCount % zInterval == 0) {
			//(+)
			if (zStep > 0) {
				z_motor_forward();
			}
			//(-)
			else if (zStep < 0) {
				z_motor_backward();
			}
		}

		//レンズカーブに沿ってアームが動くのを阻止する目的でアームを動かす（encRが元位置になるように）20261109
		if (loopCount % 6 == 0) { //間欠にしないと振動する
			if (enc_getval(ENC_R) > encR_1 + 4) { //ヒステリシスを持たせないと振動する
				t_motor_forward();
			}
			else if (enc_getval(ENC_R) < encR_1 - 4) {
				t_motor_backward();
			}
		}

		//測定終わったら
		if (bStep >= B_ROUND) {
		//	fprintf(stdout, "Lap time[%d]ms\r\n", (common_timer - time) / 1000);
			ThickPhaseNext(THI_Pause2);
		}
		//B軸が16回動いていたらトレースデータの読み出し ★xStepが残っていたら次回に回す

#ifndef NEW_B_GEAR_RATIO
		else if (bStepItv == 16) { // 19200/1200=16
			ThickPhaseNext(THI_DataRead);
		}
#else
		else if (bStepItv == 8) { //  9600/1200= 8 新機構 ギア比1/12 20260804
			ThickPhaseNext(THI_DataRead);
		}
#endif
		++loopCount; //ここでループカウントアップ
		break;
		 // _/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/_/

		//休憩2
	case THI_Pause2:
		if (ThickPhaseTime > TIMEms(100)) {
			//上面測定モードなら、下面測定モードへ
			if (thickMode == false) {
				zStep = 0;
				//Zを5mm下げてアームを自由にさせる
				z_destination = z_position + Z_FEEDmm(5.0);
			//	z_mv_phase = PhaseBegin;
				ThickPhaseNext(THI_T_Free);
				BaseIntervalSet(ppsBase / 3); //最初は遅く
			}
			//下面測定モードなら<<<終わり>>>
			else {
				ThickPhaseNext(THI_TraceDone);
			}
		}
		break;

		//Zを下げながら・・・
	case THI_T_Free:
		BaseIntervalControl(ppsBase, 800); //徐々に速度戻す
		z_motor_forward();
		//アームが自由になったところでアームを動かす
		if (z_destination > z_position) {
			//encRを元の位置に戻すようにアームを動かす
			if (enc_getval(ENC_R) > encR_1) {
				t_motor_forward();
			}
			else if (enc_getval(ENC_R) < encR_1) {
				t_motor_backward();
			}
			else {
				ThickPhaseNext(THI_ZD_MoveWait);
			}
			break;
		}
		break;


		//Z軸を下に移動してLエンコーダが反応するまで待つ（この間にアームが元の位置に戻っていることが前提） 
	case THI_ZD_MoveWait:
		BaseIntervalControl(ppsBase, 800); //徐々に速度戻す
		z_motor_forward();
		encL = enc_getval(ENC_L); //エンコーダLを読む
		//エンコーダが反応したら…
		if (encL < -ENCL_BASE) {
			thickMode = true;	//下面測定
#if true
			encR_2 = enc_getval(ENC_R);	//そんときのencRを記録 20261109
			//アームが動いた分を補正する 20261109
			tPosOffset = (encR_2 - encR_1) * stepT_by_encR;
			t_destination = t_position + tPosOffset;
			fprintf(stdout, "<DOWN> encR dif:%d tPosOffset:%d\n", encR_2 - encR_1, tPosOffset);
#else
			t_destination = t_destination;
#endif
			ThickPhaseNext(THI_Pause1);
		}
		//Zが最大付近にきたらエラー!!!
		if (z_position > zPosMax - 400) {
			sprintf(message, "Z Travel OVER!\r\n"); Cmd_puts(message);
			ThickErrStatus = 4;	//エラー番号
			ThickPhaseNext(THI_TraceDone);
		}
		break;

		//測定終わり…T軸戻す
	case THI_TraceDone:
		BaseIntervalSet(DefaultPPS); //速度戻す
		//アンロックする
		l_destination = L_UNLOCK;
		l_mv_phase = PhaseBegin;
		ThickPhaseNext(THI_UnLockWait);
		break;

	case THI_UnLockWait:
		//アンロックが完了したら…
		if (l_mv_phase == PhaseExit) {
			//T軸を戻す
			t_destination = T_ORIGIN;
			t_mv_phase = PhaseBegin;
			ThickPhaseNext(THI_T_OriginWait);
		}
		break;

		//T軸が戻るのを待つ
	case THI_T_OriginWait:
		if (t_mv_phase == PhaseExit) {
			//X軸、Z軸、B軸を戻す
			b_motor_initial();	//Bモータ設定戻す
			x_motor_initial();	//Xモータ設定戻す
			z_motor_initial();	//Xモータ設定戻す
			b_destination = (int)ReadValueData(OriginBis) * StepMultiB;	// B_ORIGIN;
			x_destination = X_FEEDmm(ReadValueData(StandbyXis));		// X_ORIGIN;
			z_destination = Z_FEEDmm(ReadValueData(StandbyZis));		// Z_ORIGIN;
			x_mv_phase = PhaseBegin;
			z_mv_phase = PhaseBegin;
			b_mv_phase = PhaseBegin;
			ThickPhaseNext(THI_XZB_OriginWait);
		}
		break;

		//X軸、Z軸、B軸が戻るのを待つ
	case THI_XZB_OriginWait:
		if (x_mv_phase == PhaseExit && z_mv_phase == PhaseExit && b_mv_phase == PhaseExit) {
			ThickPhaseNext(THI_End);
		}
		break;

	case THI_End:
		ThickPhaseNext(PhaseExit);
		//エラーチェックはJOBタスクがする
		break; // → *** Job ***に戻る

	default:	// PhaseExit(-) はここに来る
		//ThickErrStatus = 0;
		break;
	}
}



/////以下、チャック関係/////

//とりあえずなにもしない
void sensor_enable(void)
{
	;//
}

//
//	何もしない
//
void mecha_chuck(void)
{
	//sensor_enable();
	//testCmdAction = ActionChuck;
}
