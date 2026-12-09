#include "board.h"
#include "Testcmd.h"


/* Generic digital GPIO (ドライエッジャー)20241212
	SEN_BHP		PG13	EX13	IN
	SEN_ZHP		PG14	EX14	IN
	SEN_LHP		PA15	EX15	IN
	SEN_XLM		PD2		EX2		IN
	SEN_ACPLS	PD12	T4C1	IN
	SEN_PUMP	PF6		T10C1	IN
	SEN_FAN		PF7		T11C1	IN
	SENS_SW		PF9		----	OUT
	PUMP_SW		PG6		----	OUT
	JOG_0		PH10	T5C1	IN
	JOG_1		PH11	T5C2	IN
	DOOR_SW		PH13	----	OUT
	EMG_BTN		PI0		EX0		IN
	SEN_ZLN		PI1		EX1		IN
	AX_SW		PI2		----	OUT
	JOG_S		PI3		EX3		IN
	FAN_SW		PI4		----	OUT
	CHUCK_IN1	PI5		T8C1	OUT	チャックモータ制御
	CHUCK_IN2	PI6		T8C2	OUT	チャックモータ制御
	DIP_1		PI7		----	IN
	DIP_2		PI8		----	IN
	DIP_3		PI9		----	IN
	DIP_4		PI10	----	IN
	SEN_XHP		PI11	EX11	IN
*/


typedef struct pins_t {
    pin_names_e idx;
    uint32_t gpio;
    uint16_t pin;
    uint8_t exti_gpio;
    uint8_t exti_pin;
    int mode;
    int defval;
} pins_t;

