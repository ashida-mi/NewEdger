#include "board.h"
#include "TMC2130.h"
#include "MyFunc.h"
#include "motor.h"
#include "mecha.h"
#include "Testcmd.h"
//#include "core_cmFunc.h"

//	DebugPrint	no_print

/* Trinamic drivers (SPI) and GPIO/EXTI

    SPI Bus
    PA5     SPI1_CLK    AF5
    PA7     SPI1_MOSI   AF5
    PB4     SPI1_MISO   AF5

    Chip Selects
    PE2     TMC_CS1
    PE3     TMC_CS2
    PE4     TMC_CS3
    PE5     TMC_CS4
    PE6     TMC_CS5
	PD6     TMC_CS6	@
	PD7     TMC_CS7 @

    Diagnostic inputs (EXTI)
    PD4     TMC_DIAG1
    PD4     TMC_DIAG2
    PD4     TMC_DIAG3
    PD4     TMC_DIAG4
    PD4     TMC_DIAG5
	PD4     TMC_DIAG6
	PD4     TMC_DIAG7

    Steps (Bit-banded GPIO?)
    PB0     TMC_STEP1
    PB1     TMC_STEP2
    PB8     TMC_STEP3 @
    PB9     TMC_STEP4 @
    PB12    TMC_STEP5 @
	PB13    TMC_STEP6 @
	PB14    TMC_STEP7 @

    Dirs (Bit-banded GPIO?)
    PC0     TMC_DIR1
    PC1     TMC_DIR2
    PC4     TMC_DIR3
    PC5     TMC_DIR4
    PC8     TMC_DIR5 @
	PC9     TMC_DIR6 @
	PC12    TMC_DIR7 @

    TIM1 (master clock for steps?)
    PA8     (unused)

*/

////重複していたので削除
//#define	L_MOTOR	0	// CN14 19-22
//#define	T_MOTOR	1	// CN14 23-26
//#define	X_MOTOR	2	// CN22 3-6
//#define	Z_MOTOR	3	// CN23 3-6
//#define	B_MOTOR	4	// CN10 7-10
//#define	S_MOTOR	5	// CN13 3-6
//#define	V_MOTOR	6	// CN13 7-10
//// VモータードライバでXモーターを駆動する。
//#undef	X_MOTOR
//#define	X_MOTOR	V_MOTOR
//// SモータードライバでZモーターを駆動する。
//#undef	Z_MOTOR
//#define	Z_MOTOR	S_MOTOR

extern int StallCounter;

#define WRITE_FLAG     (1 << 7) /* write flag */
#define READ_FLAG      (0 << 7) /* read flag */
#define REG_GCONF      0x00
#define REG_GSTAT      0x01
#define REG_IHOLD_IRUN 0x10
#define REG_CHOPCONF   0x6C
#define REG_COOLCONF   0x6D
#define REG_DCCTRL     0x6E
#define REG_DRVSTATUS  0x6F

#if 0
static const int32_t tmc1_reset[128] = { 0, };
#endif

typedef struct tmc_diag_pins_t {
    uint32_t gpio;
    uint16_t pin;
    uint8_t exti_gpio;
    uint8_t exti_pin;
} tmc_diag_pins_t;

typedef struct tmc_pins_t {
    uint32_t gpio;
    uint16_t pin;
} tmc_pins_t;

static const tmc_diag_pins_t tmc_diag_pins[] = {
    { GPIOD,    GPIO_PIN_4,     EXTI_SOURCE_GPIOD,  EXTI_SOURCE_PIN4 },     /* TMC_DIAG1 20241209 */
	{ GPIOD,    GPIO_PIN_4,     EXTI_SOURCE_GPIOD,  EXTI_SOURCE_PIN4 },     /* TMC_DIAG2 20241209 */
	{ GPIOD,    GPIO_PIN_4,     EXTI_SOURCE_GPIOD,  EXTI_SOURCE_PIN4 },     /* TMC_DIAG3 20241209 */
	{ GPIOD,    GPIO_PIN_4,     EXTI_SOURCE_GPIOD,  EXTI_SOURCE_PIN4 },     /* TMC_DIAG4 20241209 */
	{ GPIOD,    GPIO_PIN_4,     EXTI_SOURCE_GPIOD,  EXTI_SOURCE_PIN4 },     /* TMC_DIAG5 20241209 */
	{ GPIOD,    GPIO_PIN_4,     EXTI_SOURCE_GPIOD,  EXTI_SOURCE_PIN4 },     /* TMC_DIAG6 20241209 */
	{ GPIOD,    GPIO_PIN_4,     EXTI_SOURCE_GPIOD,  EXTI_SOURCE_PIN4 },     /* TMC_DIAG7 20241209 */
};

