#pragma once

typedef enum pin_names_e {
	GPIO_DIP_1,
	GPIO_DIP_2,
	GPIO_DIP_3,
	GPIO_DIP_4,
	GPIO_SEN_BHP,
	GPIO_SEN_XHP,
	GPIO_SEN_ZHP,
	GPIO_SEN_CHP,
	GPIO_SEN_RZ,
	GPIO_SEN_LHP,
	GPIO_SEN_XLM,
	GPIO_SEN_ZLM,
	GPIO_SEN_ACPLS,
	GPIO_SEN_PUMP,
	GPIO_SEN_FAN,
	GPIO_JOG_0,
	GPIO_JOG_1,
	GPIO_JOG_S,
	GPIO_EMG_BTN,
	GPIO_LEDOUT0,
	GPIO_LEDOUT1,
	GPIO_SENS_SW,
	GPIO_ENC_SW,
	GPIO_PUMP_SW,
	GPIO_DOOR_SW,
	GPIO_AX_SW,
	GPIO_FAN_SW,
	GPIO_CHUCK_IN1,
	GPIO_CHUCK_IN2,
	GPIO_RS_REDE,
	PINS_MAX
} pin_names_e;

typedef enum pin_mode_e {
    PM_OUTPUT = 1 << 0,
    PM_INPUT = 1 << 1,
    PM_INPUT_PU = 1 << 2,
    PM_INPUT_PD = 1 << 3,
} pin_mode_e;    

typedef enum pin_state_e {
    LOW = 0,
    HIGH
} pin_state_e;

typedef void (* digital_interrupt_cb)(void *param);

void digital_init(void);
void digital_write(pin_names_e pin, int value);
int digital_read(pin_names_e pin);
void digital_toggle(pin_names_e pin);
bool digital_interrupt_attach(pin_names_e pin, exti_trig_type_enum trigger, digital_interrupt_cb cb, void *param);
