// motor.c
//
//	motor control
//

#include "board.h"
#include "TMC2130.h"
#include "gd32f4xx_libopt.h"
#include "zix2024.h"
#include "mecha.h"
#include "motor.h"
#include "Testcmd.h"


#define WRITE_FLAG    	(1 << 7)	// write flag
#define READ_FLAG     	(0 << 7)	// read flag
#define REG_GCONF     	0x00
#define REG_GSTAT     	0x01
#define	REG_GSCALER   	0x0B
#define REG_IHOLD_IRUN	0x10
#define REG_TPOWERDOWN	0x11
#define REG_TSTEP     	0x12		//Read Only
#define REG_TPWMTHRS  	0x13	
#define REG_TCOOLTHRS 	0x14		//New小さい方がよい
#define REG_THIGH     	0x15		//New小さい方がよい
#define REG_CHOPCONF  	0x6C
#define REG_COOLCONF  	0x6D
#define REG_DCCTRL    	0x6E
#define REG_DRVSTATUS 	0x6F
#define REG_PWMCONF   	0x70

//STEPのポート番号
#define	p_STEP	GPIOB	//ペリフェラル
#define	L_STEP	GPIO_PIN_0
#define	E_STEP	GPIO_PIN_1
#define	X_STEP	GPIO_PIN_8
#define	Z_STEP	GPIO_PIN_9
#define	B_STEP	GPIO_PIN_12
#define	S_STEP	GPIO_PIN_13
#define	V_STEP	GPIO_PIN_14

//DIRのポート番号
#define	p_DIR	GPIOC	//ペリフェラル
#define	L_DIR	GPIO_PIN_0 
#define	E_DIR	GPIO_PIN_1 
#define	X_DIR	GPIO_PIN_4 
#define	Z_DIR	GPIO_PIN_5 
#define	B_DIR	GPIO_PIN_8 
#define	S_DIR	GPIO_PIN_9 
#define	V_DIR	GPIO_PIN_12

//プロトタイプ宣言
void ck_motor_initial(void);

//// VモータードライバでXモーターを駆動する。
//#undef	X_MOTOR
//#define	X_MOTOR	V_MOTOR
//#undef	X_STEP
//#define	X_STEP	V_STEP
//#undef	X_DIR
//#define	X_DIR	V_DIR
//
//// SモータードライバでZモーターを駆動する。
//#undef	Z_MOTOR
//#define	Z_MOTOR	S_MOTOR
//#undef	Z_STEP
//#define	Z_STEP	S_STEP
//#undef	Z_DIR
//#define	Z_DIR	S_DIR

//#define	GLOBAL_SCALER	240	// GLOBAL SCALER
//#define	MRES_4  	6	// 4逓倍
//#define	MRES_8  	5	// 8逓倍
//#define	MRES_16 	4	// 16逓倍
//#define	MRES_32 	3	// 32逓倍
//#define	MRES_64 	2	// 64逓倍
//#define	MRES_128	1	// 128逓倍
//#define	MRES_256	0	// 256逓倍
//#define	MRES    	MRES_4	// 4逓倍で使用する。
//#define	IHOLDDELAY	4	// delay=4

//モーターのデフォルト電流
const uint32_t MotDefCurB = 31;
const uint32_t MotDefCurX = 31;
const uint32_t MotDefCurZ = 31;
const uint32_t MotDefCurT = 4;
const uint32_t MotDefCurL = 4;
const uint32_t MotDefCurCK = 30;
const uint32_t IHoldCurr = 8;
//モーター現在の電流
uint32_t MotNowCurB;
uint32_t MotNowCurX;
uint32_t MotNowCurZ;
uint32_t MotNowCurT;
uint32_t MotNowCurL;
uint32_t MotNowCurCK;


/// <summary>
/// マイクロステップ数からモーター設定のmres値を返す
/// </summary>
/// <param name="mstep"></param>
/// <returns></returns>
uint32_t mresValue(int mstep)
{
	switch (mstep)
	{
	case 1:		//  フルステップ
		return 8;
	case 2:		//  2逓倍
		return 7;
	case 4:		//  4逓倍
		return 6;
	case 8:		//  8逓倍
		return 5;
	case 16:	//  16逓倍
		return 4;
	case 32:	//  32逓倍
		return 3;
	case 64:	//  64逓倍
		return 2;
	case 128:	//  128逓倍
		return 1;
	case 256:	//  256逓倍
		return 0;
	default:
		return 4;
	}
}

