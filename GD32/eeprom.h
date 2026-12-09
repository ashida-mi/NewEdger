#pragma once


typedef enum
{
/* 0*/	EEP_Ok,				//成功
		EEP_1,	//mecha_statusにあわせて調整
		EEP_2,	//
		EEP_3,	//
		EEP_4,	//
		EEP_5,	//				
/* 6*/	EEP_ReadErr,		//読み出しエラー（存在しない）
		EEP_WriteErr,		//書き込みエラー（存在しない）
		EEP_NoKeyword,		//キーワードが違う
		EEP_IllegalVersion,	//バージョンが違う
		EEP_IllegalSerial,	//シリアル番号がおかしい
		EEP_SumErr,			//チェックサムが違う
		EEP_IllegaCounter,	//トレースカウントが壊れている
} eepStatus;


uint8_t eepCalcSum(uint8_t *buff, int len);
bool eeprom_write(uint16_t address, uint8_t *buff, int len);
bool eeprom_read(uint16_t address, uint8_t *buff, int len);

eepStatus EepReadValueParameter(void);
eepStatus EepSetValueParameter(bool def);

void SetParameterDefault(void);
