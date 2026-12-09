#include "board.h"

/* ADC driver (processor)

    CHUCK_ADC   PF10    ADC3_IN8
    DMA1_CH0

*/

#define NUM_CHANNELS    (1)

static uint16_t adc_value[NUM_CHANNELS];

void adc_init(void)
{
    /* enable peripheral clocks */
    rcu_periph_clock_enable(RCU_GPIOF);
    rcu_periph_clock_enable(RCU_ADC2);
    rcu_periph_clock_enable(RCU_DMA1);

    adc_clock_config(ADC_ADCCK_PCLK2_DIV8);

    /* PF10 = AIN */
    gpio_mode_set(GPIOF, GPIO_MODE_ANALOG, GPIO_PUPD_NONE, GPIO_PIN_10);

    /* configure DMA */
    dma_single_data_parameter_struct dma_single_data_parameter;
    dma_deinit(DMA1, DMA_CH0);
    dma_single_data_parameter.periph_addr = (uint32_t)(&ADC_RDATA(ADC2));
    dma_single_data_parameter.periph_inc = DMA_PERIPH_INCREASE_DISABLE;
    dma_single_data_parameter.memory0_addr = (uint32_t)(adc_value);
    dma_single_data_parameter.memory_inc = DMA_MEMORY_INCREASE_ENABLE;
    dma_single_data_parameter.periph_memory_width = DMA_PERIPH_WIDTH_16BIT;
    dma_single_data_parameter.direction = DMA_PERIPH_TO_MEMORY;
    dma_single_data_parameter.number = NUM_CHANNELS;
    dma_single_data_parameter.priority = DMA_PRIORITY_HIGH;
    dma_single_data_mode_init(DMA1, DMA_CH0, &dma_single_data_parameter);
    dma_channel_subperipheral_select(DMA1, DMA_CH0, DMA_SUBPERI2); /* select ADC2 */
    dma_circulation_enable(DMA1, DMA_CH0);
    dma_channel_enable(DMA1, DMA_CH0);

    /* configure ADC */
    adc_sync_mode_config(ADC_SYNC_MODE_INDEPENDENT);
    adc_special_function_config(ADC2, ADC_CONTINUOUS_MODE, ENABLE);
    adc_special_function_config(ADC2, ADC_SCAN_MODE, DISABLE);
    adc_data_alignment_config(ADC2, ADC_DATAALIGN_RIGHT);
    adc_channel_length_config(ADC2, ADC_REGULAR_CHANNEL, 1);
    adc_regular_channel_config(ADC2, 0, ADC_CHANNEL_8, ADC_SAMPLETIME_112);
    adc_dma_request_after_last_enable(ADC2);
    adc_dma_mode_enable(ADC2);
    adc_enable(ADC2);
    /* sleep before calibrate */
    delay_ms(1);
    adc_calibration_enable(ADC2);
    adc_software_trigger_enable(ADC2, ADC_REGULAR_CHANNEL);
}

uint16_t adc_getvalue(adc_channel_e channel)
{
    if (channel > (NUM_CHANNELS - 1))
        return 0xffff;
    
    return adc_value[channel];
}