static const tmc_pins_t tmc_pins[] = {
    { GPIOE,    GPIO_PIN_2 },   /* TMC_CS1 */
    { GPIOE,    GPIO_PIN_3 },   /* TMC_CS2 */
    { GPIOE,    GPIO_PIN_4 },   /* TMC_CS3 */
    { GPIOE,    GPIO_PIN_5 },   /* TMC_CS4 */
    { GPIOE,    GPIO_PIN_6 },   /* TMC_CS5 */
	{ GPIOD,    GPIO_PIN_6 },   /* TMC_CS6  */
	{ GPIOD,    GPIO_PIN_7 },   /* TMC_CS7  */

    { GPIOB,    GPIO_PIN_0 },   /* TMC_STEP1 */
    { GPIOB,    GPIO_PIN_1 },   /* TMC_STEP2 */
	{ GPIOB,    GPIO_PIN_8  },  /* TMC_STEP3 	X motor	*/
	{ GPIOB,    GPIO_PIN_9  },  /* TMC_STEP4 	Z motor	*/
	{ GPIOB,    GPIO_PIN_12 },  /* TMC_STEP5  */
	{ GPIOB,    GPIO_PIN_13 },  /* TMC_STEP6  */
	{ GPIOB,    GPIO_PIN_14 },  /* TMC_STEP7  */

    { GPIOC,    GPIO_PIN_0 },   /* TMC_DIR1 */
    { GPIOC,    GPIO_PIN_1 },   /* TMC_DIR2 */
    { GPIOC,    GPIO_PIN_4 },   /* TMC_DIR3 	X motor	*/
    { GPIOC,    GPIO_PIN_5 },   /* TMC_DIR4 	Z motor	*/
	{ GPIOC,    GPIO_PIN_8 },   /* TMC_DIR5  */
	{ GPIOC,    GPIO_PIN_9 },   /* TMC_DIR6  */
	{ GPIOC,    GPIO_PIN_12},   /* TMC_DIR7  */
};

typedef struct tmc_stepdata_t {
    /* direction and step bits to control inside IRQ */
    uint16_t dir_bits;
    uint16_t step_bits;

    /* currently remaining steps to do */
    uint32_t steps[MAX_SERVO];

    bool data_ready;

} tmc_stepdata_t;

static const uint32_t dir_shifts[MAX_SERVO] = { 0, 1, 4, 5, 9 };
static const uint32_t step_shifts[MAX_SERVO] = { 0, 1, 12, 13, 14 };
static tmc_stepdata_t stepdata;

static uint16_t tmc_spi_transaction(uint16_t data)
{
    while (spi_i2s_flag_get(SPI0, SPI_FLAG_TBE) == RESET);
    spi_i2s_data_transmit(SPI0, data);
    while (spi_i2s_flag_get(SPI0, SPI_FLAG_RBNE) == RESET);
    return spi_i2s_data_receive(SPI0);
}

/// <summary>
/// 
/// </summary>
/// <param name="channel"></param>
static void tmc_cs_low(uint8_t channel)
{
    gpio_bit_reset(tmc_pins[channel].gpio, tmc_pins[channel].pin);	// 20241209
}

static void tmc_cs_high(uint8_t channel)
{
    gpio_bit_set(tmc_pins[channel].gpio, tmc_pins[channel].pin);	// 20241209
}

/* API for TMC2130 driver to access SPI */
void tmc2130_readWriteArray(uint8_t channel, uint8_t *data, size_t length)
{
    size_t i;

    /* We have 0..4 = 5 devices */
	if (channel > 6 || !data || length == 0)	//20241209
			return;

    tmc_cs_low(channel);
    for (i = 0; i < length; i++)
        data[i] = (uint8_t)tmc_spi_transaction(data[i]);
    tmc_cs_high(channel);
}

