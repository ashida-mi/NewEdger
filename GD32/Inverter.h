#pragma once


//プロトタイプ宣言
bool IvtReadStatus(uint8_t *status);
bool IvtStartStop(int flg);
bool IvtSpeedSet(uint16_t rpm);
bool InvtReadSpeed(uint16_t* rpm);
void IvtTest(void);


#define TxEnable()	digital_write(GPIO_RS_REDE, 1)
#define RxEnable()	digital_write(GPIO_RS_REDE, 0)