/// <summary>
/// 全モーターを無効にする
/// </summary>
/// <param name=""></param>
void motor_disable(void)
{
	fprintf(stdout, "All Motor Disable\n");
	tmc_write(L_MOTOR, WRITE_FLAG | REG_CHOPCONF, (4 << 24) | 0x00);	//0 ★TOFF=0★
	tmc_write(T_MOTOR, WRITE_FLAG | REG_CHOPCONF, (4 << 24) | 0x00);	//1 ★TOFF=0★
	tmc_write(X_MOTOR, WRITE_FLAG | REG_CHOPCONF, (4 << 24) | 0x00);	//2 ★TOFF=0★
	tmc_write(Z_MOTOR, WRITE_FLAG | REG_CHOPCONF, (4 << 24) | 0x00);	//3 ★TOFF=0★
	tmc_write(B_MOTOR, WRITE_FLAG | REG_CHOPCONF, (4 << 24) | 0x00);	//4 ★TOFF=0★
	tmc_write(S_MOTOR, WRITE_FLAG | REG_CHOPCONF, (4 << 24) | 0x00);	//5 ★TOFF=0★
	tmc_write(V_MOTOR, WRITE_FLAG | REG_CHOPCONF, (4 << 24) | 0x00);	//6 ★TOFF=0★
}

//
//	motor initialize
//
void motor_initial(void)
{
	b_motor_initial();
	x_motor_initial();
	z_motor_initial();
	t_motor_initial();
//	l_motor_initial();
	ck_motor_initial();
}

/// <summary>
/// B軸モータ初期化
///	 時計方向:F、反時計方向:B	Bセンサーが原点
/// </summary>
void b_motor_initial(void)
{
	uint16_t motor = B_MOTOR;
	uint32_t ihold, irun, iholddelay;
	ihold = IHoldCurr;	//  4_0  = IHOLD
	irun = MotNowCurB = MotDefCurB;	//  12-8  = IRUN
	uint32_t mres = mresValue(StepMultiB);
	iholddelay = 4;								// 19-16  = IHOLDDELAY
	tmc_write(motor, WRITE_FLAG | REG_CHOPCONF, (mres << 24) | 0xC3);	//TOFF=3, HSTRT=4, HEND=1, TBL=2, CHM=0 (spreadCycle)
	tmc_write(motor, WRITE_FLAG | REG_IHOLD_IRUN, (ihold & 0x1F) | ((irun & 0x1F) << 8) | (iholddelay << 16));
	tmc_write(motor, WRITE_FLAG | REG_TPOWERDOWN, 0x0000000A);		//TPOWERDOWN=10: Delay before power down in stand still 
	tmc_write(motor, WRITE_FLAG | REG_TCOOLTHRS, 0x00000000);		//Stallさせない 
	tmc_write(motor, WRITE_FLAG | REG_GCONF, 0x00001004);			//EN_PWM_MODE=1 DIAG 無効にする
//	tmc_write(motor, WRITE_FLAG | REG_TPWMTHRS, 0x00000000);		//TPWM_THRS=0  ★★これが効いた★★
	tmc_write(motor, WRITE_FLAG | REG_TPWMTHRS, 0x000001f4);		//TPWM_THRS=500 yields a switching velocity about 35000 = ca. 30RPM 
	tmc_write(motor, WRITE_FLAG | REG_PWMCONF, 0x000401C8);			//PWM_CONF: AUTO=1, 2/1024 Fclk, Switch amplitude limit=200, Grad=1
}

void b_motor_initial_SmallCurrent(int irunCurrent)
{
#if true //20260929
	uint16_t motor = B_MOTOR;
	uint32_t ihold = IHoldCurr;
	uint32_t irun = MotNowCurB = irunCurrent;
	uint32_t iholddelay = 4;
//	__disable_irq(); //割り込み禁止
	tmc_write(motor, WRITE_FLAG | REG_IHOLD_IRUN, (ihold & 0x1F) | ((irun & 0x1F) << 8) | (iholddelay << 16));
//	tmc_write(motor, WRITE_FLAG | REG_TPWMTHRS, 0x00000000);//TPWM_THRS=0  ★静音するとき★ 忘れてた? 良くない？
//	__enable_irq(); //割り込み許可
#endif
}