static const pins_t pins[] = {
	//ドライエッジャー基板 20241212
	{ GPIO_DIP_1,    	GPIOI,	GPIO_PIN_7, 	EXTI_SOURCE_GPIOI,	EXTI_SOURCE_PIN7, PM_INPUT_PD,	0 },
	{ GPIO_DIP_2,    	GPIOI,	GPIO_PIN_8, 	EXTI_SOURCE_GPIOI,	EXTI_SOURCE_PIN8, PM_INPUT_PD,	0 },
	{ GPIO_DIP_3,    	GPIOI,	GPIO_PIN_9, 	EXTI_SOURCE_GPIOI,	EXTI_SOURCE_PIN9, PM_INPUT_PD,	0 },
	{ GPIO_DIP_4,    	GPIOI,	GPIO_PIN_10,	EXTI_SOURCE_GPIOI,	EXTI_SOURCE_PIN10,PM_INPUT_PD,	0 },
    { GPIO_SEN_BHP,  	GPIOG,	GPIO_PIN_13,    EXTI_SOURCE_GPIOG,	EXTI_SOURCE_PIN13,PM_INPUT,   	0 },	// ok 
    { GPIO_SEN_XHP,  	GPIOI,	GPIO_PIN_11,	EXTI_SOURCE_GPIOI,	EXTI_SOURCE_PIN11,PM_INPUT,   	0 },	// ok
    { GPIO_SEN_ZHP,  	GPIOG,	GPIO_PIN_14, 	EXTI_SOURCE_GPIOG,	EXTI_SOURCE_PIN14,PM_INPUT,   	0 },	// ok
    { GPIO_SEN_CHP,  	GPIOG,	GPIO_PIN_12,	EXTI_SOURCE_GPIOG,	EXTI_SOURCE_PIN12,PM_INPUT,   	0 },	// ok
    { GPIO_SEN_RZ,  	GPIOC,	GPIO_PIN_13,    EXTI_SOURCE_GPIOC,	EXTI_SOURCE_PIN13,PM_INPUT,   	0 },	// new
    { GPIO_SEN_LHP,  	GPIOA,	GPIO_PIN_15,	EXTI_SOURCE_GPIOA,	EXTI_SOURCE_PIN15,PM_INPUT,   	0 },	// ok
	{ GPIO_SEN_XLM,  	GPIOD,	GPIO_PIN_2, 	EXTI_SOURCE_GPIOD,	EXTI_SOURCE_PIN2, PM_INPUT,   	0 },	// V軸HP CN21 (クランプ開改め)
	{ GPIO_SEN_ZLM,  	GPIOI,	GPIO_PIN_1, 	EXTI_SOURCE_GPIOI,	EXTI_SOURCE_PIN1, PM_INPUT,   	0 },	// U軸HP CN18
	{ GPIO_SEN_ACPLS,	GPIOD,	GPIO_PIN_12,	EXTI_SOURCE_GPIOD,	EXTI_SOURCE_PIN12,PM_INPUT,   	0 },	// AC Pulse CN14
	{ GPIO_SEN_PUMP, 	GPIOF,	GPIO_PIN_6, 	0,                	0,                PM_INPUT,   	0 },	// 予備（U軸HP厚み測定上改め)
	{ GPIO_SEN_FAN,  	GPIOF,	GPIO_PIN_7, 	0,                	0,                PM_INPUT,   	0 },	// 予備（V軸HP厚み測定下改め)
	{ GPIO_JOG_0,    	GPIOH,	GPIO_PIN_10,	EXTI_SOURCE_GPIOH,	EXTI_SOURCE_PIN10,PM_INPUT,   	0 },
	{ GPIO_JOG_1,    	GPIOH,	GPIO_PIN_11,	EXTI_SOURCE_GPIOH,	EXTI_SOURCE_PIN11,PM_INPUT,   	0 },
	{ GPIO_JOG_S,    	GPIOI,	GPIO_PIN_3, 	EXTI_SOURCE_GPIOI,	EXTI_SOURCE_PIN3, PM_INPUT,   	0 },
	{ GPIO_EMG_BTN,  	GPIOI,	GPIO_PIN_0, 	EXTI_SOURCE_GPIOI,	EXTI_SOURCE_PIN0, PM_INPUT,   	0 },
	{ GPIO_LEDOUT0,  	GPIOD,  GPIO_PIN_13,	0,                	0,                PM_OUTPUT,  	1 },	//基板のLED 赤
	{ GPIO_LEDOUT1,  	GPIOG,  GPIO_PIN_3, 	0,                	0,                PM_OUTPUT,  	1 },	//基板のLED 青
	{ GPIO_SENS_SW,  	GPIOF,	GPIO_PIN_9, 	0,                	0,                PM_OUTPUT,  	0 },	//センサー   0=有効, 1=無効
	{ GPIO_ENC_SW,   	GPIOC,  GPIO_PIN_14,	0,                	0,                PM_OUTPUT,  	0 },	//エンコーダ 1=有効, 0=無効
	{ GPIO_PUMP_SW,  	GPIOG,	GPIO_PIN_6, 	0,                	0,                PM_OUTPUT,  	0 },
	{ GPIO_DOOR_SW,  	GPIOH,	GPIO_PIN_13,	0,                	0,                PM_OUTPUT,  	0 },
	{ GPIO_AX_SW,    	GPIOI,	GPIO_PIN_2, 	0,                	0,                PM_OUTPUT,  	0 },
	{ GPIO_FAN_SW,   	GPIOI,	GPIO_PIN_4, 	0,                	0,                PM_OUTPUT,  	0 },
	{ GPIO_CHUCK_IN1,	GPIOI,	GPIO_PIN_5, 	0,                	0,                PM_OUTPUT,  	0 },
	{ GPIO_CHUCK_IN2,	GPIOI,	GPIO_PIN_6, 	0,                	0,                PM_OUTPUT,  	0 },
	{ GPIO_RS_REDE,  	GPIOB,	GPIO_PIN_15,	0,                	0,                PM_OUTPUT,  	0 },	//RS-485 Tx/Rx Enable
};

static const int pins_count = ARRAY_SIZE(pins);

void digital_init(void)
{
    int i;

    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_GPIOB);
    rcu_periph_clock_enable(RCU_GPIOD);
    rcu_periph_clock_enable(RCU_GPIOF);
    rcu_periph_clock_enable(RCU_GPIOG);
    rcu_periph_clock_enable(RCU_GPIOH);
    rcu_periph_clock_enable(RCU_GPIOI);
    /* for EXTI */
    rcu_periph_clock_enable(RCU_SYSCFG);

    for (i = 0; i < pins_count; i++) {
        uint32_t mode = 0;
        uint32_t pu = GPIO_PUPD_NONE;

        /* sanity check */
        if (pins[i].idx != i) {
            while(1);
        }

        if (pins[i].mode & PM_INPUT)
            mode = GPIO_MODE_INPUT;
        if (pins[i].mode & PM_INPUT_PU)
            pu = GPIO_PUPD_PULLUP;
        if (pins[i].mode & PM_INPUT_PD)
            pu = GPIO_PUPD_PULLDOWN;
        if (pins[i].mode & PM_OUTPUT) {
            digital_write(i, pins[i].defval);
            mode = GPIO_MODE_OUTPUT;
            pu = GPIO_PUPD_NONE;
            gpio_output_options_set(pins[i].gpio, GPIO_OTYPE_PP, GPIO_OSPEED_2MHZ, pins[i].pin);
        }
        gpio_mode_set(pins[i].gpio, mode, pu, pins[i].pin);
    }
}

