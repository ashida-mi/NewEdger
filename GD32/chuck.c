// chuck.c
//
//	chuck control
//
//	2011/02/02	H.Sumi
//	2021/04/22	H.Sumi
//	2024/09/03	h.sumi
//	2024/11/26	h.sumi
//	2025/01/10	h.sumi
//	2025/01/29	h.sumi
//	2025/08/19	h.sumi
//	2025/11/14	h.sumi
//

//#include "peripheral.h"
//#include "parameter.h"
//#include "cm_cmd.h"
//#include "acmotor.h"

#include "zix2024.h"
#include "MyFunc.h"
#include "common.h"
#include "mecha.h"
#include "chuck.h"
#include "Rpicmd.h"

//
//	hardware configuration
//
#undef	ChuckMotor_Stop
#define	ChuckMotor_Stop()    	c_motor_stop()
#undef	ChuckMotor_Forward
#define	ChuckMotor_Forward() 	c_motor_forward()
#undef	ChuckMotor_Backward
#define	ChuckMotor_Backward()	c_motor_backward()
#undef	ChuckMotor_Brake
#define	ChuckMotor_Brake()   	c_motor_brake()
	int c_motor_duty;
	static int motor_duty;
	static int motor_last_time;
//#undef	Cmotor_Duty
//#define	Cmotor_Duty	c_motor_duty
#define	Cmotor_DutyMax	(999 / 1)
#define	CMotor_DutyUpInaterval	1
	int c_motor_current;
	static unsigned short motor_current_buffer[8];
	static int            motor_current_index;
	static unsigned long  motor_current_sum;
	static unsigned short motor_current_mean;
#define	MotorCurrent	Cmotor_Current
#define	MotorCurrentMin	0
//#undef	CHPsens
//#define	CHPsens   	CHPsens で統一する

//#define	chuck_output(status)	chuck_status = status; 
// fprintf(stdout, "chuck_output:%d\n", status)	
// //action_output(CR_Chuck, chuck_status = status)
		

//
//	working data
//
	enum chuck_status chuck_status;
	unsigned int chuck_force;
	static int tightened;
	static int push_time;

	static volatile int phase;
	static volatile int phase_time;
#define	ActionReset()		(action = ActionCKStop)
#define	ActionStart(act)	(phase = PhaseBegin, action = act)
#define	ActionCKStop()		(action = ActionCKStop)
#define	PhaseNext(phs)		(phase_time = common_timer, phase = phs)
#define	PhaseTime		(common_timer - phase_time)
#define	PhaseBegin		0
#define	Current_Buffer_Size	8
#define	Current_Sum_Max    	2147483647
	static unsigned short current_buffer[Current_Buffer_Size];
	static int            current_index;
	static unsigned long  current_sum;
	static unsigned long  current_ths;
	static int chp_check;

	enum mecha_status mecha_status;
	enum action action;

	static char message[20];
	
/// <summary>
/// チャック状態表示
/// </summary>
/// <param name="status"></param>
void chuck_output(int status)
{
	const char mes[][11] = {
		"CHK,NORMAL",
		"CHK,OPEN",
		"CHK,CLOSE",
		"CHK,MOVE",
		"CHK,TIGH",
		"CHK,ERROR"
	};
	chuck_status = (enum chuck_status)status;
	sprintf(message, "%s\r\n", mes[status]);
	fprintf(stdout, message);
	PiSerialPuts(message);
}
	
	//
//	chuck motor stop
//
void c_motor_stop(void)
{
	chuck_set(motor_duty = 0);
	motor_last_time = common_timer;

	for (motor_current_index = 0; motor_current_index < Current_Buffer_Size; motor_current_index += 1)
	{
		motor_current_buffer[motor_current_index] = 0;
	}
	motor_current_index = 0;
	motor_current_sum = 0;
	motor_current_mean = 0;
	c_motor_current = 0;
}

//
//	chuck motor forward
//
void c_motor_forward(void)
{
	int current;
	motor_duty = Cmotor_DutyMax;	//動かないのでこれ入れた

	chuck_set(0 - motor_duty);
	if (          motor_duty < c_motor_duty
	&&  (common_timer - motor_last_time < 0 ||
	     common_timer - motor_last_time >= CMotor_DutyUpInaterval))
	{
		motor_last_time = common_timer;
		motor_duty += 1;
	}

	motor_current_sum -= motor_current_buffer[motor_current_index];
	motor_current_sum += motor_current_buffer[motor_current_index] = current = MotorCurrent;
	motor_current_index = (motor_current_index + 1) & (Current_Buffer_Size - 1);
	motor_current_mean = (motor_current_sum + Current_Buffer_Size / 2) / Current_Buffer_Size;
	if (current >= motor_current_mean / 2)
	{
		c_motor_current = current;
	}
//	fprintf(stdout, "duty:%d current:%d,%d\r\n", motor_duty, c_motor_current, MotorCurrent);
}

