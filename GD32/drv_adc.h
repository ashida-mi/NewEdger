#pragma once

typedef enum adc_channel_e
{
    ADC_CHUCK = 0,
} adc_channel_e;

void adc_init(void);
uint16_t adc_getvalue(adc_channel_e channel);
