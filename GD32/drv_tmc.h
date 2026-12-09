#pragma once

#define MAX_SERVO (7)	//20241209

#define WRITE_FLAG     (1 << 7) /* write flag */
#define READ_FLAG      (0 << 7) /* read flag */

#define REG_GCONF          0x00
#define REG_GSTAT          0x01
#define REG_IFCNT          0x02
#define REG_SLAVECONF      0x03
#define REG_INP_OUT        0x04
#define REG_X_COMPARE      0x05
#define REG_OTP_PROG       0x06
#define REG_OTP_READ       0x07
#define REG_FACTORY_CONF   0x08
#define REG_SHORT_CONF     0x09
#define REG_DRV_CONF       0x0A
#define REG_GLOBAL_SCALER  0x0B
#define REG_OFFSET_READ    0x0C
#define REG_IHOLD_IRUN     0x10
#define REG_TPOWERDOWN     0x11
#define REG_TSTEP          0x12
#define REG_TPWMTHRS       0x13
#define REG_TCOOLTHRS      0x14
#define REG_THIGH          0x15
#define REG_RAMPMODE       0x20
#define REG_XACTUAL        0x21
#define REG_VACTUAL        0x22
#define REG_VSTART         0x23
#define REG_A1             0x24
#define REG_V1             0x25
#define REG_AMAX           0x26
#define REG_VMAX           0x27
#define REG_DMAX           0x28
#define REG_D1             0x2A
#define REG_VSTOP          0x2B
#define REG_TZEROWAIT      0x2C
#define REG_XTARGET        0x2D
#define REG_VDCMIN         0x33
#define REG_SWMODE         0x34
#define REG_RAMPSTAT       0x35
#define REG_XLATCH         0x36
#define REG_ENCMODE        0x38
#define REG_XENC           0x39
#define REG_ENC_CONST      0x3A
#define REG_ENC_STATUS     0x3B
#define REG_ENC_LATCH      0x3C
#define REG_ENC_DEVIATION  0x3D
#define REG_MSLUT0         0x60
#define REG_MSLUT1         0x61
#define REG_MSLUT2         0x62
#define REG_MSLUT3         0x63
#define REG_MSLUT4         0x64
#define REG_MSLUT5         0x65
#define REG_MSLUT6         0x66
#define REG_MSLUT7         0x67
#define REG_MSLUTSEL       0x68
#define REG_MSLUTSTART     0x69
#define REG_MSCNT          0x6A
#define REG_MSCURACT       0x6B
#define REG_CHOPCONF       0x6C
#define REG_COOLCONF       0x6D
#define REG_DCCTRL         0x6E
#define REG_DRVSTATUS      0x6F
#define REG_PWMCONF        0x70
#define REG_PWMSCALE       0x71
#define REG_PWM_AUTO       0x72
#define REG_LOST_STEPS     0x73

typedef enum servo_e {
    SERVO_1 = 0,
    SERVO_2,
    SERVO_3,
    SERVO_4,
    SERVO_5,
	SERVO_6,	//20241209
	SERVO_7		//20241209
} servo_e;

typedef enum dir_e {
    DIR_F = 0,
    DIR_R
} dir_e;

void tmc_init(void);
/* positive steps = forward, negative steps = backward */
void tmc_step(servo_e servo, int steps);
void tmc_status(uint8_t channel);
void tmc_reg_read(uint8_t channel, uint8_t reg);
bool tmc_write(uint8_t channel, uint8_t cmd, uint32_t data);
bool tmc_read(uint8_t channel, uint8_t cmd, uint8_t* stt, uint32_t* data);
uint8_t tmc_ReadWrite(uint8_t channel, uint8_t cmd);

__attribute__((always_inline)) __STATIC_INLINE void __disable_irq(void);
__attribute__((always_inline)) __STATIC_INLINE void __enable_irq(void);