bool tmc_write(uint8_t channel, uint8_t cmd, uint32_t data) //ashida
{
	uint32_t rv1 = 0;
	uint32_t rv2 = 0;	//読み出してみる…
	uint8_t stt1 = 0;
	uint8_t stt2 = 0;
	uint8_t _cmd  = cmd & 0x7f;

    /* We have 0..4 = 5 devices */
 //   if (channel > 6)  return false;

    tmc_cs_low(channel);
	stt1 = tmc_spi_transaction(cmd);
	rv1  = tmc_spi_transaction((data >> 24UL) & 0xFF);
	rv1 <<= 8;
	rv1 |= tmc_spi_transaction((data >> 16UL) & 0xFF);
	rv1 <<= 8;
	rv1 |= tmc_spi_transaction((data >> 8UL) & 0xFF);
	rv1 <<= 8;
	rv1 |= tmc_spi_transaction((data >> 0UL) & 0xFF);
    tmc_cs_high(channel);

	tmc_cs_low(channel);
	stt2 = tmc_spi_transaction(cmd);
	rv2  = tmc_spi_transaction((data >> 24UL) & 0xFF);
	rv2 <<= 8;
	rv2 |= tmc_spi_transaction((data >> 16UL) & 0xFF);
	rv2 <<= 8;
	rv2 |= tmc_spi_transaction((data >> 8UL) & 0xFF);
	rv2 <<= 8;
	rv2 |= tmc_spi_transaction((data >> 0UL) & 0xFF);
	tmc_cs_high(channel);

	//読み出してみる…
//	fprintf(stderr, "[WRITE] ch:%d, cmd:%02X, stt:%02X,%02X data:%08X,%08X\n", channel, _cmd, stt1, stt2, (uint32_t)rv1, (uint32_t)rv2 );
//	fprintf(stderr, "[WRITE] ch:%d, cmd:%02X, stt:%02X, data:%08X\n", channel, _cmd, stt2, (uint32_t)rv2);

    return true;
}

bool tmc_read(uint8_t channel, uint8_t cmd, uint8_t *stt, uint32_t *data)
{
    uint32_t rv = 0;
 //	tmc_write(channel, cmd, 0UL);
    tmc_cs_low(channel);
    tmc_spi_transaction(cmd);
    tmc_spi_transaction(0x00);
    tmc_spi_transaction(0x00);
    tmc_spi_transaction(0x00);
    tmc_spi_transaction(0x00);
    tmc_cs_high(channel);

    tmc_cs_low(channel);
    *stt = tmc_spi_transaction(cmd);
    rv = tmc_spi_transaction(0x00);
    rv <<= 8;
    rv |= tmc_spi_transaction(0x00);
    rv <<= 8;
    rv |= tmc_spi_transaction(0x00);
    rv <<= 8;
    rv |= tmc_spi_transaction(0x00);
    tmc_cs_high(channel);
    *data = rv;
    return true;
}


void tmc_init(void)
{
    int i;
    spi_parameter_struct spi_init_struct;
    timer_parameter_struct timer_initpara;

    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_GPIOB);
    rcu_periph_clock_enable(RCU_GPIOC);
    rcu_periph_clock_enable(RCU_GPIOD);
    rcu_periph_clock_enable(RCU_GPIOE);
    rcu_periph_clock_enable(RCU_GPIOF);
    rcu_periph_clock_enable(RCU_GPIOG);
    rcu_periph_clock_enable(RCU_GPIOH);
    rcu_periph_clock_enable(RCU_SYSCFG); /* EXTI */

    rcu_periph_clock_enable(RCU_SPI0);

    /* configure GPIO */
    for (i = 0; i < ARRAY_SIZE(tmc_pins); i++) {
        gpio_bit_reset(tmc_pins[i].gpio, tmc_pins[i].pin);
        gpio_output_options_set(tmc_pins[i].gpio, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, tmc_pins[i].pin);
        gpio_mode_set(tmc_pins[i].gpio, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, tmc_pins[i].pin);
    }

	//TMCのCSを全部HIGHに ★★★これはめっちゃ大事★★★
	for (i = 0; i < 7; i++) {
		tmc_cs_high(i);
	}

