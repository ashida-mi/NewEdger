#pragma once

typedef enum encoder_e {
    ENC_L = 0,
    ENC_R
} encoder_e;

void enc_init(void);
int16_t enc_getval(encoder_e index);
void enc_setval(encoder_e index, int16_t value);
uint8_t enc_getzero(encoder_e index);
//void acmotor_pulse();

void jog_init(void);
int16_t jog_getval();
void jog_setval(int16_t value);
uint8_t jog_getzero();

uint32_t GetAcMotorSpped();