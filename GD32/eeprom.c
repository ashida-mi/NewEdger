/// <summary>
/// EEPROMのドライバー
/// </summary>

#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "board.h"
#include "common.h"
#include "eeprom.h"

////////////////////////////////////////////////////
/// EEPROMアクセスとパラメータ読み書き
///////////////////////////////////////////////////

static const uint8_t  DEVICE_ADR = 0x50;

/// <summary>
/// EEPROM用サム計算
/// </summary>
/// <param name="buff"></param>
/// <param name="len"></param>
/// <returns>サム値</returns>
uint8_t eepCalcSum(uint8_t *buff, int len)
{
	uint8_t sum = 0x00;
	for (int i = 0; i < len; ++i) {
		sum += buff[i];
	}
	return sum;
}

/// <summary>
/// EEPROMにデータを書き込む
/// </summary>
/// <param name="address">0x0000(0)～0x1FFF(8191)</param>
/// <param name="buff">書き込むデータ</param>
/// <param name="len">データ長</param>
/// <returns>OK/NG</returns>
bool eeprom_write(uint16_t address, uint8_t *buff, int len)
{
	uint8_t writeData[2 + 32]; //アドレス2バイト＋最大32バイトのデータが書き込み可能
	//アドレスをセット
	writeData[0] = address >> 8 & 0x00ff;
	writeData[1] = address & 0x00ff;

	//データ長エラー
	if (len <= 0 || len > 32) return false;	//NG

	//データをセット
	for (int i = 0; i < len; ++i)
	{
		writeData[2 + i] = buff[i]; //データは3バイト目から
	}

	//書き込み 長さ = アドレス2byte + len
	if (i2c_write(DEVICE_ADR, writeData, 2 + len))
	{
		return true;	//OK
	}
	else
	{
		fprintf(stdout, "EEPROM WRITE Error!\n\n");
		return false;	//NG
	}
	return EEP_Ok;
}

/// <summary>
/// EEPROMのデータを読み出す 
/// </summary>
/// <param name="address">0x0000(0)～0x1FFF(8191)</param>
/// <param name="buff">読み出したデータが入る</param>
/// <param name="len">データ長</param>
/// <returns>OK/NG</returns>
bool eeprom_read(uint16_t address, uint8_t *buff, int len)
{
	//アドレスをセット
	uint8_t writeData[2]; //アドレス2バイト
	writeData[0] = address >> 8 & 0x00ff;
	writeData[1] = address & 0x00ff;

	//データ長エラー
	if (len <= 0 || len > 32) return false;	//NG

	//読み出しアドレス指定
	if (i2c_write(DEVICE_ADR, writeData, 2))	//アドレス2バイト
	{
		//データだけ読み出し
		if (i2c_read(DEVICE_ADR, buff, len))
		{
			//success
		//	for (int i = 0; i < len; ++i) DebugPrint2(LEVEL_DEBUG, "(R)%2d,%02X\n", i, buff[i]);
		}
		else
		{	//読み出し失敗
			fprintf(stdout, "EEPROM read2 Error!\n\n");
			return false;	//NG
		}
	}
	else
	{
		//読み出し時のアドレス指定で失敗（EEPROMがないとき）
		fprintf(stdout, "EEPROM READ1 Error ADDRESS=%02X,%04x\n", DEVICE_ADR, address);
		return false;	//NG
	}
	return true;	//OK
}

uint16_t selectParameterAdrs = 0x0100;	// Selectパラメータ 0100H - 0120H   32 x 1byte
//uint16_t valueParameterAdrs2 = 0x0140;	// Valueパラメータ  0140H - 015EH   16 x 2byte   
//uint16_t valueParameterAdrs3 = 0x0160;	// Valueパラメータ  0160H - 0180H   16 x 2byte   
uint16_t selectSumAdrs = 0x0120;

