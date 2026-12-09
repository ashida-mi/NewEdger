#include "board.h"
#include "MyFunc.h"
#include "common.h"
#include "Testcmd.h"
#include "drv_digital.h"
/* 
  ドライエッジャーも下記2つのエンコーダを使う
	PC6     ENC_LA      TIMER2 TIM3CH1	厚み測定下
    PC7     ENC_LB      TIMER2 TIM3CH2	厚み測定下
	PA4     ENC_LZ      ZERO検出 INPUT

	PA0     ENC_RA      TIMER1 TIM2CH1	厚み測定上
    PA1     ENC_RB      TIMER1 TIM2CH2	厚み測定上
    PC13    ENC_RZ      ZERO検出 INPUT

	//JOGダイヤル		TIMER4 TIM5
	PH10	JOG 0		JOGダイヤル 0
	PH11	JOG 1		JOGダイヤル 1
	PI3		JOG S		JOG押しボタン
*/

static uint32_t motorRpm;


/// <summary>
/// ACモータ回転数計測割込み
/// </summary>
static void acmotor_pulse(void* param)
{
    static uint32_t lastTime = 0;
    static uint32_t count = 0;

    //現在時間
    uint32_t nowTime = abs(common_timer);
    //現在時刻＜前回の時間の場合はcommon_timerがリセットしたので評価しない
    if (nowTime < lastTime) {
        lastTime = nowTime;
        return;
    }
    //経過時間
    uint32_t progressTime = nowTime - lastTime;
    //現在時刻の保存（次の計測用）
    lastTime = nowTime;
    //経過時間から回転数を求める 1min = 60 000000um 
    motorRpm = 60000000 / progressTime;

    // 3000回転のとき1秒間隔でデバッグ表示
    if (++count >= 50)
    {
        count = 0;
     // fprintf(stderr, "AC motor RPM [%d]\n", motorRpm);
    }
}

/// <summary>
/// ACモーターの回転数読む
/// </summary>
/// <returns></returns>
uint32_t GetAcMotorSpped()
{
    uint32_t speed;
    __disable_irq();
    speed = motorRpm;
    __enable_irq();
    return speed;
}


void enc_init(void)
{
    timer_ic_parameter_struct timer_icinitpara;
    timer_parameter_struct timer_initpara;

    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_GPIOC);

    rcu_periph_clock_enable(RCU_TIMER1);	//ENC_R	
    rcu_periph_clock_enable(RCU_TIMER2);	//ENC_L

    /* ENC_L */
    gpio_mode_set(GPIOC, GPIO_MODE_AF, GPIO_PUPD_NONE, GPIO_PIN_6 | GPIO_PIN_7);
    gpio_output_options_set(GPIOC, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_6 | GPIO_PIN_7);
    gpio_af_set(GPIOC, GPIO_AF_2, GPIO_PIN_6 | GPIO_PIN_7);

    /* ENC_R */
    gpio_mode_set(GPIOA, GPIO_MODE_AF, GPIO_PUPD_NONE, GPIO_PIN_0 | GPIO_PIN_1);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_0 | GPIO_PIN_1);
    gpio_af_set(GPIOA, GPIO_AF_1, GPIO_PIN_0 | GPIO_PIN_1);

    /* ENC_LZ/RZ */
    gpio_mode_set(GPIOA, GPIO_MODE_INPUT, GPIO_PUPD_PULLDOWN, GPIO_PIN_4);
    gpio_mode_set(GPIOC, GPIO_MODE_INPUT, GPIO_PUPD_PULLDOWN, GPIO_PIN_13);

    /*  Configure timers in encoder capture mode */
    /* ENC_L TIMER2 (TIM3) configuration */
    timer_initpara.prescaler         = 0;
    timer_initpara.alignedmode       = TIMER_COUNTER_EDGE;
    timer_initpara.counterdirection  = TIMER_COUNTER_UP;
    timer_initpara.period            = 65535;
    timer_initpara.clockdivision     = TIMER_CKDIV_DIV1;
    timer_initpara.repetitioncounter = 0;
    timer_init(TIMER2, &timer_initpara);

    timer_icinitpara.icpolarity  = TIMER_IC_POLARITY_RISING;
    timer_icinitpara.icselection = TIMER_IC_SELECTION_DIRECTTI;
    timer_icinitpara.icprescaler = TIMER_IC_PSC_DIV1;
    timer_icinitpara.icfilter    = 0x0;
    timer_input_capture_config(TIMER2, TIMER_CH_0, &timer_icinitpara);
    timer_input_capture_config(TIMER2, TIMER_CH_1, &timer_icinitpara);
    timer_slave_mode_select(TIMER2, TIMER_ENCODER_MODE2);	// 2022/09/02

    TIMER_CNT(TIMER2);		// 2022/09/02
    timer_enable(TIMER2);	// 2022/09/02

	/*  Configure timers in encoder capture mode */
	/* ENC_R TIMER1 (TIM2) configuration */
    timer_initpara.prescaler         = 0;
    timer_initpara.alignedmode       = TIMER_COUNTER_EDGE;
    timer_initpara.counterdirection  = TIMER_COUNTER_UP;
    timer_initpara.period            = 65535;
    timer_initpara.clockdivision     = TIMER_CKDIV_DIV1;
    timer_initpara.repetitioncounter = 0;
    timer_init(TIMER1, &timer_initpara);

    timer_icinitpara.icpolarity  = TIMER_IC_POLARITY_RISING;
    timer_icinitpara.icselection = TIMER_IC_SELECTION_DIRECTTI;
    timer_icinitpara.icprescaler = TIMER_IC_PSC_DIV1;
    timer_icinitpara.icfilter    = 0x0;
    timer_input_capture_config(TIMER1, TIMER_CH_0, &timer_icinitpara);
    timer_input_capture_config(TIMER1, TIMER_CH_1, &timer_icinitpara);
    timer_slave_mode_select(TIMER1, TIMER_ENCODER_MODE2);	// 2022/09/02

    TIMER_CNT(TIMER1);
    timer_enable(TIMER1);	// 2022/09/02

    //ACモータ回転数割込みを有効にする
    digital_interrupt_attach(GPIO_SEN_ACPLS, EXTI_TRIG_FALLING, acmotor_pulse, NULL);
}