//	B軸は制限がないので限界チェックしない
void b_motor_forward(void)
{
	gpio_bit_set(p_DIR, B_DIR);
	gpio_bit_set(p_STEP, B_STEP);
	gpio_bit_reset(p_STEP, B_STEP);
	++b_position;
}

//	B軸は制限がないので限界チェックしない
void b_motor_backward(void)
{
	gpio_bit_reset(p_DIR, B_DIR);
	gpio_bit_set(p_STEP, B_STEP);
	gpio_bit_reset(p_STEP, B_STEP);
	--b_position;
}


/// <summary>
/// X軸モータ初期化（Vモータ使う）
///	 右方向:F、左方向:B	左端にXセンサーがある
/// </summary>
void x_motor_initial(void)
{
	uint16_t motor = V_MOTOR;
	uint32_t ihold, irun, iholddelay;
	ihold = IHoldCurr;	//   4_0  = IHOLD
	irun = MotNowCurX = MotDefCurX;	//  12-8  = IRUN
	uint32_t mres = mresValue(StepMultiX);
	iholddelay = 4;								// 19-16  = IHOLDDELAY
	tmc_write(motor, WRITE_FLAG | REG_CHOPCONF, (mres << 24) | 0xC3);	//TOFF=3, HSTRT=4, HEND=1, TBL=2, CHM=0 (spreadCycle)
	tmc_write(motor, WRITE_FLAG | REG_IHOLD_IRUN, (ihold & 0x1F) | ((irun & 0x1F) << 8) | (iholddelay << 16));
#if false
	tmc_write(motor, WRITE_FLAG | REG_TPOWERDOWN, 0x0000000A);		//TPOWERDOWN=10: Delay before power down in stand still 
	tmc_write(motor, WRITE_FLAG | REG_TCOOLTHRS, 0x00000000);	//Stallさせない 
	tmc_write(motor, WRITE_FLAG | REG_GCONF, 0x00001004);		//EN_PWM_MODE=1 DIAG 無効にする
	tmc_write(motor, WRITE_FLAG | REG_TPWMTHRS, 0x000001f4);		//TPWM_THRS=500 X軸はこっちの方が高速で静か
	tmc_write(motor, WRITE_FLAG | REG_PWMCONF, 0x000401C8);		//PWM_CONF: AUTO=1, 2/1024 Fclk, Switch amplitude limit=200, Grad=1
#else
	//よくわからんので ck_motor_initial() と同じにした
	tmc_write(motor, WRITE_FLAG | REG_TPOWERDOWN, 0x0000000A);	//TPOWERDOWN=10: Delay before power down in stand still 
	tmc_write(motor, WRITE_FLAG | REG_TCOOLTHRS, 550);		//普通		
	tmc_write(motor, WRITE_FLAG | REG_GCONF, 0x00001080);	//上記プラス、常時SpreadCycleになり常時ストール検出可能。TPWMTHRS値に関わらない
	tmc_write(motor, WRITE_FLAG | REG_TPWMTHRS, 0x000001f4);//TPWM_THRS=500 yields a switching velocity about 35000 = ca. 30RPM 
	tmc_write(motor, WRITE_FLAG | REG_PWMCONF, 0x000401C8);	//PWM_CONF: AUTO=1, 2/1024 Fclk, Switch amplitude limit=200, Grad=1 
	tmc_write(motor, WRITE_FLAG | REG_COOLCONF, 0X000AA225);//stallGuardを効かすための試み	☆ threhold = 1,2,3,4,5 大きくすると鈍感になる
#endif
}

/// <summary>
/// 加工中のXモータ設定
/// </summary>
void x_motor_initial_SmallCurrent(int irunCurrent)
{
#if true //20260929
	uint16_t motor = V_MOTOR;
	uint32_t ihold = IHoldCurr;
	uint32_t irun = MotNowCurX = irunCurrent;
	uint32_t iholddelay = 4;
	tmc_write(motor, WRITE_FLAG | REG_IHOLD_IRUN, (ihold & 0x1F) | ((irun & 0x1F) << 8) | (iholddelay << 16));
	tmc_write(motor, WRITE_FLAG | REG_TPWMTHRS,  0x000001f4);	//TPWM_THRS=500 X軸はこっちの方が高速で静か
	tmc_write(motor, WRITE_FLAG | REG_TCOOLTHRS, 0x00000000);	//Stallさせない 
#endif
}