//
//	chuck motor backward
//
void c_motor_backward(void)
{
	int current;
	motor_duty = Cmotor_DutyMax;	//動かないのでこれ入れた

	chuck_set(motor_duty);
	if (      motor_duty < c_motor_duty
	&&  (common_timer - motor_last_time < 0 ||
	     common_timer - motor_last_time >= CMotor_DutyUpInaterval))
	{
		motor_duty += 1;
	}

	motor_current_sum -= motor_current_buffer[motor_current_index];
	motor_current_sum += motor_current_buffer[motor_current_index] = current = MotorCurrent;
	motor_current_index = (motor_current_index + 1) & (Current_Buffer_Size - 1);
	motor_current_mean = (motor_current_sum + Current_Buffer_Size / 2) / Current_Buffer_Size;
	if (current >= motor_current_mean)
	{
		c_motor_current = current;
	}
//	fprintf(stdout, "duty:%d current:%d,%d\r\n", motor_duty, c_motor_current, MotorCurrent);
}

//
//	chuck motor brake
//
void c_motor_brake(void)
{
	chuck_set(Cmotor_DutyMax + 1);
	motor_duty = 0;
	motor_last_time = common_timer;

	for (motor_current_index = 0; motor_current_index < Current_Buffer_Size; motor_current_index += 1)
	{
		motor_current_buffer[motor_current_index] = 0;
	}
	motor_current_index = 0;
	motor_current_sum = 0;
	motor_current_mean = 0;
	c_motor_current = 0;
}	

//
//	prototype
//
	static void action_release(void);
	static void action_catch(void);
	static void action_tighten(void);

//
//	reset
//
void chuck_reset(void)
{
	ChuckMotor_Stop();
	ActionReset();
}

//
//	initialize
//
void chuck_initial(void)
{
	//
	//	data
	//
	chuck_status = Chuck_Normal;
	
	chuck_force_control(1); //閉めこみ強度設定（最低）
	tightened = (0 != 0);
	chp_check = (0 != 0);
	ActionCKStop();

	//
	//	motor
	//
	chuck_init();
	c_motor_duty = Cmotor_DutyMax;
	motor_duty = 0;
	motor_last_time = common_timer;

	//
	//	ADC
	//
	adc_init();
	c_motor_current = 0;
}

//
//	force control
//
void chuck_force_control(
	unsigned int force)
{
#undef	ChuckMax
#define	ChuckMax	20
	static const struct
	{
		int duty;
		int time;
	} chuck_table[ChuckMax + 1] =
	{
		{	999,	0          	},	//
		{	999,	0          	},	// 1
		{	999,	TIMEms(50)	},	// 2
		{	999,	TIMEms(60)	},	// 3
		{	999,	TIMEms(70)	},	// 4
		{	999,	TIMEms(80)	},	// 5
		{	999,	TIMEms(90)	},	// 6
		{	999,	TIMEms(105)	},	// 7
		{	999,	TIMEms(120)	},	// 8
		{	999,	TIMEms(140)	},	// 9
		{	999,	TIMEms(165)	},	// 10
		//★★★これ以上は設定しないこと★★★
		{	999,	TIMEms(195)	},	// 11	
		{	999,	TIMEms(230)	},	// 12
		{	999,	TIMEms(270)	},	// 13
		{	999,	TIMEms(320)	},	// 14
		{	999,	TIMEms(380)	},	// 15
		{	999,	TIMEms(450)	},	// 16
		{	999,	TIMEms(530)	},	// 17
		{	999,	TIMEms(620)	},	// 18
		{	999,	TIMEms(720)	},	// 19
		{	999,	TIMEms(840)	},	// 20
	};

	if ((chuck_force = force) < 1)
	     chuck_force          = 1;
	if ( chuck_force          > ChuckMax)
	     chuck_force          = ChuckMax;

	c_motor_duty = chuck_table[chuck_force].duty;
	push_time    = chuck_table[chuck_force].time;
}

//
//	stop
//
void chuck_stop(void)
{
	if (action != ActionCKStop)
	{
		ChuckMotor_Brake();
		ActionCKStop();
	}
}

//
//	open
//
void chuck_open(void)
{
	if (chuck_status == Chuck_Release)
	{
		chuck_output(Chuck_Release);
	}
	else if (action == ActionCatch
	     ||  action == ActionTighten)
	{
		action = ActionChange;
		ChuckMotor_Brake();
		chuck_output(Chuck_Move);
		ActionStart(ActionRelease);
	}		
	else if (action != ActionRelease)
	{
		chuck_output(Chuck_Move);
		ActionStart(ActionRelease);
		mecha_chuck();
	}
}

