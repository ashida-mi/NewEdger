// zix2024.h
//

#ifndef _ZIX2024_H_
#define	_ZIX2024_H_

#include "board.h"

#define	GPIOA_SEN_LHP  	15
#define	GPIOA_X1_SW    	10
#define	GPIOA_X2_SW    	11
#define	GPIOB_RS_REDE  	15
#define	GPIOC_ENC_RZ   	13
#define	GPIOC_ENC_SW   	14
#define	GPIOD_SEN_XLM  	2
#define	GPIOD_SEN_ACPLS	12
#define	GPIOD_LEDOUT0  	13
#define	GPIOF_SEN_PUMP 	6
#define	GPIOF_SEN_FAN  	7
#define	GPIOF_SENS_SW  	9
#define	GPIOG_LEDOUT1  	3
#define	GPIOG_PUMP_SW	6
#define	GPIOG_SEN_CHP  	(12-8)	// >> 8bit
#define	GPIOG_SEN_BHP  	(13-8)	// >> 8bit
#define	GPIOG_SEN_ZHP  	(14-8)	// >> 8bit
#define	GPIOH_JOG_0    	10
#define	GPIOH_JOG_1    	11
#define	GPIOH_DOOR_SW 	13
#define	GPIOI_EMG_BTN  	0
#define	GPIOI_SEN_ZLM  	1
#define	GPIOI_AC_SW    	2
#define	GPIOI_JOG_S    	3
#define	GPIOI_FAN_SW   	4
#define	GPIOI_CHUCK_IN1	5
#define	GPIOI_CHUCK_IN2	6
#define	GPIOI_DIP_1    	7
#define	GPIOI_DIP_2    	8
#define	GPIOI_DIP_3    	9
#define	GPIOI_DIP_4    	10
#define	GPIOI_SEN_XHP	11

//#define	LCMotor		dummy

#define	DIPswitch          	((GPIO_ISTAT(GPIOI) >> GPIOI_DIP_1) & 0xF)
#define	SensorLED_off()	   	( GPIO_OCTL(GPIOF) |=  (1 << GPIOF_SENS_SW))
#define	SensorLED_on() 	   	( GPIO_OCTL(GPIOF) &= ~(1 << GPIOF_SENS_SW))
#define	Sensor_Disabled	   	((GPIO_OCTL(GPIOF) &   (1 << GPIOF_SENS_SW)) != 0)
#define	Sensor_Enabled 	   	((GPIO_OCTL(GPIOF) &   (1 << GPIOF_SENS_SW)) == 0)
#define	DoorLED_off()      	( GPIO_OCTL(GPIOH) |=  (1 << GPIOH_DOOR_SW))
#define	DoorLED_on()       	( GPIO_OCTL(GPIOH) &= ~(1 << GPIOH_DOOR_SW))
#define	Door_Disabled      	((GPIO_OCTL(GPIOH) &   (1 << GPIOH_DOOR_SW)) != 0)
#define	Door_Enabled       	((GPIO_OCTL(GPIOH) &   (1 << GPIOH_DOOR_SW)) == 0)
#define	Encoder_off()      	( GPIO_OCTL(GPIOC) &= ~(1 << GPIOC_ENC_SW))
#define	Encoder_on()       	( GPIO_OCTL(GPIOC) |=  (1 << GPIOC_ENC_SW))
#define	Encoder_Disabled   	((GPIO_OCTL(GPIOC) &   (1 << GPIOC_ENC_SW)) == 0)
#define	Encoder_Enabled    	((GPIO_OCTL(GPIOC) &   (1 << GPIOC_ENC_SW)) != 0)
#define	ACmotor_Disable()  	( GPIO_OCTL(GPIOI) &= ~(1 << GPIOI_AC_SW))
#define	ACmotor_Enable()   	( GPIO_OCTL(GPIOI) |=  (1 << GPIOI_AC_SW))
#define	ACmotor_Disabled   	((GPIO_OCTL(GPIOI) &   (1 << GPIOI_AC_SW)) == 0)
#define	ACmotor_Enabled    	((GPIO_OCTL(GPIOI) &   (1 << GPIOI_AC_SW)) != 0)
#define	ACmotor_Reset_off()	( GPIO_OCTL(GPIOA) &= ~(1 << GPIOA_X1_SW))
#define	ACmotor_Reset_on() 	( GPIO_OCTL(GPIOA) |=  (1 << GPIOA_X1_SW))
#define	Pump_off()         	( GPIO_OCTL(GPIOG) &= ~(1 << GPIOG_PUMP_SW))
#define	Pump_on()          	( GPIO_OCTL(GPIOG) |=  (1 << GPIOG_PUMP_SW))
#define	Fan_off()  	   	( GPIO_OCTL(GPIOI) &= ~(1 << GPIOI_FAN_SW))
#define	Fan_on()  	   	( GPIO_OCTL(GPIOI) |=  (1 << GPIOI_FAN_SW))