void digital_write(pin_names_e pin, int value)
{
    if (pin >= PINS_MAX)
        return;

    gpio_bit_write(pins[pin].gpio, pins[pin].pin, value ? SET : RESET);
}

int digital_read(pin_names_e pin)
{
    if (pin >= PINS_MAX)
        return 0;

    return gpio_input_bit_get(pins[pin].gpio, pins[pin].pin);
}

void digital_toggle(pin_names_e pin)
{
    if (pin >= PINS_MAX)
        return;

    gpio_bit_toggle(pins[pin].gpio, pins[pin].pin);
}

typedef struct exti_cb_data_t {
    digital_interrupt_cb cb;
    void *param;
    exti_line_enum line;
} exti_cb_data_t;

static exti_cb_data_t exti_callbacks[16] = { 0, };

/*
    Attach EXTI line to:
    GPIOx PINy -> LINEy
*/
bool digital_interrupt_attach(pin_names_e pin, exti_trig_type_enum trigger, digital_interrupt_cb cb, void *param)
{
    uint8_t irqn = 0;
    uint32_t line = BIT(pins[pin].exti_pin);

    /* cannot attach EXTI to this pin (no configuration) */
    if (!pins[pin].exti_gpio)
        return false;

    switch (line) {
        case EXTI_0:
            irqn = EXTI0_IRQn;
            break;
        case EXTI_1:
            irqn = EXTI1_IRQn;
            break;
        case EXTI_2:
            irqn = EXTI2_IRQn;
            break;
        case EXTI_3:
            irqn = EXTI3_IRQn;
            break;
        case EXTI_4:
            irqn = EXTI4_IRQn;
            break;
        case EXTI_10:
        case EXTI_11:
        case EXTI_12:
        case EXTI_13:
        case EXTI_14:
        case EXTI_15:
            irqn = EXTI10_15_IRQn;
            break;
        default:
            break;
    }

    if (irqn == 0)
        return false;

    /* save the callback */
    exti_callbacks[pins[pin].exti_pin].cb = cb;
    exti_callbacks[pins[pin].exti_pin].param = param;

    if (cb) {
        /* configure exti and enable line interrupt */
        syscfg_exti_line_config(pins[pin].exti_gpio, pins[pin].exti_pin);
        exti_init(line, EXTI_INTERRUPT, trigger);
        exti_interrupt_flag_clear(line);
        exti_interrupt_enable(line);
        nvic_irq_enable(irqn, 0xF, 0xF);
    } else {
        /* empty callback clears the line interrupt */
        exti_interrupt_disable(line);
    }

    return true;
}

static void exti_irq_callback(uint8_t line)
{
    if (exti_callbacks[line].cb)
        exti_callbacks[line].cb(exti_callbacks[line].param);
}

void EXTI0_IRQHandler(void)
{
    exti_interrupt_flag_clear(EXTI_0);
    exti_irq_callback(0);
}

void EXTI1_IRQHandler(void)
{
    exti_interrupt_flag_clear(EXTI_1);
    exti_irq_callback(1);
}

void EXTI2_IRQHandler(void)
{
    exti_interrupt_flag_clear(EXTI_2);
    exti_irq_callback(2);
}

#ifdef JOG_S_INTR
//JOG SWの割り込みを使う
void EXTI3_IRQHandler(void)
{
    exti_interrupt_flag_clear(EXTI_3);
    exti_irq_callback(3);
}
#endif

void EXTI10_15_IRQHandler(void)
{
    if (exti_interrupt_flag_get(EXTI_10)) {
        exti_interrupt_flag_clear(EXTI_10);
        exti_irq_callback(10);
    } else if (exti_interrupt_flag_get(EXTI_11)) {
        exti_interrupt_flag_clear(EXTI_11);
        exti_irq_callback(11);
    } else if (exti_interrupt_flag_get(EXTI_12)) {
        exti_interrupt_flag_clear(EXTI_12);
        exti_irq_callback(12);
    } else if (exti_interrupt_flag_get(EXTI_13)) {
        exti_interrupt_flag_clear(EXTI_13);
        exti_irq_callback(13);
    } else if (exti_interrupt_flag_get(EXTI_14)) {
        exti_interrupt_flag_clear(EXTI_14);
        exti_irq_callback(14);
    } else if (exti_interrupt_flag_get(EXTI_15)) {
        exti_interrupt_flag_clear(EXTI_15);
        exti_irq_callback(15);
    }
}