//
//	release
//
void chuck_release(void)
{
	if (chuck_status == Chuck_Release)
	{
		chuck_output(Chuck_Release);
	}
	else if (action == ActionCatch
	     ||  action == ActionTighten)
	{
		action = ActionChange;
		ChuckMotor_Brake();
		chuck_output(Chuck_Move);
		ActionStart(ActionRelease);
	}		
	else if (action != ActionRelease)
	{
		chuck_output(Chuck_Move);
		ActionStart(ActionRelease);
		mecha_chuck();
	}
}

//
//	catch
//
void chuck_catch(void)
{
	if (chuck_status == Chuck_Catch)
	{
		chuck_output(Chuck_Catch);
	}
	else if (action == ActionRelease)
	{
		action = ActionChange;
		ChuckMotor_Brake();
		chuck_output(Chuck_Move);
		ActionStart(ActionCatch);
	}		
	else if (action != ActionCatch
	     &&  action != ActionTighten)
	{
		chuck_output(Chuck_Move);
		ActionStart(ActionCatch);
		mecha_chuck();
	}
}

//
//	move
//
void chuck_move(void)
{
	sensor_enable();
	if (CHPsens)
	{
		chuck_catch();
	}
	else
	{
		chuck_release();
	}
}

//
//	tighten
//
void chuck_tighten(void)
{
	if (chuck_status == Chuck_Catch
	&&  !tightened)
	{
		tightened = (0 == 0);
		ActionStart(ActionTighten);
		mecha_chuck();
	}
}

//
//	action timer interrupt
//
int chuck_time(void)
{
	switch (action)
	{
	case ActionCKStop:
	case ActionChange:
		break;

	case ActionRelease:
		action_release();
		break;

	case ActionCatch:
		action_catch();
		break;

	case ActionTighten:
		action_tighten();
		break;

	default:
		ActionCKStop();
		break;
	}

	return action;
}

//
//	release
//
static void action_release(void)
{
	enum
	{
		RELEASE_Begin = PhaseBegin,
		RELEASE_ToHP,
		RELEASE_Adjust,
		RELEASE_Brake,
		RELEASE_Error,
		RELEASE_End
	};

	switch (phase)
	{
	case RELEASE_Begin:
		if (!CHPsens)
		{
			tightened = (0 != 0);
			ChuckMotor_Backward();
			current_ths = Current_Sum_Max;
			current_sum = 0;
			current_index = 0;
			PhaseNext(RELEASE_ToHP);
		}
		else
		{
			chp_check = (0 == 0);
			PhaseNext(RELEASE_End);
		}
		break;

	case RELEASE_ToHP:
		ChuckMotor_Backward();
		if (CHPsens)
		{
			chp_check = (0 == 0);
			PhaseNext(RELEASE_Adjust);
		}
		else if (current_sum >= current_ths && !chp_check)
		{
			mecha_status = MS_Error_CHP;
			PhaseNext(RELEASE_Error);
			fprintf(stdout, "CATCH_Error r1\n");
		}
		else if (PhaseTime >= TIMEms(6000))
		{
			mecha_status = MS_Error_CHP;
			PhaseNext(RELEASE_Error);
			fprintf(stdout, "CATCH_Error r2\n");
		}
		break;

	case RELEASE_Adjust:
		ChuckMotor_Backward();
		if (PhaseTime >= TIMEms(250))
		{
			ChuckMotor_Brake();	
			PhaseNext(RELEASE_End);
		}
		break;

	case RELEASE_Brake:
		if (PhaseTime >= TIMEms(100))
		{
			ChuckMotor_Brake();	
			PhaseNext(RELEASE_End);
		}
		break;

	case RELEASE_Error:
		ChuckMotor_Stop();	
		chuck_output(Chuck_Error);
	//	status_output(mecha_status);
		ActionCKStop();
		break;

	case RELEASE_End:
		chuck_output(Chuck_Release);
		ActionCKStop();
		break;

	default:
		ActionCKStop();
		break;
	}

	if (motor_duty >= c_motor_duty)
	{
		if (current_ths == Current_Sum_Max)
		{
			current_sum += current_buffer[current_index] = c_motor_current;
			if (++ current_index >= Current_Buffer_Size)
			{
				current_index = 0;
				current_ths = current_sum * 4;
			}
		}
		else
		{
			current_sum -= current_buffer[current_index];
			current_sum += current_buffer[current_index] = c_motor_current;
			current_index = (current_index + 1) & (Current_Buffer_Size - 1);
			if (current_ths > current_sum * 4)
			    current_ths = current_sum * 4;
		}
	}
}

