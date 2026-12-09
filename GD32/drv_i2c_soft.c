#include "board.h"

// Software I2C driver, using same pins as hardware I2C, with hw i2c module disabled.
// I2C1 pinout (SCL: PB8, SDA: PB9)

#if true

#define SCL_H         GPIO_BOP(GPIOH) |= (uint32_t)GPIO_PIN_7
#define SCL_L         GPIO_BC(GPIOH) |= (uint32_t)GPIO_PIN_7

#define SDA_H         GPIO_BOP(GPIOH) |= (uint32_t)GPIO_PIN_8
#define SDA_L         GPIO_BC(GPIOH) |= (uint32_t)GPIO_PIN_8

#define SCL_read      (GPIO_ISTAT(GPIOH) & GPIO_PIN_7)
#define SDA_read      (GPIO_ISTAT(GPIOH) & GPIO_PIN_8)

static void i2c_delay(void)
{
//	volatile int i = 5;	オリジナル
//	volatile int i = 20;	//最初はこれでテスト
	volatile int i = 10;	//これでも行けた
//	volatile int i = 200;	//特に遅い感じしない
	while (i)
        i--;
}

static void longDelay(void)
{
	volatile int i = 1024;
	while (i)
		i--;
}

static bool I2C_Start(void)
{
	SDA_H;
    SCL_H;
    i2c_delay();
    if (!SDA_read)
        return false;
    SDA_L;
    i2c_delay();
    if (SDA_read)
        return false;
#if false
    SDA_L; //I think Bug (ashida)
#else
//	SCL_L; 無くした→結果は同じ
#endif
    i2c_delay();
    return true;
}

static void I2C_Stop(void)
{
	SCL_L;			//@@@ここ、怪しい
    i2c_delay();
    SDA_L;
    i2c_delay();
    SCL_H;
    i2c_delay();
    SDA_H;
    i2c_delay();
}

//****説明************** 
//	SDA_H = 入力状態

static void I2C_Ack(void)
{
	SCL_L;
    i2c_delay();
    SDA_L;
    i2c_delay();
    SCL_H;
    i2c_delay();
    SCL_L;			//@@@ここ、怪しい
    i2c_delay();
}

static void I2C_NoAck(void)
{
    SCL_L;
    i2c_delay();
    SDA_H;
    i2c_delay();
    SCL_H;
    i2c_delay();
    SCL_L;
    i2c_delay();
}

static bool I2C_WaitAck(void)
{
    SCL_L;
    i2c_delay();
    SDA_H;
    i2c_delay();
    SCL_H;
    i2c_delay();
    if (SDA_read) {
        SCL_L;
        return false;
    }
    SCL_L;
    return true;
}

static void I2C_SendByte(uint8_t byte)
{
    uint8_t i = 8;
    while (i--) {
        SCL_L;
		i2c_delay();
        if (byte & 0x80)
            SDA_H;
        else
            SDA_L;
        byte <<= 1;
        i2c_delay();
        SCL_H;
        i2c_delay();
    }
    SCL_L;
}

static uint8_t I2C_ReceiveByte(void)
{
    uint8_t i = 8;
    uint8_t byte = 0;

    SDA_H;
	while (i--) {
		byte <<= 1;
        SCL_L;
        i2c_delay();
		SCL_H;
        i2c_delay();
        if (SDA_read) {
            byte |= 0x01;
        }
    }
    SCL_L;
    return byte;
}

void i2c_init(void)
{
	/* enable peripheral clocks */
	rcu_periph_clock_enable(RCU_GPIOH);
	/* configure SDA/SCL for GPIO */
	gpio_mode_set(GPIOH, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_7);
	gpio_output_options_set(GPIOH, GPIO_OTYPE_OD, GPIO_OSPEED_2MHZ, GPIO_PIN_7);
	gpio_mode_set(GPIOH, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_8);
	gpio_output_options_set(GPIOH, GPIO_OTYPE_OD, GPIO_OSPEED_2MHZ, GPIO_PIN_8);
}

void i2c_reset_bus(void)
{
    GPIO_BC(GPIOH) |= GPIO_PIN_7;
    GPIO_BC(GPIOH) |= GPIO_PIN_8;
    __NOP();
    __NOP();
    __NOP();
    __NOP();
    __NOP();
    GPIO_BOP(GPIOH) |= GPIO_PIN_7;
    __NOP();
    __NOP();
    __NOP();
    __NOP();
    __NOP();
    GPIO_BOP(GPIOH) |= GPIO_PIN_8;

    i2c_delay();
    i2c_delay();
}

