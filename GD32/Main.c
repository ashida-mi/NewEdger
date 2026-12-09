// Main.c

#include "board.h"
#include "MyFunc.h"
#include "Testcmd.h"
#include "Rpicmd.h"
#include "mecha.h"
#include "common.h"
#include "motor.h"
//#include "drv_chuck.h"
//#include "drv_adc.h"
#include "chuck.h"
#include "Job.h"
#include "eeprom.h"


serial_port_t *com1;	//インバーターと通信
serial_port_t *com2;	//ラズパイと通信
serial_port_t *com3;	//テストコマンド と Boot 

#ifdef __attribute__  //gd32f4xx_fmc.hで無効にされているので有効にする
#undef __attribute__
#endif

//uint8_t ccm_ram[1024] __attribute__((section(".ccmram")));
//void func_test(void) __attribute__((section(".exccmram")));
//void func_test(void)	DebugPrint( "Func Address: 0x%08lX\n", (uint32_t)func_test);


/// <summary>
/// SDRAMをクリアする（30MByteで3857msかかる 1Mあたり128ms）
/// </summary>
void sdramInit(void)
{
	uint8_t*ptr;
	for (ptr = (uint8_t*)EXT_FREE_SDRAM; ptr < (uint8_t*)sdramEnd;)
	{
		*ptr++ = 0;
	}
}

/// <summary>
/// CCMRAMを初期化する
/// </summary>
void ccramInit(void)
{
	uint8_t *ptr = (uint8_t *)0x10000000;
	uint32_t size = 1024 * 64; //64KB
	uint32_t i;
	for (i = 0; i < size; ++i)
	{
		*(ptr + i) = 0;
	}
}

/// <summary>
/// EEPROMのテスト
/// </summary>
bool eeprom_test()
{
	const uint8_t  DEVICE_ADR = 0x50;
	uint8_t basechar;
	uint8_t writeData[2 + 32]; //アドレス2バイト＋最大32バイトのデータが書き込み可能
	uint8_t readBuff[35];		//読み出しバッファ（1回でメモリ全部を読み出すことができる）
	int len = 32;
	uint16_t adr = 0x0CE0;	//4064;	//ここから32 byte - 0FFF 可能

	i2c_init(); /* Init this before expander, as its needed */
	i2c_reset_bus();
	delay_ms(100);
	i2c_reset_bus();

	//アドレスをセット
	writeData[0] = adr >> 8 & 0x00ff;
	writeData[1] = adr & 0x00ff;

	//データのセット
	basechar = 0x44;
	//データをセット
	for (int i = 0; i < len; ++i)
	{
		writeData[2 + i] = basechar;
		++basechar;
	}
	//書き込み
	if (i2c_write(DEVICE_ADR, writeData, 2 + len)) //アドレス2バイト＋データバイト
	{
		fprintf(stdout, "Write OK\n");
	}
	else
	{
		fprintf(stdout, "Write Error\n");
		return false;
	}
	//readBuff[]をクリア
	for (int i = 0; i < 35; ++i) readBuff[i] = 0;

	if (!eeprom_read(adr, readBuff, len))
		return false;

	//表示
	for (int i = 0; i < len; ++i)
	{
		fprintf(stdout, "(R)%2d,%02X\n", i, readBuff[i]);
	}
	return true;
}


/* Do not actually use this code, do it properly using lv_fs_* */

