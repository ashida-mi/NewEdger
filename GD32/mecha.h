
#pragma once
// mecha.h

//
//	距離計算単位=0.005mm (1/200mm)
//

#include <stdint.h>
#include "board.h"
#include "motor.h"	//必須

#ifndef	__MECHA_H__
#define	__MECHA_H__

#define NEW_B_GEAR_RATIO	//新しいB軸ギア比率 20260821

//#define	DefaultPPS	3200 //	(800 * 4=3200)
  #define	DefaultPPS	1600 //

//#define THI_MARGIN	2000	//厚み測定するときのレンズ縁からの距離

//距離をステップに換算するマクロ  フルステップ換算
#define	X_FEEDmm(mm) (int)(50.0 * (double)mm * (double)StepMultiX)	//1mm=200 step
#define	Z_FEEDmm(mm) (int)(50.0 * (double)mm * (double)StepMultiZ)	//1mm=200 step
#define	X_FEEDum(um) (int)(0.05 * (double)um * (double)StepMultiX)	//1um=0.2 step
#define	Z_FEEDum(um) (int)(0.05 * (double)um * (double)StepMultiZ)	//1um=0.8 step
//ステップを距離(mm)に換算
#define	X_FEEDstp(stp) (double)((double)stp * 0.02 / (double)StepMultiX) //(mm)換算   0.005m / step
#define	Z_FEEDstp(stp) (double)((double)stp * 0.02 / (double)StepMultiZ) //(mm)換算   0.005m / step
#define	R_FEEDstp(stp) (double)((double)stp * 0.02)  //EncR(mm)換算  0.02m  /step
#define	L_FEEDstp(stp) (double)((double)stp * 0.005) //EncL(mm)換算  0.005m / step

#define	BisSwitchDepth	(76 * StepMultiB)	//見直し要
#define	TisSwitchDepth	(76 * StepMultiT)	//見直し要
#define	LisSwitchDepth	(76 * StepMultiL)	//見直し要
#define XisSensorWidth	X_FEEDmm(6.0)		//センサー幅 6mm
#define ZisSensorWidth	Z_FEEDmm(6.0)		//センサー幅 6mm

//フェーズ
#define	PhaseIdle		0
#define	PhaseBegin		1
#define PhaseExit		(-1)
#define PhaseStop		(-2)

//玉すり機の場合
#define	BHPsens	(!digital_read(GPIO_SEN_BHP))		//GPIOG - pin 5	ng
#define	XHPsens	(!digital_read(GPIO_SEN_XHP))		//GPIOI - pin11 ok
#define	ZHPsens	(!digital_read(GPIO_SEN_ZHP))		//GPIOG - pin 6 
#define	CHPsens	(!digital_read(GPIO_SEN_CHP))		//GPIOG - pin 4
#define	RHPsens	(!digital_read(GPIO_SEN_RZ ))		//GPIOC - pin13
#define	LHPsens	(!digital_read(GPIO_SEN_LHP))		//GPIOA - pin15	ロックセンサー

#define	EncoderR	enc_getval(ENC_R)
#define	EncoderL	enc_getval(ENC_L)
#define	EncoderR_Clear() 	enc_setval(ENC_R, 0)
#define	EncoderL_Clear() 	enc_setval(ENC_L, 0)

#ifndef NEW_B_GEAR_RATIO
#define	B_ROUND_STEP 4800	//B軸1周ステップ数 (実際は 4800x4=19200)
#else
#define	B_ROUND_STEP 2400	//B軸1周ステップ数 (実際は 2400x4= 9600) 新機構 20260804
#endif

//#define MAX_SPPED_B	1200 * StepMultiB	//1200

//X,Z,B軸共通で使う
#ifndef NEW_B_GEAR_RATIO
#define MAX_SPPED_B	1500 * StepMultiB	//1800*4=7200 -> 1500*4=6000
#define MID_SPPED_B	800 * StepMultiB	// 
#define MIN_SPPED_B	400 * StepMultiB	//
#else //新機構
// ★なぜか、#else の後に空行をいれないとおかしくなる
#define MIN_SPPED_B	 100 * StepMultiB	// 200 
#define MID_SPPED_B	 600 * StepMultiB	// 600
#define MAX_SPPED_B	1200 * StepMultiB	//1200

#endif

#define MAX_SPPED_X	800 *  StepMultiX	// 700->800
#define MID_SPPED_X	400 *  StepMultiX	// 400
#define MIN_SPPED_X	200 *  StepMultiX	// 200->100->200

#define MAX_SPPED_Z	800  * StepMultiZ	// 600->800
#define MID_SPPED_Z	400 *  StepMultiZ	// 400
#define MIN_SPPED_Z	200 *  StepMultiZ	// 100->200