#if false
//オリジナル
bool i2c_write(const uint8_t address, const uint8_t *buffer, const size_t len)
{
    int i;

	if (!I2C_Start())
        return false; //これ
    I2C_SendByte(address << 1 | 0);
    if (!I2C_WaitAck()) {
        I2C_Stop();
        return false;
    }
    for (i = 0; i < len; i++) {
        I2C_SendByte(buffer[i]);
        if (!I2C_WaitAck()) {
            I2C_Stop();
            return false;
        }
	}
    I2C_Stop();
    return true;
}
#else
//ビジーチェック付きに改造したもの
bool i2c_write(const uint8_t address, const uint8_t *buffer, const size_t len)
{
	int i;
	int waitCnt = 660;

	//ACKNOWLEDGE POLLING
	while (1)
	{
		if (!I2C_Start())
		{
			fprintf(stdout,"Can't set START!\r\n");
			return false; //ここに来ることはない？
		}
		I2C_SendByte(address << 1 | 0);
		if (I2C_WaitAck()) 
		{	//デバイスからACKが来たらOK
			break;
		}
		delay_ms(3); //Busyなので待ってから繰り返す
		if (--waitCnt < 0)
		{
			fprintf(stdout,"No EEPROM!\r\n");
			return false; //EEPROMがないときはここに来ると思う
		}
	}
	//Data Write
	for (i = 0; i < len; i++) {
		I2C_SendByte(buffer[i]);
		if (!I2C_WaitAck()) {
			I2C_Stop();
			fprintf(stdout, "I2C write Err i=%d\n", i);
			return false;
		}
	}
	I2C_Stop();
	return true;
}
#endif

//オリジナル
bool i2c_read(const uint8_t address, uint8_t *buffer, const size_t len)
{
    int remaining = len;

    if (!I2C_Start())
        return false; //たぶんここに来ることはない？
    I2C_SendByte(address << 1 | 1);
    I2C_WaitAck();
    while (remaining) {
        *buffer = I2C_ReceiveByte();
        if (remaining == 1)
            I2C_NoAck();
        else
            I2C_Ack();
        buffer++;
        remaining--;
	}
    I2C_Stop();
    return true;
}

/// <summary>
/// EEPROMからデータ読み出し
/// </summary>
/// <param name="deviceAddress">デバイスアドレス</param>
/// <param name="memAddressH">アドレスHバイト</param>
/// <param name="memAddressL">アドレスLバイト</param>
/// <param name="buffer">読み出したデータ</param>
/// <param name="len">データ長</param>
/// <returns>true/false</returns>
bool i2c_readNew(const uint8_t deviceAddress, uint8_t memAddressH, uint8_t memAddressL, uint8_t *buffer, const size_t len)
{
	int waitCnt = 660;
	int remaining = len;

	while (1)
	{
		if (!I2C_Start())
		{
			fprintf(stdout,"Can't set START!\r\n");
			return false; //ここに来ることはない？
		}
		//コントロールコード書き込み
		I2C_SendByte(deviceAddress << 1 | 0);
		if (I2C_WaitAck())
		{	//デバイスからACKが来たらOK
			break;
		}
		delay_ms(3); //Busyなので待ってから繰り返す
		if (--waitCnt < 0)
		{
			fprintf(stdout,"No EEPROM!\r\n");
			return false; //EEPROMがないときはここに来ると思う
		}
	}
	//デバイスアドレス書き込み
	I2C_SendByte(memAddressH);
	I2C_WaitAck();
	I2C_SendByte(memAddressL);
	I2C_WaitAck();
	if (!I2C_Start())
		return false;
	//コントロールコード（読み出し命令）
	I2C_SendByte(deviceAddress << 1 | 1);
	I2C_WaitAck();
	//データ読み出し
#if 0
	*read_data = I2C_ReceiveByte();
	I2C_NoAck();	//これいる
	I2C_Stop();
#else
	while (remaining) {
		*buffer = I2C_ReceiveByte();
		if (remaining == 1)
			I2C_NoAck();
		else
			I2C_Ack();
		buffer++;
		remaining--;
	}
	I2C_Stop();
#endif
	return true;
}

#endif