///
///メイン 
///
int main(void)
{

	static int last_time0 = 0;
//	last_time0 = common_timer;
	static int last_time6 = 0;

	int ledflashcount = 0;
//	int timer6Test = 0;
	int ledflashInterval = 500;	//LED点滅インターバル(1sec)

	///
	/// OZONE がハングアップしないように低電力（スリープ）モードに入らないようにする
	/// 
	/* 各低電力モード時にもデバッグ通信をキープする設定を有効化 */
	dbg_low_power_enable(DBG_LOW_POWER_SLEEP);     // Sleepモード時も維持
	dbg_low_power_enable(DBG_LOW_POWER_DEEPSLEEP); // Deep-Sleepモード時も維持
	dbg_low_power_enable(DBG_LOW_POWER_STANDBY);   // Standbyモード時も維持

	//setup() をベタに書いた;
	SystemInit(); //call this first

#if false //アプリROM配置をずらした場合
	//ここでベクターテーブルの再配置をする
	nvic_vector_table_set(NVIC_VECTTAB_FLASH, APP_ADDRESS); //0x8020000 or 0x8010000 
#endif

	delay_init();

	/* Configure TRACESWO */
	dbg_trace_pin_enable();
	SEGGER_RTT_Init();

	/* initialize drivers */
	digital_init();

	com1 = serial_open(SERIAL_COM1, 9600);			//インバータ制御
	com2 = serial_open(SERIAL_COM2, 115200);		// ラズパイ通信 
	com3 = serial_open(SERIAL_COM3, 115200 * 1);	// テストコマンド（Cmd_puts）と Boot ★ボーレート2倍まで確認OK★ 

	digital_write(GPIO_LEDOUT0, 1);	//（赤 Boot）0:消灯
	digital_write(GPIO_LEDOUT1, 0);	//（青 App ）1:点灯

	i2c_init(); /* Init this before expander, as its needed */
	sdram_init(); /* Init first, LCD expects SDRAM to be working */

	TimerInitial(); //新設 TIMER初期化

	tmc_init(); //ステッピングモータードライバ
	enc_init(); 
	jog_init();

   //  pwm_init();
   //  pwm_set(PWM_LCD, 400);
   //  clock_init(); //リアルタイムクロック　まだデバッグ出来ていない。(2024/12/16)

	/* enable this last, because of recurrent lvgl calls */
	SysTick_Config(SystemCoreClock / 1000);

	fprintf(stdout, "\n/////////////////////////////////////////\n///// Welcome NewEdger [%lx] //////////////\n/////////////////////////////////////////\n", SCB->VTOR);
	fprintf(stderr, "Welcome NewEdger [%lx]\n", SCB->VTOR);
	PiSerialPuts("Welcome NewEdger From Rpi port\r\n");

#if	0
	fprintf(stdout, "Welcome Tracer2...%lx\n", SCB->VTOR);
	//起動時、キー待ち状態になって[ESC]で原点復帰なし、[CR]で原点復帰あり
#ifdef NEW_DEBUG
	DebugPrint("\n\nWelcome New Tracer Hit Enter or ESC\n");
	while (1) {
		uint8_t dt;

		bool flg = SerialGetc(&dt);
		if (flg == true) {
			if (dt == '\x1b') {
				mecha_origin = false;
				break;
			}
			else if (dt == '\r') {
				mecha_origin = true;
				break;
			}
		}
	}
#else
	mecha_origin = true;
#endif
#endif

	digital_write(GPIO_ENC_SW, 0);	//エンコーダー有効
	digital_write(GPIO_SENS_SW, 0);	//LS有効

	common_initial();
	chuck_initial();
//	chuck_init();
//	acmotor_initial();
//	cm_com_initial();
//	sincos_initial();
//	main_shave_initial();
//	TestCommand_initial();

	sdramInit();	//SDRAMのゼロクリア
	ccramInit();	//CCRAMのゼロクリア

	//uint32_t timerCount2 = SystemTimerMS; //処理時間計測
	//fprintf(stderr, "Time!!=%d ms\n", timerCount2 - timerCount1);
	//DebugPrint( "Ready\n");

#if false
	fprintf(stdout, "\r\nSet Parameter From EEPROM(y) or Default(n)? \r\n< y / n >\r\n");
	uint8_t *ch;
	while (1) {
		if (serial_read(com3, ch))
		{
			if (*ch == 'y') {
				//EEPROMからパラメータを読み出してグローバル変数にセット★成功するまで続ける★
				while (1) {
					//	if (!eeprom_test()) 
						//読み出し
					if (EepReadValueParameter() != EEP_Ok)
					{
						//★★ステッピングモーター初期化（特にx_motor_initial）を実行するとEEPROMが制御できなくなるので
						//★★一旦ステッピングモーターを無効にして、かつSPIを初期化したら制御できるようになる
						motor_disable();
						delay_ms(1000);
						i2c_reset_bus();
						delay_ms(1000);
						//	NVIC_SystemReset();	//システムリセット
					}
					else {
						break;
					}
				}
				break;
			}
			else { //if (*ch == 'n') {
				SetParameterDefault();
				break;
			}
		}
	}
#else
	SetParameterDefault();
#endif

#if false
	//パラメータを列挙
	for (int i = 0; i < Value_COUNT; ++i) {
		fprintf(stdout, "%23s:%8.3f\r\n", ValueDataName[i], ReadValueData(i));
	}
	Cmd_puts("\n$");
#endif

	MechaInitial();	//メカ初期化はパラメータ読み出し後に行う

	motor_initial();	//ステッピングモーター初期化

	ShapeDataExists = false;

	for (;;)
	{
		TestCommand();	//テストコマンド (com3)
		RpiCommand();	//ラスパイコマンド(com2)
		JobMain();		//ここで基本動作を制御する
		MotorSpeedControlB();	// Bモータ速度制御
		MotorSpeedControlX();	// Xモータ速度制御
		MotorSpeedControlZ();	// Zモータ速度制御

		//緑LEDを点滅させる制御
		if (abs(common_timer - last_time0) >= TIMEms(1000))
		{
			++ledflashcount;
			last_time0 = common_timer;
			digital_toggle(GPIO_LEDOUT1);
			digital_toggle(GPIO_LEDOUT0);
		//	fprintf(stdout, "TIMER0:%d\n", ledflashcount);
		}

		////TIMER6をテストする
		//if (abs(common_timer6 - last_time6) >= TIMEms(1000))
		//{
		//	++timer6Test;
		//	last_time6 = common_timer6;
		//	fprintf(stdout, "     TIMER6:%d\n", timer6Test);
		//}
	}
}

#if !defined(__ARMCC_VERSION)
int _write(int fd, char *ptr, int len)
{
    if (fd == 1) {
        /* stdout */
        int rv = 0;
        while (len) {
            rv += serial_write(com3, *ptr++);
            len--;
        }
        return rv;
    } else if (fd == 2) {
        /* stderr */
        return SEGGER_RTT_Write(0, ptr, len);
    }

    return 0;
}
#else
int fputc(int ch, FILE *f)
{
    uint8_t val = (uint8_t)ch;

    if (f == stdout)
        return serial_write(com3, ch);
    else if (f == stderr)
        return SEGGER_RTT_Write(0, &val, 1);

    return 0;
}
#endif