#ifndef NEW_B_GEAR_RATIO
#define B_LAP_COUNT	19200 //★ 200 x 4(逓倍数) x 24(ギア比) ★次期設計はギア比が12:1になる予定
#else
#define B_LAP_COUNT	9600 //★ 200 x 4(逓倍数) x 12(ギア比) ★新機構 20260804★
#endif

	enum motor_dir
	{
		MotorDirStop,
		MotorDirForward,
		MotorDirBackward,
		MotorDirKeep,
		MotorDirCount
	};

	//JobMain.c から強制的に状態を変えなければならないのでグローバルにした
	enum
	{
		CUT_Begin = PhaseBegin, 
	//	CUT_Rough2,		//粗 の2周目
	//	CUT_Rough3,		//粗 の3周目
		CUT_RoughN,		//粗 の1or2周目
		CUT_Finish2,	//仕上の2周目
		CUT_Polish,		//ポリッシュ毎回
		CUT_firstApploachSet,
		CUT_firstApploach,
		CUT_ToolPathRead,
		CUT_BisStep,
		CUT_SingleStep,
		CUT_WaitForJob,
		CUT_XisLeave,
		CUT_Stop,
		CUT_XisLeaveWait,
		CUT_Error,
		CUT_End,
		CUT_RoughWaitNext	//粗N回: 次の周回データ待ち（その場で停止）★末尾に追加
	};

	extern 	bool XisMotorStall; //XのSTALL検出
	extern 	bool ChuckMotorStall; //チャックのSTALL検出
	extern int ChuckTightenStep;
	extern int ChuckAlifnFlg;

extern int b_manual_count;	//テストコマンドのマニュアルステップ数
extern int x_manual_count;	//テストコマンドのマニュアルステップ数
extern int z_manual_count;	//テストコマンドのマニュアルステップ数
extern int t_manual_count;	//テストコマンドのマニュアルステップ数
extern int l_manual_count;	//テストコマンドのマニュアルステップ数
extern int ck_manual_count;	//テストコマンドのマニュアルステップ数

	//各軸の位置
	extern int b_position;
	extern int x_position;
	extern int z_position;
	extern int t_position;
	extern int l_position;
	extern int ck_position;
	extern int b_destination;
	extern int x_destination;
	extern int z_destination;
	extern int t_destination;
	extern int l_destination;
	extern int ck_destination;
	extern int xPosMin;
	extern int xPosMax;
	extern int zPosMin;
	extern int zPosMax;

	extern uint32_t timer0_interval;
	extern uint32_t timer6_interval;
	extern uint32_t timer10_interval;
	extern uint32_t timer11_interval;

	extern int b_hp_phase;
	extern int b_mv_phase;
	extern int x_hp_phase;
	extern int x_mv_phase;
	extern int z_hp_phase;
	extern int z_mv_phase;
	extern int t_phase;
	extern int t_mv_phase;
	extern int l_phase;
	extern int l_mv_phase;
	extern int ck_hp_phase;
	extern int ck_mv_phase;

	extern int cutPhase;
	extern int CutErrStatus;
	extern int mtracePhase;
	extern int MtraceErrStatus;
	extern int tracePhase;
	extern int TraceErrStatus;
	extern int thickPhase;
	extern int ThickErrStatus;
	extern 	int chuckPhase;
	extern 	int ChuckErrStatus;

	extern int stnAlgPhase;
	extern int stnAlgStatus;

	extern int stnAlgChkPhase;
	extern int stnAlgChkStatus;

	extern bool B_OriginKnown;
	extern bool X_OriginKnown;
	extern bool Z_OriginKnown;
	extern bool T_OriginKnown;
	extern bool L_OriginKnown;
	extern bool CK_OriginKnown;

	extern 	bool B_FirstOriginFlg;
	extern 	bool X_FirstOriginFlg;
	extern 	bool Z_FirstOriginFlg;

	extern 	int B_OriginShift;
	extern 	int X_OriginShift;
	extern 	int Z_OriginShift;

	extern volatile int MotortSpeedX;
	extern volatile int MotortSpeedZ;
	extern volatile int MotortSpeedB;
	extern volatile bool MotortSpeedPheseX;
	extern volatile bool MotortSpeedPheseZ;
	extern volatile bool MotortSpeedPheseB;
	extern int StallCounter;
//
//	prototype
//
	void MechaInitial(void);
	static void actionStop(void);
	void mecha_time0(void);
	void mecha_time6(void);
	void mecha_time10(void);
	void mecha_time11(void);

	void BaseIntervalSet(uint32_t pps);
	uint32_t BaseIntervalRead(void);
	void mecha_b_motor(int dir);
	void mecha_x_motor(int dir);
	void mecha_z_motor(int dir);
	void mecha_t_motor(int dir);
	void mecha_l_motor(int dir);
	void mecha_ck_motor(int dir);

	//Xモータ速度コントロール
	void motor_x_speed_set(uint32_t pps);
	uint32_t motor_x_speed_read(void);
	void MotorSpeedControlX(void);

	//Zモータ速度コントロール
	void motor_z_speed_set(uint32_t pps);
	uint32_t motor_z_speed_read(void);
	void MotorSpeedControlZ(void);

	//Bモータ速度コントロール
	void motor_b_speed_set(uint32_t pps);
	uint32_t motor_b_speed_read(void);
	void MotorSpeedControlB(void);


	void mecha_chuck(void);
	void sensor_enable(void);
	//void x_motor_initial_SmallCurrent(int irunCurrent);
	//void z_motor_initial_SmallCurrent(int irunCurrent);
	void BaseIntervalControl(uint32_t pps, int interval);
	void actionTrace(void);
	void actionThickness(void);
	void actionMaterialTrace(void);

#endif