#define	BHPsensor	((pos_sensor >> GPIOG_SEN_BHP) & 1)
#define	XHPsensor	((pos_sensor >> GPIOI_SEN_XHP) & 1)
#define	ZHPsensor	((pos_sensor >> GPIOG_SEN_ZHP) & 1)
#define	CHPsensor	((pos_sensor >> GPIOG_SEN_CHP) & 1)
#define	RHPsensor	((pos_sensor >> GPIOC_ENC_RZ)  & 1)
#define	LHPsensor	((pos_sensor >> GPIOA_SEN_LHP) & 1)
#define	ACPsensor	((GPIO_ISTAT(GPIOD) >> GPIOD_SEN_ACPLS) & 1)

#define	BHPsens	((pos_sensor & (1 << GPIOG_SEN_BHP)) == 0)
#define	XHPsens	((pos_sensor & (1 << GPIOI_SEN_XHP)) == 0)
#define	ZHPsens	((pos_sensor & (1 << GPIOG_SEN_ZHP)) == 0)
#define	CHPsens	((pos_sensor & (1 << GPIOG_SEN_CHP)) == 0)
#define	RHPsens	((pos_sensor & (1 << GPIOC_ENC_RZ))  == 0)
#define	LHPsens	((pos_sensor & (1 << GPIOA_SEN_LHP)) == 0)

#if	0 != 0
#define	EncoderR        	((short)TIMER_CNT(TIMER1))
#define	EncoderL        	((short)TIMER_CNT(TIMER2))
#define	EncoderR_Clear()	(TIMER_CNT(TIMER1) = 0)
#define	EncoderL_Clear() 	(TIMER_CNT(TIMER2) = 0)
#define	EncoderB_Clear()	(dummy = 0)
#define	EncoderR_Set(c) 	(TIMER_CNT(TIMER1)=0-c)
#define	EncoderL_Set(c) 	(TIMER_CNT(TIMER2)=c)
#else
#define	EncoderR        	(0 - enc_getval(ENC_R))
#define	EncoderL        	enc_getval(ENC_L)
#define	EncoderR_Clear()	enc_setval(ENC_R, 0)
#define	EncoderL_Clear() 	enc_setval(ENC_L, 0)
#define	EncoderB_Clear()	(dummy = 0)
#define	EncoderR_Set(c) 	enc_setval(ENC_R, c)
#define	EncoderL_Set(c) 	enc_setval(ENC_L, c)
#endif

#define	ChuckMotor_Stop()    	(GPIO_OCTL(GPIOI) =  GPIO_OCTL(GPIOI) & ~((1 << GPIOI_CHUCK_IN1)  | (1 << GPIOI_CHUCK_IN2)))
#define	ChuckMotor_Forward() 	(GPIO_OCTL(GPIOI) = (GPIO_OCTL(GPIOI) &  ~(1 << GPIOI_CHUCK_IN1)) | (1 << GPIOI_CHUCK_IN2))
#define	ChuckMotor_Backward()	(GPIO_OCTL(GPIOI) = (GPIO_OCTL(GPIOI) &  ~(1 << GPIOI_CHUCK_IN2)) | (1 << GPIOI_CHUCK_IN1))
#define	ChuckMotor_Brake()   	(GPIO_OCTL(GPIOI) =  GPIO_OCTL(GPIOI) |  ((1 << GPIOI_CHUCK_IN1)  | (1 << GPIOI_CHUCK_IN2)))

//
//	当該基板のモータドライバは電流制御の方法が違うので、
//	SH2A時代の基板の電流制御ルーチンは無用になる。
//	以下はコンパイルエラーを回避するためのダミー
//
//	Bmotor_Current          	dummy
#define	Bmotor_Current_Disable()	(dummy = 0)
#define	Bmotor_Current_Enable() 	(dummy = 0)
//	Xmotor_Current          	dummy
#define	Xmotor_Current_Disable()	(dummy = 0)
#define	Xmotor_Current_Enable() 	(dummy = 0)
//	Zmotor_Current          	dummy
#define	Zmotor_Current_Disable()	(dummy = 0)
#define	Zmotor_Current_Enable() 	(dummy = 0)

//
//	チャックモータドライバは不明なので
//	とりあえずコンパイルエラーを回避するためのダミー
//
#define	Cmotor_Duty             	dummy
#define	Cmotor_Chopper_Disable()	(0 != 0)
#define	Cmotor_Chopper_Enable() 	(0 != 0)
#define	Cmotor_AD_Disable()     	nop()
#define	Cmotor_AD_Enable()      	nop()
#define	Cmotor_Current          	adc_getvalue(ADC_CHUCK)

//
//	コンパイルを通すためのダミー
//
#define	LEDbinary	*((volatile unsigned char *)0)
#define LCD_data	(*(volatile unsigned char *)0) 
#define DebugPort	(*(volatile unsigned char *)0) 
#define	Interrupt_Disable()	nop()
#define	Interrupt_Enable()	nop()
#define	Interrupt_Priority_MechaTimer	2
#define	Interrupt_Priority_ACmotor	1
#define	Interrupt_Priority_ACmotorPulse	2
#define	adc_stop()	(dummy = 0)
#define	adc_start()	(dummy = 1)

#endif