void x_motor_initial_IHOLD_IRUN_TCOOLTHRS_(uint32_t ihold, uint32_t irun, uint32_t TCOOLTHRS, uint32_t SGT)
{
	uint32_t iholddelay = 4;	// 19-16  = IHOLDDELAY
	uint32_t COOLCONF = (SGT << 16) | 0X0000A225;
	COOLCONF = COOLCONF & 0X007fffff;
	//X軸モータ(V)
	tmc_write(V_MOTOR, WRITE_FLAG | REG_IHOLD_IRUN, (ihold & 0x1F) | ((irun & 0x1F) << 8) | (iholddelay << 16));
	tmc_write(V_MOTOR, WRITE_FLAG | REG_TCOOLTHRS, TCOOLTHRS);	//値が小さいほど鈍感、速度遅いほど鈍感、電流大きいほど鈍感
	tmc_write(V_MOTOR, WRITE_FLAG | REG_TPWMTHRS, TCOOLTHRS);	//上と同じにする
	tmc_write(V_MOTOR, WRITE_FLAG | REG_COOLCONF, COOLCONF);	//敏感すぎるときはSGTを小さくする、鈍感すぎるときはSGTを大きくさくする
	MotNowCurX = irun;
}

//	X motor forward
void x_motor_forward(void)
{
	//制限チェック
	if (X_OriginKnown && x_position >= xPosMax) {
		fprintf(stdout, "X LIMIT OVER Interrupts Stop!!!!\n");
		IntrFlg = false;
	}
	else {
	//	__disable_irq();//割り込みの禁止
		gpio_bit_set(p_DIR, V_DIR);
		gpio_bit_set(p_STEP, V_STEP);
		gpio_bit_reset(p_STEP, V_STEP);
		++x_position;
	//	__enable_irq();//割り込み許可
	}
}

//	X motor backward
void x_motor_backward(void)
{
	//制限チェック
	if (X_OriginKnown && x_position <= xPosMin) {
		fprintf(stdout, "X LIMIT OVER Interrupts Stop!!!!\n");
		IntrFlg = false;
	}
	else {
	//	__disable_irq();//割り込みの禁止
		gpio_bit_reset(p_DIR, V_DIR);
		gpio_bit_set(p_STEP, V_STEP);
		gpio_bit_reset(p_STEP, V_STEP);
		--x_position;
	//	__enable_irq();//割り込み許可
	}
}

//
//	Z motor initialize
//
void z_motor_initial(void)
{
	uint16_t motor = S_MOTOR;
	uint32_t ihold, irun, iholddelay;
	ihold = IHoldCurr;	//   4_0  = IHOLD
	irun = MotNowCurZ = MotDefCurZ;	//  12-8  = IRUN
	uint32_t mres = mresValue(StepMultiZ);
	iholddelay = 4;								// 19-16  = IHOLDDELAY
	tmc_write(motor, WRITE_FLAG | REG_CHOPCONF, (mres << 24) | 0xC3);	//TOFF=3, HSTRT=4, HEND=1, TBL=2, CHM=0 (spreadCycle)
	tmc_write(motor, WRITE_FLAG | REG_IHOLD_IRUN, (ihold & 0x1F) | ((irun & 0x1F) << 8) | (iholddelay << 16));
	tmc_write(motor, WRITE_FLAG | REG_TPOWERDOWN, 0x0000000A);		//TPOWERDOWN=10: Delay before power down in stand still 
	tmc_write(motor, WRITE_FLAG | REG_TCOOLTHRS, 0x00000000);	//Stallさせない 
	//	tmc_write(motor, WRITE_FLAG | REG_GCONF,      0x000000E4);		//diag0_error,diag0_otpw,diag0_stall を有効にする
	tmc_write(motor, WRITE_FLAG | REG_GCONF, 0x00001004);		//EN_PWM_MODE=1 DIAG 無効にする
//	tmc_write(motor, WRITE_FLAG | REG_TPWMTHRS, 0x00000000);		//TPWM_THRS=0  ★★これが効いた???
	tmc_write(motor, WRITE_FLAG | REG_TPWMTHRS, 0x000001f4);		//TPWM_THRS=500 yields a switching velocity about 35000 = ca. 30RPM 
	tmc_write(motor, WRITE_FLAG | REG_PWMCONF, 0x000401C8);		//PWM_CONF: AUTO=1, 2/1024 Fclk, Switch amplitude limit=200, Grad=1
}


