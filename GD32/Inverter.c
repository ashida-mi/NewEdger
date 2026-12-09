
#include "board.h"
#include "Testcmd.h"
#include "common.h"
#include "Inverter.h"

//外部変数/////
extern serial_port_t *com1;	//インバータ制御用COMポート

void DebugPrintDmy(const char* format, ...)
{
	//if (debugflg == 1) {
	//	va_list args;
	//	va_start(args, format);
	//	vprintf(format, args);
	//	va_end(args);
	//}
	//else;
}



/// <summary>
/// 1文字受信する（受信を待たない）
/// </summary>
/// <param name="ch">受信した文字</param>
/// <returns>データなし:false、データあり:true</returns>
static bool serialGetc(uint8_t *ch)
{
	*ch = 0;
	if (serial_available(com1) == true) {
		bool res = serial_read(com1, ch);
		if (res == false) {
				return false;
		}
		else {
			return  true;
		}
	}
	else {
		return false;
	}
}

///////////////////////////////////////////////////
// COMから1バイト読む（タイムアウト付き 100ms）
///////////////////////////////////////////////////
static bool comGetcharDly(uint8_t * rdata)
{
	unsigned short t = 0;

	RxEnable();
	while (1) {
		if(serialGetc(rdata))
		{
			return true;
		}
		else 
		{
			delay_ms(2);
			++t;
			if (++t > (50)) return false; //
		}
	}
}

//////////////////////////////////////////
// COMの受信バッファをフラッシュする（読み捨てる）
//////////////////////////////////////////
static void comFlush(void)
{
	uint8_t data;
	RxEnable();
	while (1) 
	{
		if (serialGetc(&data) == false)
		{
			break;
		}
	}
}


//static bool serialWrite(serial_port_t* s, uint8_t ch)
//{
////	TxEnable();
//	delay_ms(2);
//	while (usart_flag_get(s->usart, USART_FLAG_TBE) == RESET);
//	usart_data_transmit(s->usart, ch);
////	RxEnable();
//	while (usart_flag_get(s->usart, USART_FLAG_TC) == RESET);
//	return true;
//}

//////////////////////////////////////////
// COMに1バイト出力する
//////////////////////////////////////////
static void comPutchar(uint8_t dt)
{
	TxEnable();
	if (!serial_write(com1, dt)) {
	//	while (1) {
	//	fprintf(stderr, "Errorrrrrrrr\n");
	//	}
	}
	//	DebugPrintDmy("%02X", dt);
}

/// <summary>
/// CRCを計算する
/// </summary>
/// <param name="data">Indicators of information buffer</param>
/// <param name="length">Number of bytess int the information buffer</param>
/// <returns>CRC</returns>
static unsigned int calcCrc(uint8_t *data, uint8_t length)
{
	int j;
	unsigned int reg_crc = 0xffff;
	while (length--) {
		reg_crc ^= *data++;
		for (j = 0;j < 8; j++) {
			if (reg_crc & 0x01)
				reg_crc = (reg_crc >> 1) ^ 0xa001;
			else
				reg_crc = reg_crc >> 1;
		}
	}
	return reg_crc;
}

/// <summary>
/// 動かんからテスト
/// </summary>
/// <returns></returns>
void IvtTest(void)
{
	//応答を受信
	DebugPrintDmy("\nRecieve start...\n");
//	RxEnable();	//@@@
	int rcnt = 0;
	static uint8_t rdata[10];
	static uint8_t rd;
	while (1)
	{
		int flg = comGetcharDly(&rd);
		if (flg == false)
		{
			DebugPrintDmy(".\r\n");
		}
		else {
			fprintf(stdout, "%02X\n", rd);
		//	DebugPrintDmy("%02X ", rd);
			if (++rcnt == 30) break; //7バイト受信したら終わり
		}
		//rdata[rcnt++] = rd;
	}
	DebugPrintDmy("\nRecieve done\n");
}

/// <summary>
/// ステータス読み出し
/// </summary>
/// <param name="status">ステータス</param>
/// <returns>true / false=Timeout</returns>
bool IvtReadStatus(uint8_t *status)
{
	uint8_t sdata[8];
	sdata[0] = 0x01;	//スレーブアドレス= 01H
	sdata[1] = 0x03;	//読み出し
	sdata[2] = 0x80;	//レジスタアドレス 上位
	sdata[3] = 0x00;	//レジスタアドレス 下位
	sdata[4] = 0x00;	//
	sdata[5] = 0x01;	//
#if true
	//CRCを計算
	int crc = calcCrc(sdata, 6);
	uint8_t hbyte, lbyte;
	hbyte = crc >> 8;
	lbyte = crc & 0x00ff;
	sdata[6] = lbyte;	//CRC下位データ
	sdata[7] = hbyte;	//CRC上位データ
#else
	sdata[6] = 0xAD;	//
	sdata[7] = 0xCA;	//

#endif
	//バッファフラッシュ
	comFlush();
	//コマンドを送信
	for (int i = 0; i < 8; ++i)
	{
		comPutchar(sdata[i]);
	}
	//応答を受信
//	DebugPrintDmy("\nRes:\n");
	int rcnt = 0;
	uint8_t rdata[10];
	uint8_t rd;
	while (1)
	{
		//受信を待つ
#if false
		while (1) {
			if (serialGetc(&rd))
			{	//データあり
				break; //return true;
			}
		}
		fprintf(stdout, "%02X\n", rd);
		rdata[rcnt++] = rd;
		if (rcnt == 7) break; //7バイト受信したら終わり
#else
		int flg = comGetcharDly(&rd);
		if (flg == false)
		{
			DebugPrintDmy("TimeOut!\n");
			return false;
		}
		else {
			//DebugPrintDmy("%02X ", rd);
			fprintf(stdout, "%02X ", rd);
			rdata[rcnt++] = rd;
			if (rcnt == 7) break; //7バイト受信したら終わり
		}
#endif
	}
	//DebugPrintDmy("\n\n");
	fprintf(stdout, "\n\n");
	*status = rdata[3];
	return true;
}