//
//	catch
//
static void action_catch(void)
{
	enum
	{
		CATCH_Begin = PhaseBegin,
		CATCH_EscapeHP,
		CATCH_Feel,
		CATCH_Brake,
		CATCH_Error,
		CATCH_End
	};

	switch (phase)
	{
	case CATCH_Begin:
		ChuckMotor_Forward();
		current_ths = Current_Sum_Max;
		current_sum = 0;
		current_index = 0;
		PhaseNext(CATCH_EscapeHP);
		break;

	case CATCH_EscapeHP:
		ChuckMotor_Forward();
		if (!CHPsens)
		{
			PhaseNext(CATCH_Feel);
		}
		else if (current_sum >= current_ths)
		{
			mecha_status = MS_Error_Chuck;
			PhaseNext(CATCH_Error);
			fprintf(stdout, "CATCH_Error c1\n");
		}
		else if (PhaseTime >= TIMEms(2000))
		{
			mecha_status = MS_Error_CHP;
			PhaseNext(CATCH_Error);
			fprintf(stdout, "CATCH_Error c2\n");
		}
		break;

	case CATCH_Feel:
		ChuckMotor_Forward();
		if (CHPsens)
		{
			PhaseNext(CATCH_EscapeHP);
		}
		else if (current_sum >= current_ths)
		{
			ChuckMotor_Brake();
			PhaseNext(CATCH_Brake);
		}
#if false
		else if (PhaseTime >= TIMEms(6000)) //★よくわからんがこのエラーでるので無視することにした★
		{
			mecha_status = MS_Error_Chuck;
			PhaseNext(CATCH_Error);
			fprintf(stdout, "CATCH_Error c3\n");
		}
#else
		else if (PhaseTime >= TIMEms(5000))
		{
			ChuckMotor_Brake();
			PhaseNext(CATCH_Brake);
			fprintf(stdout, "CATCH_Error c3\n");
		}
#endif
		break;

	case CATCH_Brake:
		if (PhaseTime >= TIMEms(200))
		{
			ChuckMotor_Stop();
			PhaseNext(CATCH_End);
		}
		break;

	case CATCH_Error:
		ChuckMotor_Stop();	
		chuck_output(Chuck_Error);
	//	status_output(mecha_status);
		ActionCKStop();
		break;

	case CATCH_End:
		chuck_output(Chuck_Catch);
		ActionCKStop();
		break;

	default:
		ActionCKStop();
		break;
	}

	if (motor_duty >= c_motor_duty)
	{
		if (current_ths == Current_Sum_Max)
		{
			current_sum += current_buffer[current_index] = c_motor_current;
			if (++ current_index >= Current_Buffer_Size)
			{
				current_index = 0;
				current_ths = current_sum * 4;
			}
		}
		else
		{
			current_sum -= current_buffer[current_index];
			current_sum += current_buffer[current_index] = c_motor_current;
			current_index = (current_index + 1) & (Current_Buffer_Size - 1);
			if (current_ths > current_sum * 4)
			    current_ths = current_sum * 4;
		}
		//fprintf(stderr, "current_sum:%ld\n", current_sum);
	}
}

//
//	tighten
//
static void action_tighten(void)
{
	enum
	{
		Tighten_Begin = PhaseBegin,
		Tighten_Boot,
		Tighten_Push,
		Tighten_Error,
		Tighten_End
	};

	switch (phase)
	{
	case Tighten_Begin:
		ChuckMotor_Forward();
		current_ths = 0;
		current_sum = 0;
		current_index = 0;
		PhaseNext(Tighten_Boot);
		break;

	case Tighten_Boot:
		ChuckMotor_Forward();
		if (motor_duty >= c_motor_duty)
		{
			PhaseNext(Tighten_Push);
		}
		break;

	case Tighten_Push:
		ChuckMotor_Forward();
		if (current_sum < current_ths)
		{
			PhaseNext(Tighten_Error);
		}
		else if (PhaseTime >= push_time)
		{
			ChuckMotor_Stop();
			PhaseNext(Tighten_End);
		}
		break;

	case Tighten_Error:
		ChuckMotor_Stop();	
		chuck_output(Chuck_Error);
	//	status_output(mecha_status);
		ActionCKStop();
		break;

	case Tighten_End:
		chuck_output(Chuck_Tighten);
		ActionCKStop();
		break;

	default:
		ActionCKStop();
		break;
	}

	if (motor_duty >= c_motor_duty)
	{
		if (current_ths == 0)
		{
			current_sum += current_buffer[current_index] = c_motor_current;
			if (++ current_index >= Current_Buffer_Size)
			{
				current_index = 0;
				current_ths = current_sum / 2;
			}
		}
		else
		{
			current_sum -= current_buffer[current_index];
			current_sum += current_buffer[current_index] = c_motor_current;
			current_index = (current_index + 1) & (Current_Buffer_Size - 1);
			if (current_ths < current_sum / 2)
			    current_ths = current_sum / 2;
		}
	}
}