/// <summary>
/// 加工中のZモータ設定
/// </summary>
void z_motor_initial_SmallCurrent(int irunCurrent)
{
	uint16_t motor = S_MOTOR;
	uint32_t ihold = IHoldCurr;
	uint32_t irun = MotNowCurZ = irunCurrent;
	uint32_t iholddelay = 4;
//	__disable_irq(); //割り込み禁止
	tmc_write(motor, WRITE_FLAG | REG_IHOLD_IRUN, (ihold & 0x1F) | ((irun & 0x1F) << 8) | (iholddelay << 16));
//	tmc_write(motor, WRITE_FLAG | REG_TPWMTHRS, 0x00000000);	//TPWM_THRS=0  ★静音するとき★
	tmc_write(motor, WRITE_FLAG | REG_TPWMTHRS, 0x000001f4);	//TPWM_THRS=500 X軸がこれだったので真似した
	//	__enable_irq(); //割り込み許可
}

//	Z motor forward
void z_motor_forward(void)
{
	//制限チェック
	if (Z_OriginKnown && z_position >= zPosMax) {
		fprintf(stdout, "Z LIMIT OVER Interrupts Stop!!!\n");
		IntrFlg = false;
	}
	else {
		gpio_bit_reset(p_DIR, S_DIR);
		gpio_bit_set(p_STEP, S_STEP);
		gpio_bit_reset(p_STEP, S_STEP);
		++z_position;
	}
}

//	ZS motor backward
void z_motor_backward(void)
{
	//制限チェック
	if (Z_OriginKnown && z_position <= zPosMin) {
		fprintf(stdout, "Z LIMIT OVER Interrupts Stop!!!!\n");
		IntrFlg = false;
	}
	else {
		gpio_bit_set(p_DIR, S_DIR);
		gpio_bit_set(p_STEP, S_STEP);
		gpio_bit_reset(p_STEP, S_STEP);
		--z_position;
	}
}


//
//	trace motor initialize
//
void t_motor_initial(void)
{
	int IHOLDDELAY = 4;
	uint32_t ihold = 2;	//必ず'2'にすること。'1'では動かない
	uint32_t irun = MotNowCurT = MotDefCurT;
	uint32_t mres = mresValue(StepMultiT);	//4逓倍

	tmc_write(T_MOTOR, WRITE_FLAG | REG_CHOPCONF, (mres << 24) | 0xC3);	// TOFF=3, HSTRT=4, HEND=1, TBL=2, CHM=0 (spreadCycle)
	tmc_write(T_MOTOR, WRITE_FLAG | REG_IHOLD_IRUN,
		(ihold & 0x1F) |             		// 4-0   = IHOLD
		((irun & 0x1F) << 8) |             	// 12-8  = IRUN
		(IHOLDDELAY << 16));             	// 19-16 = IHOLDDELAY
	tmc_write(T_MOTOR, WRITE_FLAG | REG_TPOWERDOWN, 0x0000000AUL);	// TPOWERDOWN=10: Delay before power down in stand still 
	tmc_write(T_MOTOR, WRITE_FLAG | REG_GCONF, 0x00001004UL);	// EN_PWM_MODE=1 DIAG 無効にする
	tmc_write(T_MOTOR, WRITE_FLAG | REG_TPWMTHRS, 0x000001f4UL);	// TPWM_THRS=500 yields a switching velocity about 35000 = ca. 30RPM 
	tmc_write(T_MOTOR, WRITE_FLAG | REG_PWMCONF, 0x000401C8UL);	// PWM_CONF: AUTO=1, 2/1024 Fclk, Switch amplitude limit=200, Grad=1 
}

//
//	trace motor forward
//
void t_motor_forward(void)
{
	gpio_bit_set(p_DIR, E_DIR);
	gpio_bit_set(p_STEP, E_STEP);
	gpio_bit_reset(p_STEP, E_STEP);
	//++t_position;
}

//
//	trace motor backward
//
void t_motor_backward(void)
{
	gpio_bit_reset(p_DIR, E_DIR);
	gpio_bit_set(p_STEP, E_STEP);
	gpio_bit_reset(p_STEP, E_STEP);
	//--t_position;
}