/// <summary>
/// 正転運転／逆転運転／停止
/// </summary>
/// <param name="flg">1:正転運転、2:逆転運転、0:停止</param>
/// <returns>true/false</returns>
bool IvtStartStop(int flg)
{
	uint8_t sdata[8];
	sdata[0] = 0x01;
	sdata[1] = 0x06;
	sdata[2] = 0x80;
	sdata[3] = 0x00;
	if (flg == 1) 
	{	//正転
		sdata[4] = 0x19;
	}
	else if(flg == 2) 
	{	//逆転
		sdata[4] = 0x1B;
	}
	else 
	{	//停止
		sdata[4] = 0x18;
	}
	sdata[5] = 0x05;
	//CRCを計算
	int crc = calcCrc(sdata, 6);
	uint8_t hbyte, lbyte;
	hbyte = crc >> 8;
	lbyte = crc & 0x00ff;
	sdata[6] = lbyte;	//CRC下位データ
	sdata[7] = hbyte;	//CRC上位データ

	//バッファフラッシュ
	comFlush();

	//コマンドを送信
//	printf("\n送信:");
	for (int i = 0; i < 8; ++i)
	{
		comPutchar(sdata[i]);
	}
	//応答を受信
//	printf("\n応答:");
	int rcnt = 0;
	uint8_t rdata[10];
	uint8_t rd;
	while (1)
	{
		int flg = comGetcharDly(&rd);
		if (flg == false)
		{	//("TimeOut!\n");
			break;
		}
	//	fprintf(stdout, "%02X ", rd);
		rdata[rcnt++] = rd;
		if (rcnt == 8) break; //7バイト受信したら終わり
	}
	fprintf(stdout, "\n\n");
	return true;
}


/// <summary>
/// 回転数(rpm)を設定する
/// </summary>
/// <param name="rpm">回転速度(rpm) </param>
/// <returns>true:OK、false=Timeout</returns>
bool IvtSpeedSet(uint16_t rpm)
{
	uint8_t sdata[8];
	sdata[0] = 0x01;
	sdata[1] = 0x06;
	sdata[2] = 0x80;
	sdata[3] = 0x05;
	sdata[4] = rpm & 0xff;
	sdata[5] = (rpm >> 8) & 0xff;
	//CRCを計算
	int crc = calcCrc(sdata, 6);
	uint8_t hbyte, lbyte;
	hbyte = crc >> 8;
	lbyte = crc & 0x00ff;
	sdata[6] = lbyte;	//CRC下位データ
	sdata[7] = hbyte;	//CRC上位データ
	//コマンドを送信
	for (int i = 0; i < 8; ++i)
	{
		comPutchar(sdata[i]);
	}
	//応答を受信
	int rcnt = 0;
	uint8_t rdata[10];
	uint8_t rd;
	while (1)
	{
		int flg = comGetcharDly(&rd);
		if (flg == false)
		{
			return false;
		}
		rdata[rcnt++] = rd;
		if (rcnt == 8) break; //7バイト受信したら終わり
	}
	return true;
}


/// <summary>
/// 回転数読み出し
/// </summary>
/// <param name="rpm">回転速度(rpm) </param>
/// <returns>true/false</returns>
bool InvtReadSpeed(uint16_t *rpm)
{
	uint8_t sdata[8];
	sdata[0] = 0x01;
	sdata[1] = 0x03;
	sdata[2] = 0x80;
	sdata[3] = 0x18;
	sdata[4] = 0x00;	//
	sdata[5] = 0x01;	//
	//CRCを計算
	int crc = calcCrc(sdata, 6);
	uint8_t hbyte, lbyte;
	hbyte = crc >> 8;
	lbyte = crc & 0x00ff;
	sdata[6] = lbyte;	//CRC下位データ
	sdata[7] = hbyte;	//CRC上位データ
	//コマンドを送信
	for (int i = 0; i < 8; ++i)
	{
		comPutchar(sdata[i]);
	}
	//応答を受信
	int rcnt = 0;
	uint8_t rdata[10];
	uint8_t rd;
	while (1)
	{
		int flg = comGetcharDly(&rd);
		if (flg == false)
		{
			return false;
		}
		rdata[rcnt++] = rd;
		if (rcnt == 7) break; //7バイト受信したら終わり
	}
	int speed = rdata[4] * 256 + rdata[3];
	*rpm = (speed * 20 / 5);
//	printf("[%02X %02X,%d,%d]\n", rdata[4], rdata[3], speed, *rpm);
	return true;
}




///////////////////////////////////////