#define P_SIZE 32	//1ページのサイズ
#define D_SIZE 4	//int32_tのサイズ
#define D_LEN  8   // P_SIZE / D_SIZE 1ページあたりのデータ数

/// <summary>
/// EEPROMのValueパラメータを読み出す
/// </summary>
/// <returns></returns>
//eepStatus EepReadValueParameter(float valBuff[])
eepStatus EepReadValueParameter(void)
{
	uint8_t sum;
	uint16_t valueParameterAdrs = 0x0120;	// Valueパラメータの先頭アドレス   
	int32_t sd;
	uint8_t buff[P_SIZE];

	//6ページ分
	for (int pz = 0; pz < 6; ++pz) {
		//1ページ分のデータ読み出し
		if (!eeprom_read(valueParameterAdrs, buff, P_SIZE)) {
			return EEP_ReadErr;

		}
		valueParameterAdrs += P_SIZE;	//
		//取り出したデータを実体に配置する
		for (int i = 0; i < D_LEN; ++i) // 8個
		{
			sd = buff[i * D_SIZE + 0] | buff[i * D_SIZE + 1] << 8 | buff[i * D_SIZE + 2] << 16 | buff[i * D_SIZE + 3] << 24;
			SetValueData(pz * D_LEN + i, (float)sd / 100.f);	//EEPROM値を1/100する
		}
	}
	return  EEP_Ok; //成功
}

/// <summary>
/// 実体変数、またはデフォルトのValueデータをEEPROMに書き込む
/// ***EEPROMは一度に32バイトしか書き込めない。1データは4バイトとする*******
/// ***1ページに8データを書き込み、全部で6ページ（48個）のデータを書き込む**
/// </summary>
/// <引数>true=デフォルトを書き込む、false=現在の変数を書き込む</引数>
/// <returns></returns>
eepStatus EepSetValueParameter(bool def)
{
//	uint8_t sum;
//	uint16_t valueSumAdrs = 0x0220;
	uint8_t sbuff[P_SIZE];
	int32_t sd;
	uint16_t valueParameterAdrs = 0x0120;	// Valueパラメータの先頭アドレス   

	//ValueパラメータをEEPROMに書き込み
	for (int pz = 0; pz < 6; ++pz) {
		for (int i = 0; i < D_LEN; ++i) // 8個
		{
			if (def) {
				//デフォルト
				sd = (int32_t)(ReadValueDataDefault(pz * D_LEN + i) * 100.f);
			}
			else {
				//現在の配列の値
				sd = (int32_t)(ReadValueData(pz * D_LEN + i) * 100.f);
			}
			sbuff[i * D_SIZE + 0] = sd >>  0 & 0x000000ff;
			sbuff[i * D_SIZE + 1] = sd >>  8 & 0x000000ff;
			sbuff[i * D_SIZE + 2] = sd >> 16 & 0x000000ff;
			sbuff[i * D_SIZE + 3] = sd >> 24 & 0x000000ff;

		}
		if (!eeprom_write(valueParameterAdrs, sbuff, P_SIZE)) 	return EEP_WriteErr;
		valueParameterAdrs +=  P_SIZE;	//
	}

//	//サムを計算して書き込み
//	sum = eepCalcSum(sbuff, Value_COUNT * 2);
	//DebugPrint2(LEVEL_DEBUG, "sum2:%02X\n", sum);
//	if (!eeprom_write(valueSumAdrs, &sum, 1)) //0x01ff
//		return EEP_WriteErr;
	return EEP_Ok; //成功
}

extern float valueData[];
/// <summary>
/// パラメータ(メモリ値)をデフォルトにする
/// </summary>
/// <param name=""></param>
void SetParameterDefault(void)
{
	float dat;
	for (int i = 0; i < Value_COUNT; ++i)
	{
		dat = ReadValueDataDefault(i);
		//SetValueData(i, dat); //Rpiにも送信するのでダメ
		valueData[i] = dat;
	}
}