//
//	lock motor initialize
//
void l_motor_initial(void)
{
//	l_motor_phase = 0;
	int IHOLDDELAY = 4;
	uint32_t ihold = 2; //必ず'2'にすること。'1'では動かない
	uint32_t irun = MotNowCurL = MotDefCurL;
	uint32_t MRES = 6;	//4逓倍

	tmc_write(L_MOTOR, WRITE_FLAG | REG_CHOPCONF, (MRES << 24) | 0xC3);	// TOFF=3, HSTRT=4, HEND=1, TBL=2, CHM=0 (spreadCycle)
	tmc_write(L_MOTOR, WRITE_FLAG | REG_IHOLD_IRUN,
		(ihold & 0x1F) |             	// 4-0   = IHOLD
		((irun & 0x1F) << 8) |             	// 12-8  = IRUN
		(IHOLDDELAY << 16));             	// 19-16 = IHOLDDELAY
	tmc_write(L_MOTOR, WRITE_FLAG | REG_TPOWERDOWN, 0x0000000AUL);	// TPOWERDOWN=10: Delay before power down in stand still 
	tmc_write(L_MOTOR, WRITE_FLAG | REG_GCONF, 0x00001004UL);	// EN_PWM_MODE=1 DIAG 無効にする
	tmc_write(L_MOTOR, WRITE_FLAG | REG_TPWMTHRS, 0x000001f4UL);	// TPWM_THRS=500 yields a switching velocity about 35000 = ca. 30RPM 
	tmc_write(L_MOTOR, WRITE_FLAG | REG_PWMCONF, 0x000401C8UL);	// PWM_CONF: AUTO=1, 2/1024 Fclk, Switch amplitude limit=200, Grad=1 
}

//
//	ロックモータ For 反時計回り
//
void l_motor_forward(void)
{
	gpio_bit_reset(p_DIR, L_DIR);
	gpio_bit_set(p_STEP, L_STEP);
	gpio_bit_reset(p_STEP, L_STEP);
	//++l_position;
}

//
//	ロックモータ Back 時計回り
//
void l_motor_backward(void)
{
	gpio_bit_set(p_DIR, L_DIR);
	gpio_bit_set(p_STEP, L_STEP);
	gpio_bit_reset(p_STEP, L_STEP);
	//--l_position;
}

///ここから新チャックモータ /////////////////

//チャックモータ初期化
void ck_motor_initial(void) 
{
	uint16_t motor = L_MOTOR; //ロックモータを代用する
	uint32_t ihold, irun, iholddelay;
	uint32_t mres = mresValue(StepMultiCK);
	//資料: C:\Users\VAIO\Documents\0_作業フォルダ\Y_新案件\_新新基板調査\新新基板メモ.xlsx
	ihold = 3;					// ★5:max1600pps、10:max2000pps、20:max2700pps、25:max3300pps、31:max4000pps
	irun = MotNowCurCK = 10;	//	
	iholddelay = 4;		// 19-16  = IHOLDDELAY
//	tmc_write(motor, WRITE_FLAG | REG_CHOPCONF, (mres << 24) | 0xC3);	//TOFF=3, HSTRT=4, HEND=1, TBL=2, CHM=0 (spreadCycle)
	tmc_write(motor, WRITE_FLAG | REG_CHOPCONF, (mres << 24) | 0x0C80B3);	//stallGuardを効かすための試み
	tmc_write(motor, WRITE_FLAG | REG_IHOLD_IRUN, (ihold & 0x1F) | ((irun & 0x1F) << 8) | (iholddelay << 16));
	tmc_write(motor, WRITE_FLAG | REG_TPOWERDOWN, 0x0000000A);	//TPOWERDOWN=10: Delay before power down in stand still 
	// TCOOLTHRS値が小さいほど鈍感、速度遅いほど鈍感、電流大きいほど鈍感
//	tmc_write(motor, WRITE_FLAG | REG_TCOOLTHRS, 250);	//鈍感		
	tmc_write(motor, WRITE_FLAG | REG_TCOOLTHRS, 550);	//普通		
//	tmc_write(motor, WRITE_FLAG | REG_TCOOLTHRS, 700);	//敏感	
	//	tmc_write(motor, WRITE_FLAG | REG_TCOOLTHRS, 0x00000384);	//0x384=900、irun=9、PPS=5000 がBEST?
//	tmc_write(motor, WRITE_FLAG | REG_GCONF, 0x00001184);	//EN_PWM_MODE=1 enables stealthChop, diag0_error,diag0_otpw,diag0_stallを有効にする stallGuardを効かすための試み ★[00001184]が正解みたい
//	tmc_write(motor, WRITE_FLAG | REG_GCONF, 0x00001084);	//Stall割込みだけ検出する DIAG0に出力する（DIAG1は接続されていない）
	tmc_write(motor, WRITE_FLAG | REG_GCONF, 0x00001080);	//上記プラス、常時SpreadCycleになり常時ストール検出可能。TPWMTHRS値に関わらない
	tmc_write(motor, WRITE_FLAG | REG_TPWMTHRS, 0x000001f4);	//TPWM_THRS=500 yields a switching velocity about 35000 = ca. 30RPM 
//	tmc_write(motor, WRITE_FLAG | REG_TPWMTHRS,  0x00000000);	//TPWM_THRS=0  ★★静音するとき★★
	tmc_write(motor, WRITE_FLAG | REG_PWMCONF, 0x000401C8);	//PWM_CONF: AUTO=1, 2/1024 Fclk, Switch amplitude limit=200, Grad=1 
//	tmc_write(motor, WRITE_FLAG | REG_COOLCONF, 0X007DA225);	// threhold = -3　
//	tmc_write(motor, WRITE_FLAG | REG_COOLCONF, 0X00D8A225);	// threhold = -40　
	tmc_write(motor, WRITE_FLAG | REG_COOLCONF, 0X000AA225);	//stallGuardを効かすための試み	☆ threhold = 1,2,3,4,5 大きくすると鈍感になる
//	tmc_write(motor, WRITE_FLAG | REG_COOLCONF, 0X0001A525);	//stallGuardを効かすための試み	☆ threhold = 1, semax = 5 
}