#if true 
    //DIAG割り込み ***PD4に集約*** ///////////
    /* configure EXTI for DIAG signal */
    /* Configure GPIO pin as input */
    gpio_mode_set(GPIOD, GPIO_MODE_INPUT, GPIO_PUPD_PULLDOWN, GPIO_PIN_4);

    /* Configure EXTI */
    syscfg_exti_line_config(EXTI_SOURCE_GPIOD, EXTI_SOURCE_PIN4);
    /* TODO check which trigger direction for TMC */
    exti_init(EXTI_4, EXTI_INTERRUPT, EXTI_TRIG_RISING);
 //	exti_init(EXTI_4, EXTI_INTERRUPT, EXTI_TRIG_FALLING);
    exti_interrupt_flag_clear(EXTI_4);
    exti_interrupt_enable(EXTI_4);

    /* TODO check IRQ priority */
    nvic_irq_enable(EXTI4_IRQn, 0xF, 0xF);
#endif

    /* configure SPI for comms */
    /* SCK(PA5), MOSI(PA7) */
    gpio_af_set(GPIOA, GPIO_AF_5, GPIO_PIN_5 | GPIO_PIN_7);
    gpio_mode_set(GPIOA, GPIO_MODE_AF, GPIO_PUPD_NONE, GPIO_PIN_5 | GPIO_PIN_7);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_5 | GPIO_PIN_7);
    /* MISO(PB4) */
    gpio_af_set(GPIOB, GPIO_AF_5, GPIO_PIN_4);
    gpio_mode_set(GPIOB, GPIO_MODE_AF, GPIO_PUPD_NONE, GPIO_PIN_4);
    gpio_output_options_set(GPIOB, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_4);

    spi_init_struct.trans_mode = SPI_TRANSMODE_FULLDUPLEX;
    spi_init_struct.device_mode = SPI_MASTER;
    spi_init_struct.frame_size = SPI_FRAMESIZE_8BIT;
    spi_init_struct.clock_polarity_phase = SPI_CK_PL_HIGH_PH_2EDGE; /* SPI Mode 3 */
    spi_init_struct.nss = SPI_NSS_SOFT;
    spi_init_struct.prescale = SPI_PSC_256;
    spi_init_struct.endian = SPI_ENDIAN_MSB;
    spi_init(SPI0, &spi_init_struct);
    spi_enable(SPI0);
}

static void tmc_setdir(servo_e servo, int dir)
{
    switch (dir) {
        case DIR_F:
            CLEAR_BIT(stepdata.dir_bits, dir_shifts[servo]);
            break;
        case DIR_R:
            SET_BIT(stepdata.dir_bits, dir_shifts[servo]);
            break;
    }
}

void tmc_step(servo_e servo, int steps)
{
    if (steps > 0) {
        tmc_setdir(servo, DIR_F);
    } else {
        tmc_setdir(servo, DIR_R);
        steps = -steps;
    }

    /* atomically update steps count */
    __disable_irq();
    stepdata.steps[servo] = (uint32_t)steps * 100;
    __enable_irq();

    /* ready to update */
    stepdata.data_ready = true;
}

void tmc_status(uint8_t channel)
{
	uint8_t stt = 0;
	uint32_t data = 0;
	tmc_read(channel, REG_GSTAT, &stt, &data);
//	tmc_read(channel, REG_DRVSTATUS, &stt, &data);
	fprintf(stderr, "CH:%d, Stt:%02X, Data:%08X\n", channel, stt,(uint32_t)data);
}


void tmc_reg_read(uint8_t channel, uint8_t reg)
{
	uint8_t stt = 0;
	uint32_t data = 0;
	tmc_read(channel, reg, &stt, &data);
	fprintf(stderr, "CH:%d, Reg:%02X, Stt:%02X, Data:%08X\n", channel, reg, stt, (uint32_t)data);
}



