#include "board.h"

/* DRV8251 brushed motor driver (processor)

    CHUCK_IN1   PI5     TIM8_CH1    AF3
    CHUCK_IN2   PI6     TIM8_CH2    AF3

    PWM FMax of DRV8251 is 200kHz so running motor at 1kHz (could be adjusted based on noise)

*/

typedef struct pwm_channels_t {
    uint32_t periph;
    uint16_t pin;
    uint16_t channel;
    uint32_t af;
} pwm_channels_t;

#define CHUCK_TIMER (TIMER7)

static const pwm_channels_t channels[] = {
    { GPIOI, GPIO_PIN_5, TIMER_CH_0, GPIO_AF_3 },
    { GPIOI, GPIO_PIN_6, TIMER_CH_1, GPIO_AF_3 },
};

void chuck_init(void)
{
    size_t i;
    timer_parameter_struct timer_initpara;
    timer_oc_parameter_struct timer_ocintpara;
    
    rcu_periph_clock_enable(RCU_GPIOI);

    /* TIMER7 (TIM8) configuration */
    rcu_periph_clock_enable(RCU_TIMER7);

    timer_initpara.prescaler         = (SystemCoreClock / 1000000) - 1; // Get clock to 1 MHz
    timer_initpara.alignedmode       = TIMER_COUNTER_EDGE;
    timer_initpara.counterdirection  = TIMER_COUNTER_UP;
    timer_initpara.period            = 1000 - 1; /* motor runs at 1kHz */
    timer_initpara.clockdivision     = TIMER_CKDIV_DIV1;
    timer_initpara.repetitioncounter = 0;

    timer_ocintpara.ocpolarity  = TIMER_OC_POLARITY_HIGH;
    timer_ocintpara.outputstate = TIMER_CCX_ENABLE;
    timer_ocintpara.ocnpolarity  = TIMER_OCN_POLARITY_HIGH;
    timer_ocintpara.outputnstate = TIMER_CCXN_DISABLE;
    timer_ocintpara.ocidlestate  = TIMER_OC_IDLE_STATE_LOW;
    timer_ocintpara.ocnidlestate = TIMER_OCN_IDLE_STATE_LOW;

    /* timer init */
    timer_init(CHUCK_TIMER, &timer_initpara);
    timer_auto_reload_shadow_enable(CHUCK_TIMER);

    /* GPIO / timer configuration */
    for (i = 0; i < ARRAY_SIZE(channels); i++) {
        /* GPIO */
        gpio_mode_set(channels[i].periph, GPIO_MODE_AF, GPIO_PUPD_NONE, channels[i].pin);
        gpio_output_options_set(channels[i].periph, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, channels[i].pin);
        gpio_af_set(channels[i].periph, channels[i].af, channels[i].pin);

        /* Channel */
        timer_channel_output_config(CHUCK_TIMER, channels[i].channel, &timer_ocintpara);
        timer_channel_output_pulse_value_config(CHUCK_TIMER, channels[i].channel, 0);
        timer_channel_output_mode_config(CHUCK_TIMER, channels[i].channel, TIMER_OC_MODE_PWM0);
        timer_channel_output_shadow_config(CHUCK_TIMER, channels[i].channel, TIMER_OC_SHADOW_ENABLE);
    }

    timer_primary_output_config(CHUCK_TIMER, ENABLE);
    timer_enable(CHUCK_TIMER);
}

void chuck_set(int16_t value)
{
    if (value == 0) {
        /* coast */
        timer_channel_output_pulse_value_config(CHUCK_TIMER, TIMER_CH_0, 0);
        timer_channel_output_pulse_value_config(CHUCK_TIMER, TIMER_CH_1, 0);
    } else if (0 < value && value <= 999) {
        timer_channel_output_pulse_value_config(CHUCK_TIMER, TIMER_CH_0, (uint16_t)value);
        timer_channel_output_pulse_value_config(CHUCK_TIMER, TIMER_CH_1, 0);
    } else if (0 > value && value >= -999) {
        timer_channel_output_pulse_value_config(CHUCK_TIMER, TIMER_CH_0, 0);
        timer_channel_output_pulse_value_config(CHUCK_TIMER, TIMER_CH_1, (uint16_t)(int)(0 - value));
    } else {
        timer_channel_output_pulse_value_config(CHUCK_TIMER, TIMER_CH_0, 999);
        timer_channel_output_pulse_value_config(CHUCK_TIMER, TIMER_CH_1, 999);
    }
}