void ck_motor_initial_IHOLD_IRUN_TCOOLTHRS_(uint32_t ihold, uint32_t irun, uint32_t TCOOLTHRS, uint32_t SGT)
{
	uint32_t iholddelay = 4;	// 19-16  = IHOLDDELAY
//	uint32_t COOLCONF = (SGT << 16) | 0X0000A525;
	uint32_t COOLCONF = (SGT << 16) | 0X0000A225;
	COOLCONF = COOLCONF & 0X007fffff;
	//L軸モータ
	tmc_write(L_MOTOR, WRITE_FLAG | REG_IHOLD_IRUN, (ihold & 0x1F) | ((irun & 0x1F) << 8) | (iholddelay << 16));
	tmc_write(L_MOTOR, WRITE_FLAG | REG_TCOOLTHRS, TCOOLTHRS);	//値が小さいほど鈍感、速度遅いほど鈍感、電流大きいほど鈍感
	tmc_write(L_MOTOR, WRITE_FLAG | REG_TPWMTHRS, TCOOLTHRS);	//上と同じにする
	tmc_write(L_MOTOR, WRITE_FLAG | REG_COOLCONF, COOLCONF);	//敏感すぎるときはSGTを小さくする、鈍感すぎるときはSGTを大きくさくする
	MotNowCurCK = irun;
}

/// CKモータの電流だけ変更する設定
void ck_motor_initial_SmallCurrent(int irunCurrent)
{
	uint16_t motor = L_MOTOR;
	uint32_t ihold = 3;
	uint32_t irun = MotNowCurCK = irunCurrent;
	uint32_t iholddelay = 4;
	tmc_write(L_MOTOR, WRITE_FLAG | REG_IHOLD_IRUN, (ihold & 0x1F) | ((irun & 0x1F) << 8) | (iholddelay << 16));
	MotNowCurCK = irunCurrent;
}


//チャックモータ正転
void ck_motor_forward(void)
{
	gpio_bit_set(p_DIR, L_DIR);
	gpio_bit_set(p_STEP, L_STEP);
	gpio_bit_reset(p_STEP, L_STEP);
	++ck_position;
}

//チャックモータ逆転
void ck_motor_backward(void)
{
	gpio_bit_reset(p_DIR, L_DIR);
	gpio_bit_set(p_STEP, L_STEP);
	gpio_bit_reset(p_STEP, L_STEP);
	--ck_position;
}