// 2025/05/08 追加ここから
/// <summary>
/// TMC2130 DIAG割り込みの処理
/// </summary>
static void tmc_diag_callback(void)
{
    uint8_t stt, motor;
    uint32_t data;
    //	fprintf(stdout, "\n<<<<< TMC DIAG ON >>>>>>\n");
#if false
    motor = T_MOTOR; //T軸だけ調べる
    tmc_read(motor, REG_DRVSTATUS, &stt, &data);
    if (stt & 0x0f) {
        //	fprintf(stdout, "Motor:%d Stt:[%02X] ", motor, stt);
        if (stt & 0x01) {
            fprintf(stdout, "[reset flg]\n");
            tmc_read(motor, REG_GSTAT, &stt, &data);	//clear by reading GSTAT
            //	tmc_write(motor, WRITE_FLAG | REG_CHOPCONF, 0x00000000);	//★TOFF=0★ モータ無効に
        }
        if (stt & 0x02) {
            fprintf(stdout, "[driver error]\n");
            tmc_read(motor, REG_GSTAT, &stt, &data);	//clear by reading GSTAT
            //	tmc_write(motor, WRITE_FLAG | REG_CHOPCONF, 0x00000000);	//★TOFF=0★ モータ無効に
        }
        if (stt & 0x04) {
            //	uint32_t sg_result = data & 0x000003ff;
            fprintf(stdout, "[STALL] data:%08X\n", data);
            //	actionStop(); //Aモータ止める
            StallCounter = true;
        }
        if (stt & 0x08) {
            fprintf(stdout, "[Stand Still]\n");
        }
    }
#else //Stall割込みだけはいるようにしたので中身は見ないことにした。読んでもまともな値にならない
    uint8_t tstt = tmc_ReadWrite(L_MOTOR, REG_TSTEP);
 // if(++StallCounter < 6)  //何回も出ないように
  //fprintf(stdout, "[STALL] status:%02x data:%08X TSTEP[%d]\n", stt, data, tstt); 
 // fprintf(stdout, "[STALL]\r\n\033[2A\n"); //改行しないエスケープシーケンス
    fprintf(stdout, "[STALL]\r\n");
    ChuckMotorStall = true;
    XisMotorStall = true;
    // actionStop(); //Aモータ止める
#endif
}

void EXTI4_IRQHandler(void)
{
	if (exti_interrupt_flag_get(EXTI_4)) {
		exti_interrupt_flag_clear(EXTI_4);
#if true
		tmc_diag_callback();
#endif
	}
}

/*
void EXTI5_9_IRQHandler(void)
{
    if (exti_interrupt_flag_get(EXTI_5)) {
        exti_interrupt_flag_clear(EXTI_5);
        tmc_diag_callback(5);
    } else if (exti_interrupt_flag_get(EXTI_6)) {
        exti_interrupt_flag_clear(EXTI_6);
        tmc_diag_callback(4);
    } else if (exti_interrupt_flag_get(EXTI_7)) {
        exti_interrupt_flag_clear(EXTI_7);
        tmc_diag_callback(3);
    } else if (exti_interrupt_flag_get(EXTI_8)) {
        exti_interrupt_flag_clear(EXTI_8);
        tmc_diag_callback(2);
    } else if (exti_interrupt_flag_get(EXTI_9)) {
        exti_interrupt_flag_clear(EXTI_9);
        tmc_diag_callback(1);
    }
}
*/

/*
static void step_machine(void)
{
    int i;
    bool done = true;

    for (i = 0; i < MAX_SERVO; i++) {
        if (stepdata.steps[i]) {
            TOGGLE_BIT(stepdata.step_bits, step_shifts[i]);
            stepdata.steps[i]--;
            done = false;
        }
    }

    if (done)
        stepdata.data_ready = false;
}
*/

uint8_t tmc_ReadWrite(uint8_t channel, uint8_t cmd)
{
    uint8_t stt, rv2, rv3, rv4, rv5;
    char motor;

    if (channel == 2) motor = 'C';
    else if (channel == 1) motor = 'E';
    else if (channel == 0) motor = 'X';
    else if (channel == 3) motor = 'Z';
    else if (channel == 4) motor = 'B';
    else if (channel == 5) motor = 'U';
    else if (channel == 6) motor = 'V';
    else motor = '?';

    tmc_cs_low(channel);
    stt = tmc_spi_transaction(cmd);
    rv2 = tmc_spi_transaction(0x00);
    rv3 = tmc_spi_transaction(0x00);
    rv4 = tmc_spi_transaction(0x00);
    rv5 = tmc_spi_transaction(0x00);
    tmc_cs_high(channel);

    tmc_cs_low(channel);
    stt = tmc_spi_transaction(cmd);
    rv2 = tmc_spi_transaction(0x00);
    rv3 = tmc_spi_transaction(0x00);
    rv4 = tmc_spi_transaction(0x00);
    rv5 = tmc_spi_transaction(0x00);
    tmc_cs_high(channel);
    fprintf(stderr, "[READ] ch:%c cmd:%02X SS:%02X data:%02X%02X%02X%02X\n", motor, cmd, stt, rv2, rv3, rv4, rv5);
    //	fprintf(stdout, "[READ] ch:%c, cmd:%02X, data:%02X,%02X%02X%02X%02X\n", motor, cmd, stt, rv2, rv3, rv4, rv5);
    return stt;

}