/// <summary>
/// JOGの値を読み出す
/// </summary>
/// <returns></returns>
int16_t jog_getval()
{
    return (int16_t)TIMER_CNT(TIMER4);
}

#ifdef JOG_S_INTR
/// <summary>
/// JOG Swの割り込み
/// </summary>
static void intr_jogs(void* param)
{
    fprintf(stderr, "JOG Val:%d\n", jog_getval());
}
#endif

void jog_init(void)
{
	timer_ic_parameter_struct timer_icinitpara;
	timer_parameter_struct timer_initpara;

	rcu_periph_clock_enable(RCU_GPIOH);
	rcu_periph_clock_enable(RCU_TIMER4);

	gpio_mode_set(GPIOH, GPIO_MODE_AF, GPIO_PUPD_NONE, GPIO_PIN_0 | GPIO_PIN_1);
	gpio_output_options_set(GPIOH, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_0 | GPIO_PIN_1);
	gpio_af_set(GPIOH, GPIO_AF_2, GPIO_PIN_0 | GPIO_PIN_1);

	/* JOG_Sのポート設定 dedital.c でやっているので不要 */
//	gpio_mode_set(GPIOI, GPIO_MODE_INPUT, GPIO_PUPD_PULLDOWN, GPIO_PIN_3);

	/* TIMER4 (TIM5) configuration */
	timer_initpara.prescaler = 0;
	timer_initpara.alignedmode = TIMER_COUNTER_EDGE;
	timer_initpara.counterdirection = TIMER_COUNTER_UP;
	timer_initpara.period = 65535;
	timer_initpara.clockdivision = TIMER_CKDIV_DIV1;
	timer_initpara.repetitioncounter = 0;
	timer_init(TIMER4, &timer_initpara);

	timer_icinitpara.icpolarity = TIMER_IC_POLARITY_RISING;
	timer_icinitpara.icselection = TIMER_IC_SELECTION_DIRECTTI;
	timer_icinitpara.icprescaler = TIMER_IC_PSC_DIV1;
	timer_icinitpara.icfilter = 0x0;
	timer_input_capture_config(TIMER4, TIMER_CH_0, &timer_icinitpara);
	timer_input_capture_config(TIMER4, TIMER_CH_1, &timer_icinitpara);
	timer_slave_mode_select(TIMER4, TIMER_ENCODER_MODE2);

	TIMER_CNT(TIMER4);
	timer_enable(TIMER4);

#ifdef JOG_S_INTR
	//JOG SWの割り込みを有効にする
	digital_interrupt_attach(GPIO_JOG_S,  EXTI_TRIG_FALLING, intr_jogs, NULL);
#endif
}


/// <summary>
/// JOGに値をセット
/// </summary>
/// <param name="value"></param>
void jog_setval(int16_t value)
{
	TIMER_CNT(TIMER4) = value;
}

uint8_t jog_getzero()
{
	return gpio_input_bit_get(GPIOI, GPIO_PIN_3);
}


int16_t enc_getval(encoder_e index)
{
    switch (index) {
        case ENC_L:
            return TIMER_CNT(TIMER2);

        case ENC_R:
            return 0 - TIMER_CNT(TIMER1);

        default:
            return 0;
    }
}


void enc_setval(encoder_e index, int16_t value)
{
    switch (index) {
        case ENC_L:
            TIMER_CNT(TIMER2) = value;
		break;

        case ENC_R:
            TIMER_CNT(TIMER1) = 0 - value;
		break;
    }
}

uint8_t enc_getzero(encoder_e index)
{
    switch (index) {
        case ENC_L:
            return gpio_input_bit_get(GPIOA, GPIO_PIN_4);

        case ENC_R:
            return gpio_input_bit_get(GPIOC, GPIO_PIN_13);

        default:
            return 0;
    }
}
