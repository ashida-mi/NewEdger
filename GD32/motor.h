#pragma once
// motor.h
//
//	motor control
//
#ifndef	__MOTOR_H__
#define	__MOTOR_H__

//					   CN番号 Pin  ドライバ	 玉すり機仕様			
#define	L_MOTOR	0	// CN14 19-22	TMC2130	L(ロック)モーター
#define	T_MOTOR	1	// CN14 23-26	TMC2130 T(トレース)モーター 
#define	X_MOTOR	2	// CN22 3-6		TMC5160 空き
#define	Z_MOTOR	3	// CN23 3-6		TMC5160 
#define	B_MOTOR	4	// CN12 7-10	TMC2130 Bモーター
#define	S_MOTOR	5	// CN13 3-6		TMC2130 Zモーター
#define	V_MOTOR	6	// CN13 7-10	TMC2130	Xモーター

//ステッピングモーターの逓倍数 20250108(逓倍見直し)
	//	1 =   フルステップ
	//	2 =   2逓倍
	//	4 =   4逓倍
	//	8 =   8逓倍
	// 16 =  16逓倍
	// 32 =  32逓倍
	// 64 =  64逓倍
	//128 = 128逓倍
  #define StepMultiX  4		//モーターX
  #define StepMultiZ  4		//モーターZ
  #define StepMultiCK 2 	//モーターCK
  #define StepMultiB  4		//モーターB
  #define StepMultiT  4		//モーターT
  #define StepMultiL  4		//モーターL

/*
  実軸 現在CH  正規CH 	*カッコ内はTMC番号
   -----------------
	X	0(1)	2(3)
	E	1(2)	←
	C	2(3)	0(1)
	Z	3(4)	←
	B	4(5)	←
	U	5(6)	←
	V	6(7)	←

  TMC番号   回路名     CN番号   ドライバ
  --------------------------------------
	1		L_MOTOR		CN14	TMC2130
	2		T_MOTOR		CN14	TMC2130
	3		X_MOTOR		CN22	TMC5160
	4		Z_MOTOR		CN23	TMC5160
	5		B_MOTOR		CN12	TMC2130
	6		S_MOTOR		CN13	TMC2130
	7		V_MOTOR		CN13	TMC2130
*/

//モーターの電流
extern const uint32_t MotDefCurB;
extern const uint32_t MotDefCurX;
extern const uint32_t MotDefCurZ;
extern const uint32_t MotDefCurT;
extern const uint32_t MotDefCurL;
extern const uint32_t MotDefCurCK;
extern uint32_t MotNowCurB;
extern uint32_t MotNowCurX;
extern uint32_t MotNowCurZ;
extern uint32_t MotNowCurT;
extern uint32_t MotNowCurL;
extern uint32_t MotNowCurCK;

void motor_disable(void);
void motor_initial(void);
void b_motor_initial(void);
void b_motor_initial_SmallCurrent(int irunCurrent);
void b_motor_forward(void);
void b_motor_backward(void);
void x_motor_initial(void);
void x_motor_initial_SmallCurrent(int irunCurrent);
void x_motor_initial_IHOLD_IRUN_TCOOLTHRS_(uint32_t ihold, uint32_t irun, uint32_t TCOOLTHRS, uint32_t TPWMTHRS);
void x_motor_forward(void);
void x_motor_backward(void);
void z_motor_initial(void);
void z_motor_initial_SmallCurrent(int irunCurrent);
void z_motor_forward(void);
void z_motor_backward(void);
void t_motor_initial(void);
void t_motor_forward(void);
void t_motor_backward(void);
void l_motor_initial(void);
void l_motor_forward(void);
void l_motor_backward(void);
void ck_motor_forward(void);
void ck_motor_backward(void);
//void ck_motor_initial_SmallCurrent(int irunCurrent);
void ck_motor_initial_IHOLD_IRUN_TCOOLTHRS_(uint32_t ihold, uint32_t irun, uint32_t TCOOLTHRS, uint32_t TPWMTHRS);
void ck_motor_initial_SmallCurrent(int irunCurrent);

	//enum
	//{
	////	StpMotor_B,	// minebea 23KMK346BH01CN
	//	StpMotor_X,	// SANYO 103H5210-5240
	//	StpMotor_B2,	// Nidec Servo KH56KM2-951
	////	StpMotor_T,	// COPAL SPG20-254
	//	StpMotor_Count		
	//};

	//struct stpm_speed
	//{
	//	int rpm;
	//	int accele;
	//	int brake;
	//	int current[StpMotor_Count];
	//};
//
//#define	b_rpm(turn)	(1000 * turn)
//#define	x_ps(mm)	(625 * mm)
//
//#define	MotorSpeedMax	800	// pps
//

#endif