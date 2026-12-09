// chuck.h
//
//	chuck control
//
//	2011/02/02	H.Sumi
//	2012/02/04	H.Sumi
//	2014/01/09	H.Sumi
//	2016/07/28	H.Sumi
//	2021/04/22	H.Sumi
//	2024/11/27	h.sumi
//	2025/01/24	h.sumi
//

//#include "cmif.h"

enum chuck_status
{
	Chuck_Normal,
	Chuck_Release,
	Chuck_Catch,
	Chuck_Move,
	Chuck_Tighten,
	Chuck_Error,
	Chuck_Count
};

enum action
{
	ActionCKStop,
	ActionChange,
	ActionRelease,
	ActionCatch,
	ActionTighten,
	ActionCKCount
} ;

enum mecha_status
{
	MS_Normal,
	MS_Error_Default,
	MS_Error_BHP,
	MS_Error_XHP,
	MS_Error_ZHP,
	MS_Error_CHP,
	MS_Error_THP,
	MS_Error_LHP,
	MS_Error_Chuck,
	MS_Error_Trace,
	MS_Error_ACmotor,
	MS_Count
};


	//extern int c_motor_duty;
	extern int c_motor_current;
	extern enum chuck_status chuck_status;
	extern unsigned int chuck_force;

	extern enum action action;

	void c_motor_stop(void);
	void c_motor_forward(void);
	void c_motor_backward(void);
	void c_motor_brake(void);
	void chuck_reset(void);
	void chuck_initial(void);
	void chuck_force_control(unsigned int);
	void chuck_stop(void);
	void chuck_open(void);
	void chuck_release(void);
	void chuck_catch(void);
	void chuck_move(void);
	void chuck_tighten(void);
	int  chuck_time(void);
