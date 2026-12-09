/*
 * Serial.c
 *
 *  Created on: 2022/02/10
 *      Author: user
 */
#include "board.h"
#include <assert.h>
#include <ctype.h>
#include <stdio.h>
#include <stdarg.h>
#include "Testcmd.h"
#include "MyFunc.h"
#include "drv_enc.h"
#include "common.h"
#include "motor.h"
#include "mecha.h"
#include "chuck.h"
#include "Inverter.h"
#include "Job.h"
#include "Base64.h"
#include "SampleData.h"
#include "eeprom.h"
#include "stylus2.h"
#include "Rpicmd.h"

//*******************************************************************************
//			DEFINE定義
//*******************************************************************************
#define		BUFSZ		1024		/* Receive buffer size */
#define		CTRL_C		'\x03'
#define		CTRL_S		'\x13'
#define		CTRL_Q		'\x11'
#define		ENDMK		(-1)		/* End mark */
#define 	OKStr		"OK\r\n\r\n$"
#ifndef 	NULL
#define 	NULL		'\0'
#endif
#ifndef 	FALSE
#define 	FALSE		false
#endif
#ifndef 	TRUE
#define 	TRUE		true
#endif

//バッファ
//#define UPLOADBUFFSIZE	(1024 * 128 * 8)	//max 1024KB
#define APP_HEDDER_LEN	64


//外部変数/////
//extern int xmodem1kReceive(serial_port_t *s, unsigned char *dest, int destsz);
//extern int xmodem1kTransmit(serial_port_t *s, unsigned char *src, int srcsz);

extern serial_port_t *com3;	//テストコマンド、ブートで使う（システムブートに合わせてCOM3）

//extern usbh_host usb_host_msc;	//USBのステータスフラグ
//extern uint8_t tmc_ReadWrite(uint8_t channel, uint8_t cmd); //

int	IntrFlg = true;
bool DebugFlg2 = false;

static int	monitorMode = false;		//マニュアルモード
int	motorB_active = false;
int	motorX_active = false;
int	motorZ_active = false;
int	motorT_active = false;
int	motorL_active = false;
int	motorCK_active = false;

//int TargetStone = 1;	//ターゲットの砥石番号(1-9)

//*******************************************************************************
//			構造体定義
//*******************************************************************************
typedef		void	(*funp)();		/* #define	funp void (*)() */

typedef struct _TBLCmd_Task			// ｺﾏﾝﾄﾞ処理ﾀｽｸ用ﾃｰﾌﾞﾙ
{
	char		TaskName[8] ;		// ﾃｰﾌﾞﾙの先頭にﾀｽｸ名称を設定
	int			RcvLen ;			// 受信データ長
	char		RcvDt[128] ;		// 受信データバッファ
	char		SndDt[256] ;		// 送信データバッファ
	long		DumpAdrs ;			// 次回ダンプアドレス

} TBLCmd_Task ;

typedef struct	_TCMDTBL {			/* ｺﾏﾝﾄﾞﾃｰﾌﾞﾙ */
	char	*Cmd;					/* ｺﾏﾝﾄﾞ */
	char	*Help;					/* Help */
	int		Mode;					/* 動作ﾓｰﾄﾞ  0:常時動作, 1:通常のみ, 2:ﾃｽﾄﾓｰﾄﾞのみ */
	funp	CmdFunc;				/* ｺﾏﾝﾄﾞ関数 */
} TCMDTBL;

typedef	struct	_SYMBOLTBL {		/* ｼﾝﾎﾞﾙﾃｰﾌﾞﾙ */
	char	*Symbol ;				/* ｼﾝﾎﾞﾙ */
	long	Adrs ;					/* ｱﾄﾞﾚｽ */
	int		Size ;					/* ﾃﾞｰﾀ長 */
} SYMBOLTBL ;

char* strtok2(const char* s1, const char* s2);
//*******************************************************************************
//			関数プロトタイプ宣言
//*******************************************************************************
void	Cmd_puts(const char *s);
bool	SerialGetc(uint8_t * const ch);
int		GetNum(char *dt, unsigned long *val) ;
int		GetDecimal(char *dt, int *val);
int		GetDouble(char *dt, double *val);
void	Cmd_Receive(uint8_t dt);
funp	Cmd_Analyze();
void	Cmd_HELP();
void	Cmd_DebugPrint(void);
void	Cmd_Version();
void    Cmd_SetRtc();
void	Cmd_Dump();
void    Cmd_FlashErase();
void	Cmd_FlashWrite();
void	Cmd_SystemReset();
void 	Cmd_RestStart();	//外部ソースから参照する20191127
void 	Cmd_Halt();
void	Cmd_LimitS();
void	Cmd_Enc();
void	Cmd_Microstep();
void	Cmd_Motortest();
void	Cmd_Mposition();
void	Cmd_Motormove();
void	Cmd_SetSerialID();
void	Cmd_MonitorMode();
void 	Cmd_MotorSetlimit();
void	Cmd_Wait();
void	Cmd_Base64();
void	Cmd_Inverter();
void	Cmd_Interrupt();
void	Cmd_HomeP();
void	Cmd_GoCalibration();
void	Cmd_MotorJog();
void	Cmd_SetPPS();
void	Cmd_ReadPPS();
void 	Cmd_Chk();
void 	Cmd_Chu();
void	Cmd_Cut();
void	Cmd_EepromTest();
void	Cmd_MTrace();
void	Cmd_Trace();
void	Cmd_Thick();
void	Cmd_DDataPrint();
void	Cmd_Pump();
void	Cmd_Stop();
static void	Cmd_EditPara(void);
void 	out_Status(bool);
void	Cmd_SetTMC();
void	Cmd_PiSend();

#if 1
static uint32_t IapGetSecNum(uint32_t addr);
fmc_state_enum IapEraseSector(uint32_t addr_start, uint32_t addr_end);
int32_t IapFlashWrite(uint32_t dwAddr, uint32_t dwLen, uint8_t *pbyBuf);	//中華サイトから https://icode.best/i/56238545226441
#else
static uint32_t IapGetSecNum(uint32_t addr) __attribute__((section(".exccmram")));
fmc_state_enum IapEraseSector(uint32_t addr_start, uint32_t addr_end) __attribute__((section(".exccmram")));
int32_t IapFlashWrite(uint32_t dwAddr, uint32_t dwLen, uint8_t *pbyBuf) __attribute__((section(".exccmram")));
#endif

//*******************************************************************************
//			コマンド定数
//*******************************************************************************
 const	TCMDTBL	tCmdTbl[] = {
		//基本
		{"HALT"  ," Halt                  HALT\r\n"						, 0, &Cmd_Halt	},
		{"RESET" ," System Reset          RESET\r\n"	                , 0, &Cmd_SystemReset	},
		{"HELP"	 ," Command Help          HELP\n"					    , 0, &Cmd_HELP			},
		{"DBGP"  ," DebugPrint mode set   DBGP 0/1\r\n"					, 0, &Cmd_DebugPrint    },
		{"VER"	 ," Version               VER\r\n"				        , 0, &Cmd_Version       },
//		{"RTC"   ," Set RTC               RTC [yyyy,mm,dd,hh,mm,ss]\r\n", 0, &Cmd_SetRtc        },
//		{"SSID"  ," Set Serial ID         SSID pwd [,id]\r\n"	        , 0, &Cmd_SetSerialID	}, //IDは 1 ～ 9999999

		//ここからIO系////
		{"LSMON" ," Limit Switch Monitor  LSMON [C]\r\n"     	        , 0, &Cmd_LimitS        },   
		{"ENMON" ," Encoder Monitor       ENMON [C/R]\r\n"	            , 0, &Cmd_Enc			},
		{"MPOS"  ," Motor Position        MPOS [R,D]\r\n"               , 0, &Cmd_Mposition		},	//引数なし=表示だけ、R=全軸リセット
		{"MTST"  ," Motor Test            MTST motor,cur,ppm,F/B,step\r\n",0,&Cmd_Motortest		},
		{"MMOV"  ," Motor Move            MMOV motor,position\r\n"      , 0, &Cmd_Motormove		},
		{"TMC"   ," TMC Stall Threshold   TMC ihold,irun,thres.\r\n"    , 0, &Cmd_SetTMC		},

		//ここからアプリ系////
		{"HOME"  ," Go Home Position      HOME A/X/Z/B/T/C\r\n"	,		  0, &Cmd_HomeP			},
		{"GCAL"  ," Go Calibration        GCAL Stone(1-9)[,M/J/L]\r\n"	, 0, &Cmd_GoCalibration	},
		{"INVT"  ," Inverter Control      INVT [F/B,rpm]\r\n"			, 0, &Cmd_Inverter		},
		{"CHK"   ," Chuck Control         CHK O/C/M/T\r\n"				, 0, &Cmd_Chk			},
		{"CHU"   ," New Chuck Control     CHU [A/T/O/step]\r\n"			, 0, &Cmd_Chu			},
		{"CUT"	 ," Cut(test)             CUT\r\n"						, 0, &Cmd_Cut			}, //
		{"MTRC"  ," Material Trace        MTRC\r\n"						, 0, &Cmd_MTrace        },
		{"TRC"   ," Trace                 TRC [A/T]\r\n"				, 0, &Cmd_Trace	        },
		{"THI"   ," Thickness             THI [R]\r\n"   		 		, 0, &Cmd_Thick	        },
		{"PMP"   ," Pump (Alternate)      PMP\r\n"   					, 0, &Cmd_Pump	        },

		//ここからデバッグ系///
//		{"WAIT"  ," WAIT Test             WAIT ms\r\n"				    , 0, &Cmd_Wait			},
		{"INTR"  ," Interrupt Control     INTR\r\n"	      				, 0, &Cmd_Interrupt		},
		{"JOG"   ," Jog Move              JOG B/X/Z/T/L\r\n"            , 0, &Cmd_MotorJog		},	//モーターJOG駆動
		{"BSE"   ," BASE64 Test           BSE\r\n"					    , 0, &Cmd_Base64		},
		{"EEP"   ," EEPROM Test           EEP D/R/M\r\n"	           	, 0, &Cmd_EepromTest   	}, //EEPROMのテスト
		{"EPL"   ," Edit Parameter        EPL [No,Data]\r\n"			, 0, &Cmd_EditPara      },
		{"PPS"   ," Read PPS              PPS\r\n"						, 0, &Cmd_ReadPPS		},
		{"STP"   ," Stop                  STP\r\n"						, 0, &Cmd_Stop			},
		{"SPI"   ," Send Command to RPi   SPI TEST1/RSTT\r\n"		    , 0, &Cmd_PiSend		},
//		{"DDP"   ," Debug Data Print      DDP\r\n"						, 0, &Cmd_DDataPrint    },
		{(char*)ENDMK	,(char*)ENDMK								    , 0, NULL				}
};

 //*******************************************************************************
 //			コマンド処理タスクテーブル定義
 //*******************************************************************************
 TBLCmd_Task		Cmd ;				// ｺﾏﾝﾄﾞ処理ﾀｽｸ用ﾃｰﾌﾞﾙ

static char usbLogStr[3][128] = {"", "", "" };	//USB出力用のログ DebugPrint2()

char ConsoleVersionStr[16 + 5] = { "2026/09/04-A" };
char SerialID[7 + 1];	//7桁＋NULL シリアル番号

//#ifdef NEW_DEBUG
// int debugflg = 1;	//デバッグ出力をどこにするか?　0:なし、1:COM3、2:USBメモリ
//#else
 int debugflg = 1;	//仮
//#endif
static volatile uint32_t TimerCnt;
static long UploadSize; //アップロードされたアプリのサイズ
int DebugFlg =0;	//脱調テスト用のフラグ Mashida
int r_pos_dbg[5]; //R軸原点チェック Mashida
static int lsFlg = FALSE;		//センサーモニタフラグ
static int enmonFlg = FALSE;	//エンコーダーモニタフラグ
int AutoSwich = 0;		//自動テスト
int OutStep;			//形状検査データ間引き
char DeviceID[24 + 1];	//デバイスID 96 bit = 12バイト
uint8_t *UploadFirmwareCodeArea = (uint8_t *)EXT_FREE_SDRAM;	//ファームウェア書き換え用
//uint8_t *UploadCutDataArea =    (uint8_t *)EXT_FREE_SDRAM;	//切削データ用バッファ
 
//int BisSpeedSet1 = 0;		//B軸速度1
//int BisSpeedSet2 = 0;		//B軸速度2

//static uint8_t  b_hp, x_hp, z_hp, c_hp, u_hp, v_hp;
  static uint8_t  b_hp, x_hp, z_hp, c_hp, r_z, l_hp, jogPush;
static int16_t encR, encL;


#define WRITE_FLAG     (1 << 7)	// write flag
#define REG_GSTAT      0x01
#define REG_CHOPCONF   0x6C
#define REG_DRVSTATUS  0x6F
 //********************************************************************
 //	名称	：テストｺﾏﾝﾄﾞ処理ﾒｲﾝ
 //	処理概要：ｺﾏﾝﾄﾞ処理ﾀｽｸの処理を統括する
 //	引数	：無し
 //	戻り値	：void
 //********************************************************************
 void	TestCommand(void)
 {
	uint8_t dt;
//	uint8_t motor, stt;
	static uint8_t b_hp_, x_hp_, z_hp_, c_hp_, r_z_, l_hp_, jogPush_;
	static int16_t encR_, encL_;

	 // SIOからのデータ入力を確認する
 	bool flg = SerialGetc(&dt) ;

	//データがあればコマンド解析処理
 	if(flg == TRUE)
 	{
		///// 各モーターが動作中ならCRで停止 ////////
		if (dt == '\r' || dt == '\n')	//CR or LFを受信したら…
		{
			//モータく駆動フラグをOFFにして、モータを止める
			if (motorB_active) {
			//	motor = B_MOTOR;
				motorB_active = false;
				mecha_b_motor(MotorDirStop);
				BaseIntervalSet(DefaultPPS);
				Cmd_puts("\nB_MOTOR_STOP\n$");
				return;
			}
			if (motorX_active) {
			//	motor = X_MOTOR;
				motorX_active = false;
				mecha_x_motor(MotorDirStop);
				BaseIntervalSet(DefaultPPS);
				Cmd_puts("\nX_MOTOR_STOP\n$");
				return;
			}
			if (motorZ_active) {
			//	motor = Z_MOTOR;
				motorZ_active = false;
				mecha_z_motor(MotorDirStop);
				BaseIntervalSet(DefaultPPS);
				Cmd_puts("\nZ_MOTOR_STOP\n$");
				return;
			}
			if (motorT_active) {
			//	motor = T_MOTOR;
				motorT_active = false;
				mecha_t_motor(MotorDirStop);
				BaseIntervalSet(DefaultPPS);
				Cmd_puts("\nT_MOTOR_STOP\n$");
				return;
			}
			if (motorL_active) {
			//	motor = L_MOTOR;
				motorL_active = false;
				mecha_l_motor(MotorDirStop);
				BaseIntervalSet(DefaultPPS);
				Cmd_puts("\nL_MOTOR_STOP\n$");
				return;
			}
			if (motorCK_active) {
				motorCK_active = false;
				mecha_ck_motor(MotorDirStop);
				BaseIntervalSet(DefaultPPS);
				Cmd_puts("\nCK_MOTOR_STOP\n$");
				return;
			}
			//	fprintf(stdout, "\r\n");
		//	Cmd_puts(OKStr);
		}
		Cmd_Receive(dt); //コマンド解析
 	}

	//モニターモード時のステータス出力
	if (monitorMode == TRUE)
	{
		//最速で200ms間隔
		if ((common_timer - TimerCnt) > TIMEms(200)) {
			//情報を表示する
			//out_Status(false);
			TimerCnt = common_timer;
		}
	}

	//エンコーダーモニタフラグがONなら表示
	if (enmonFlg == TRUE) 
	{
		encR_ = enc_getval(ENC_R);
		encL_ = enc_getval(ENC_L);
		//比較して、違うのがあったら表示する
		if (encR_ != encR || encL_ != encL) {
			sprintf(Cmd.SndDt, "%6d,%6d\r\n", encR, encL);

		//	sprintf(Cmd.SndDt, "%6d,%6d\r\n", enc_getval(ENC_R), enc_getval(ENC_L));
		//	sprintf(Cmd.SndDt, "%6d,%6d,%6d\r\n", enc_getval(ENC_R), enc_getval(ENC_L), jog_getval()); //JOG情報
		//	sprintf(Cmd.SndDt, "%6d,%6d,ADC=%d\r\n", enc_getval(ENC_R), enc_getval(ENC_L), adc_getvalue(ADC_CHUCK)); //ADC
			Cmd_puts(Cmd.SndDt);
			encR = encR_;
			encL = encL_;
		}
	}
	//センサーモニタフラグがONなら表示
	if (lsFlg == TRUE)
	{
		//LSの内容をローカル変数に読み出す
		b_hp_ = !digital_read(GPIO_SEN_BHP);
		x_hp_ = !digital_read(GPIO_SEN_XHP);
		z_hp_ = !digital_read(GPIO_SEN_ZHP);
		c_hp_ = !digital_read(GPIO_SEN_CHP);
		r_z_  = !digital_read(GPIO_SEN_RZ);
		l_hp_ = !digital_read(GPIO_SEN_LHP);
		jogPush_ = !digital_read(GPIO_JOG_S);
		//比較して、違うのがあったら表示する
		if (b_hp_ != b_hp || x_hp_ != x_hp || z_hp_ != z_hp || c_hp_ != c_hp || r_z_ != r_z || l_hp_ != l_hp || jogPush_ != jogPush) {
			sprintf(Cmd.SndDt, "B:%d X:%d Z:%d C:%d R:%d L:%d JOG:%d\r\n", b_hp_, x_hp_, z_hp_, c_hp_, r_z_, l_hp_, jogPush_);
			Cmd_puts(Cmd.SndDt);
			b_hp = b_hp_;
			x_hp = x_hp_;
			z_hp = z_hp_;
			c_hp = c_hp_;
			r_z =  r_z_;
			l_hp = l_hp_;
			jogPush = jogPush_;
		}
	}
 }

 //********************************************************************
 //	名称	：受信データ蓄積
 //	処理概要：文字列をバッファへ蓄える。
 //			  終端を検出したら、コマンドを解析し、各処理へ遷移する
 //	引数	：uchar dt	受信文字
 //	戻り値	：なし
 //********************************************************************
  void	Cmd_Receive(uint8_t dt)
 {
 	funp	CmdFunc; /* ｺﾏﾝﾄﾞ関数 */

	// エコーバック
	serial_write(com3, dt);
 	if(dt == '\n')
 	{ // 改行(LF)
 		if(Cmd.RcvLen > 0){
 			Cmd.RcvDt[Cmd.RcvLen] = 0 ;
 			CmdFunc = Cmd_Analyze() ;		// コマンド解析
 			if(CmdFunc == 0) {			// コマンド未定義
				Cmd_puts("undefine command !!\r\n$");
			}
 			else {
 				CmdFunc() ;					// コマンド処理実行
 			}
 			Cmd.RcvLen = 0 ;
 		}
 		else{
			Cmd_puts("$");
		}
 	}
 	else if((dt == '\r')				// 復帰 (C/R)
 	     ||(dt == '\0')				// 00h
 	     || (dt == CTRL_C)				// CTRL-C
 	     || (dt == CTRL_S)				// CTRL-S
 	     || (dt == CTRL_Q)				// CTRL-Q
 	     || (dt == '\xFF')) {			// FFh
 	     // 無効データ
 	}
 	else if(dt == '\x08') {				// BS
 		if(Cmd.RcvLen) {
 			Cmd.RcvLen-- ;
 			Cmd_puts(" \x08");
 		}
 	}
 	else {
 		if(Cmd.RcvLen < sizeof(Cmd.RcvDt)-1) {
 			Cmd.RcvDt[Cmd.RcvLen] = toupper(dt) ;
 			Cmd.RcvLen++ ;
 		}
 	}
 }

 //********************************************************************
 //	名称	：コマンド解析
 //	処理概要：受信した文字列からコマンドを取出し対応する処理関数を求める
 //	引数	：なし
 //	戻り値	：コマンド処理関数
 //********************************************************************
funp Cmd_Analyze()
 {
 	char	*tok ;
 	int		ii, len ;

 	tok = strtok2(Cmd.RcvDt, " ");
 	for(ii = 0 ; tok && tCmdTbl[ii].Cmd != (char*)ENDMK ; ii++) {
 		len = strlen(tCmdTbl[ii].Cmd) ;
		/* ｺﾏﾝﾄﾞ一致 */
 		if(strncmp(tCmdTbl[ii].Cmd, tok, len) == 0)
 		{
 			//長さが一致すること
 			if(strlen(tok) == len)
			{
	 			return(tCmdTbl[ii].CmdFunc) ;	/* ｺﾏﾝﾄﾞ関数 */
			}
 		}
 	}
 	return(0) ;
 }


/********************************************************************************/
//	トークン取得関数
/********************************************************************************/
 char *strtok2 (const char *s1, const char *s2)
{
	static char	*top = NULL, *next = NULL ;

	if(s1 != NULL) {
		top = (char*)s1 ;
	}
	else if(top == NULL) {
		return(NULL) ;
	}
	else {
		if(next == NULL) return(NULL) ;
		top = next+1 ;
	}

	next = strpbrk(top, s2) ;
	if(next != NULL) {
		*next = 0 ;
	}
	while(*top == ' ') top++ ;	// 余分なスペースを除去
	return(top) ;
}

/********************************************************************************/
/*		パラメータの設定値を読み出す。											*/
/*			最後の'H'の文字がある時、HEX入力と見なす							*/
/*				入力：char *dt		解析を開始する位置							*/
/*				出力：ulong *val	取得した値を格納							*/
/*				戻り：-1	入力データ誤り										*/
/*					   0	入力データ無し（省略）								*/
/*					   1	入力データ変換										*/
/********************************************************************************/
int	GetNum(char *dt, unsigned long *val)
{
	int		ii, len ;
	unsigned long	xx ;

	len = strlen(dt) ;
	if(!len) return(0) ;
	if(dt[len-1] == 'H') {				// HEX入力
		for(ii = 0, xx = 0L ; ii < (len - 1) ; ii++) {
			xx <<= 4 ;
				 if('0' <= dt[ii] && dt[ii] <= '9') xx += dt[ii] - '0' ;
			else if('A' <= dt[ii] && dt[ii] <= 'F') xx += dt[ii] - '7' ;
			else{
				return(-1) ;				// 入力誤り
			}
		}
	}
	else if((dt[0] == '0') && (dt[1] == 'X')) {	// HEX入力
		for(ii = 2, xx = 0L ; ii < len ; ii++) {
			xx <<= 4 ;
				 if('0' <= dt[ii] && dt[ii] <= '9') xx += dt[ii] - '0' ;
			else if('A' <= dt[ii] && dt[ii] <= 'F') xx += dt[ii] - '7' ;
			else{
				return(-1) ;				// 入力誤り
			}
		}
	}
	else {								// DEC入力
		for(ii = 0, xx = 0L ; ii < len ; ii++) {
			xx *= 10 ;
			if('0' <= dt[ii] && dt[ii] <= '9') xx += dt[ii] - '0' ;
			else{
				return(-1) ;				// 入力誤り
			}
		}
	}
	*val = xx ;
	return(1) ;
}

/// <summary>
/// デシマル専用、パラメータの設定値を読み出す　マイナス対応
/// </summary>
/// <param name="dt"></param>
/// <param name="val"></param>
/// <returns></returns>
int	GetDecimal(char *dt, int *val)
{
	int	ii, len;
	int	xx;

	len = strlen(dt);
	if (!len) return(0);
	//マイナス符号あり
	if (dt[0] == '-') {
		for (ii = 1, xx = 0; ii < len; ii++) {
			xx *= 10;
			if ('0' <= dt[ii] && dt[ii] <= '9') xx += dt[ii] - '0';
			else {
				return(-1);				// 入力誤り
			}
		}
		*val = -xx;
	}
	//マイナス符号なし
	else {
		for (ii = 0, xx = 0; ii < len; ii++) {
			xx *= 10;
			if ('0' <= dt[ii] && dt[ii] <= '9') xx += dt[ii] - '0';
			else {
				return(-1);				// 入力誤り
			}
		}
		*val = xx;
	}
	return(1);
}


//
// 実数をパラメータを実数として読み出す
//
int	GetDouble(char *dt, double *val)
{
	double	x;
	int i,len;

	len = strlen(dt) ;
	if(!len) return(FALSE);	//文字列長 0ならエラー

	for(i=0;i<len;++i){
		if('0' <= dt[i] && dt[i] <= '9'){
			;
		}
		else{
			if(dt[i]!='-' && dt[i]!='+' && dt[i]!='.' && dt[i]!=' '){
				return FALSE;
			}
		}
	}
    /* 変換 */
    x = atof(dt);
    *val=x;
	return TRUE;
}

///////////////////////////////
////ここからコマンド記述 //////
///////////////////////////////

//********************************************************************
//	名称	：ヘルプコマンド処理
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void	Cmd_HELP()
{
	int		ii ;

	for(ii = 0 ; tCmdTbl[ii].Help != (char*)ENDMK ; ii++) {
		Cmd_puts(tCmdTbl[ii].Help) ;
	}
	Cmd_puts(OKStr) ;
}

//static bool usb_memory_exist = false;

//********************************************************************
//	名称	：DebugPrintのモードセット処理
//	処理概要：引数 0:何もしない、1:COM1に出力、2:USBメモリにログ出力
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_DebugPrint(void) {
	char	*tok;

	tok = strtok2(NULL, ",");
	if (tok == NULL)
	{
		//パラメータなしなら、現在のモードを表示
		sprintf(Cmd.SndDt, "Mode=%d\r\n", debugflg);
		Cmd_puts(Cmd.SndDt);
	}
	else if (*tok == '0') {
		debugflg = 0;
	}
	else if (*tok == '1') {
		debugflg = 1;
	}
	else {
		Cmd_puts("Bad Motor!!\r\n$");
		return;
	}
	Cmd_puts(OKStr);
}


void DebugPrint( const char* format, ...)
{
	if (debugflg == 1) {
		va_list args;
		va_start(args, format);
		vprintf(format, args);
		va_end(args);
	}
	else;
}

/// <summary>
/// デバッグプリント(レベル付きバージョン)
/// </summary>
/// <param name="level"></param>
/// <param name="format"></param>
/// <param name=""></param>
void DebugPrint2(int level, const char* format, ...)
{
	va_list args;

	//フラグによって、COM3に出力
	if ((level == LEVEL_DEBUG && debugflg == 1) || 
			(level == LEVEL_INFO && debugflg == 1) ||
				(level == LEVEL_ERROR)) {
		va_start(args, format);
		vprintf(format, args);
		va_end(args);
	}

	// "INFO" と "ERROR"はUSBに出力する
	if (level == LEVEL_INFO || level == LEVEL_ERROR) {
		//出力フォーマット
		char logmsg[128 - 9];
		va_start(args, format);
		vsprintf(logmsg, format, args);
		va_end(args);

		////ファイルパスを作成、日付文字列も付加
		//static char fnameStr[20];	//時計設定文字
		//sprintf(fnameStr, "%s/%02d%02d.log", drive, tm.tm_mon + 1, tm.tm_mday);	//月日

		//ログにTIMEを付加
		struct tm tm;
		clock_get(&tm);
		char buff[128 + 9];
		char timstr[10];
		sprintf(timstr, "%02d:%02d:%02d\t", tm.tm_hour, tm.tm_min, tm.tm_sec);
		strcpy(buff, timstr);
		strcat(buff, logmsg);
		//空いてる出力配列にコピーする
		for (int i = 0; i < 3; ++i) {
			if (strlen(usbLogStr[i]) == 0) {
				strcpy(usbLogStr[i], buff);
				break;
			}
		}

#if false	//割り込みでUSBに書き込む可能性がある（＝ダメ）のでメインループで書き込むことにする 20230228
		//ファイル化
		static FATFS ff;
		FIL fp;
		FRESULT rv;
		uint32_t wd = 0;
		uint8_t *ptr = buff;
		int len = strlen(buff);
		//マウント
		rv = f_mount(&ff, drive, 1);
		if (rv != FR_OK) {
			return;//失敗
		}
		//既存のファイルを書き込みモードで開きます。ファイルが無いときはファイルを作成します。
		//リード/ライト ポインタはファイルの最後尾にセットされます。
		rv = f_open(&fp, fnameStr, FA_OPEN_APPEND | FA_WRITE);
		if (rv != FR_OK) {
			f_unmount(drive); //アンマウント	
		//	f_mount(&ff, drive, 1); //OPENできなかったらマウントだけして終わり
			return; //失敗
		}
		f_write(&fp, ptr, len, &wd);
		f_close(&fp);
		f_unmount(drive); //アンマウント	
#endif
	}
}


//extern int Job1stCut(void);
//extern int KitagawaAlgorithm(bool);
//********************************************************************
//	名称	：バージョン表示コマンド処理
//	関数名	：Cmd_Version
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_Version(void)
{
//	int	i;
	uint32_t app_top_addr, app_end_addr;
	unsigned short  sum = 0;

	app_top_addr = APP_ADDRESS;
	app_end_addr = 0x80fffff;
	uint8_t val;
	//SUM計算
	for (uint32_t adr = app_top_addr; adr < app_end_addr; ++adr) {
		val = REG32(adr);
		sum += val;
	}

	//Ver表示
//	strcpy(consoleVersionStr, "0400-0101-010101");
	sprintf(Cmd.SndDt, "Ver :%s\r\n", ConsoleVersionStr);
	Cmd_puts(Cmd.SndDt);

	//sum表示
	sprintf(Cmd.SndDt, "C/S :%04X\r\n", sum);
	Cmd_puts(Cmd.SndDt);

	//デバイスID
	sprintf(Cmd.SndDt, "DEVICEID:%s\r\n", DeviceID);
	Cmd_puts(Cmd.SndDt);

	//シリアル番号ID
	sprintf(Cmd.SndDt, "SERIALID:%s\r\n", SerialID);
	Cmd_puts(Cmd.SndDt);

	////USBステータス USBないとき：0、あるとき：8
	//sprintf(Cmd.SndDt, "USB:%d\r\n", usb_host_msc.cur_state);
	//Cmd_puts(Cmd.SndDt);
	//Cmd_puts(OKStr);
//	Job1stCut();

//	KitagawaAlgorithm(true);
}


//********************************************************************
//	名称	：時計のセット
//	処理概要：引数なし：時刻の表示、 YYYY,MM,DD,HH,MM,SS：時刻のセット
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_SetRtc(void)
{
	char	*tok;
	struct tm tm;
	unsigned long val;

	tok = strtok2(NULL, ",");
	if (tok == NULL || (tok != NULL && GetNum(tok, &val) <= 0)) {
SHOW_TIME:
		//引数がない場合は表示だけ
		clock_get(&tm);
		sprintf(Cmd.SndDt, " %04d/%02d/%02d %02d:%02d:%02d\n",
			tm.tm_year, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
		Cmd_puts(Cmd.SndDt);
		Cmd_puts(OKStr);
		return;
	}
	else {
		int year, month, day, hour, minute, second;
		year = (int)val;  //年
		tok = strtok2(NULL, ",");
		if (tok == NULL || (tok != NULL && GetNum(tok, &val) <= 0)) {
			//月がない場合はエラー
			Cmd_puts("No Manth!\r\n");
			return;
		}
		else {
			month = (int)val;  //月
			tok = strtok2(NULL, ",");
			if (tok == NULL || (tok != NULL && GetNum(tok, &val) <= 0)) {
				//日がない場合はエラー
				Cmd_puts("No Day!\r\n");
				return;
			}
			else {
				day = (int)val;  //日
				tok = strtok2(NULL, ",");
				if (tok == NULL || (tok != NULL && GetNum(tok, &val) <= 0)) {
					//時がない場合はエラー
					Cmd_puts("No Hour!\r\n");
					return;
				}
				else {
					hour = (int)val;  //時
					tok = strtok2(NULL, ",");
					if (tok == NULL || (tok != NULL && GetNum(tok, &val) <= 0)) {
						//分がない場合はエラー
						Cmd_puts("No Minute!\r\n");
						return;
					}
					else {
						minute = (int)val;  //分
						tok = strtok2(NULL, ",");
						if (tok == NULL || (tok != NULL && GetNum(tok, &val) <= 0)) {
							//秒がない場合はエラー
							Cmd_puts("No Second!\r\n");
							return;
						}
						else {
							second = (int)val;  //秒
							bool OK = true;
							// check sanity
							if (year < 2022)
								OK = false;
							if (month < 1 || month > 12)
								OK = false;
							if (day < 1 || day > 31)
								OK = false;
							if (hour < 0 || hour > 24)
								OK = false;
							if (minute < 0 || minute > 59)
								OK = false;
							if (second < 0 || second > 59)
								OK = false;
							if (OK) {
								tm.tm_year = year;
								tm.tm_mon = month - 1;
								tm.tm_mday = day;
								tm.tm_hour = hour;
								tm.tm_min = minute;
								tm.tm_sec = second;
								tm.tm_wday = 0;
								clock_set(&tm);
								goto SHOW_TIME;
							}
						}
					}
				}
			}
		}
	}
//	Cmd_puts(OKStr);
}

//********************************************************************
//	名称	：任意のメモリ領域をダンプする（1バイトずつ）
//	関数名	：Cmd_Dump  コマンド例）>DMP 54321H,256
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_Dump(void)
{
//	uint8_t *sdram = (uint8_t *)EXT_FREE_SDRAM; //C00BB800
	int i,j;
	char	*tok;
	unsigned long val;
	uint32_t start_address;
	int length = 128;

	//第一引数はアドレス 例)"01234H"
	tok = strtok2(NULL, ",");
	if (tok == NULL || (tok != NULL && GetNum(tok, &val) <= 0)) {
		//第一引数がない場合はSDRAM
		start_address = EXT_FREE_SDRAM;//C0000000
	}
	else {
		start_address = (uint32_t)val;  //入力されたアドレスをセット
		//sprintf(Cmd.SndDt, "start_address= 0X%lX\n", start_address);
		//Cmd_puts(Cmd.SndDt);

		//第一引数があった場合は第二引数を取得する 第二引数はLength
		tok = strtok2(NULL, ",");
		if (tok == NULL || (tok != NULL && GetNum(tok, &val) <= 0)) {
			;
		}
		else {
			length = (int)val;
		}
	}
	uint8_t *dmpb = (uint8_t *)start_address;
	Cmd_puts("\n");
	sprintf(Cmd.SndDt, "ADDRESS= 0x%lX, LENGTH= %d\n", start_address, length);
	Cmd_puts(Cmd.SndDt);
	for (i = 0; ; ++i) {
		sprintf(Cmd.SndDt, "0x%08lX: ",start_address + i * 8);
		Cmd_puts(Cmd.SndDt);
		for (j = 0; j < 8; ++j) {
			sprintf(Cmd.SndDt, "%02X", dmpb[i * 8 + j]);
			Cmd_puts(Cmd.SndDt);
			if(j != 7 ) Cmd_puts(",");
		}
		Cmd_puts("\n");
		if (i * 8 + j > length) break;
	}
	Cmd_puts(OKStr);
}

//********************************************************************
//	名称	：フラッシュの削除
//	関数名	：Cmd_FlashErase  コマンド例）>
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************/
void Cmd_FlashErase(void)
{
	char	*tok;
	unsigned long val;
	uint32_t address;
	uint32_t length;
	fmc_state_enum res;

	//第一引数はアドレス 例)"01234H"
	tok = strtok2(NULL, ",");
	if (tok == NULL || (tok != NULL && GetNum(tok, &val) <= 0)) {
		//第一引数がない場合Error
		Cmd_puts("Bad Parameter!!\r\n");
		return;
	}
	else {
		address = (uint32_t)val;  //入力されたアドレスをセット
		//第一引数があった場合は第二引数を取得する 第二引数はLength
		tok = strtok2(NULL, ",");
		if (tok == NULL || (tok != NULL && GetNum(tok, &val) <= 0)) {
			;
		}
		else {
			length = (int)val;
		}
		sprintf(Cmd.SndDt, "address=0x%08lX, length=%lu ", address, length);
		Cmd_puts(Cmd.SndDt);
	}
	res = IapEraseSector(address, address + length);	//
	sprintf(Cmd.SndDt, "res=%d\n", (uint16_t)res);
	Cmd_puts(Cmd.SndDt);
	Cmd_puts(OKStr);
}

//********************************************************************
//	名称	：フラッシュへの書き込み
//	関数名	：Cmd_FlashWrite  コマンド例）>
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_FlashWrite(void)
{
	char	*tok;
	unsigned long val;
	uint32_t address;
	//fmc_state_enum res;
	int length = 64;
//	uint8_t detabuf[] = { 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77 };
	uint8_t *detabuf = UploadFirmwareCodeArea;

	//第一引数はアドレス 例)"01234H"
	tok = strtok2(NULL, ",");
	if (tok == NULL || (tok != NULL && GetNum(tok, &val) <= 0)) {
		//第一引数がない場合Error
		Cmd_puts("Bad Parameter!!\r\n");
		return;
	}
	else {
		address = (uint32_t)val;  //入力されたアドレスをセット
		//第一引数があった場合は第二引数を取得する 第二引数はLength
		tok = strtok2(NULL, ",");
		if (tok == NULL || (tok != NULL && GetNum(tok, &val) <= 0)) {
			;
		}
		else {
			length = (int)val;
		}
		sprintf(Cmd.SndDt, "address=0x%08lX, len=%d ", address, length);
		Cmd_puts(Cmd.SndDt);
	}
	int r = IapFlashWrite(address, length, detabuf);
	sprintf(Cmd.SndDt, "res=%d\n", r);
	Cmd_puts(Cmd.SndDt);
	Cmd_puts(OKStr);
}


//***********************************************************************************
//	名称	：シリアル番号をROMに書き込む
//	関数名	：Cmd_SetSerialID  コマンド例）>SSID 1234567
//	処理概要：OTP(ワンタイムプログラマブルバイト）領域(0x1FFF7800～0x1FFF79FC)に書き込む   　
//	引数	：シリアル番号（最大7桁の整数）
//	戻り値	：書き込んだブロック数（0-128）を返す
//**********************************************************************************
void Cmd_SetSerialID(void)
{
	char	*tok;
	unsigned long val;
	uint32_t start_address;
	uint32_t pwd;
//	fmc_state_enum res;
	uint32_t serial_id;
	uint8_t detabuf[4];

	//ここからスタートして最後に書かれている値の後ろに書き込む
	start_address = 0x1FFF7800; //OTPエリア
//	start_address = 0x800C020; //失敗したので空いてる箇所

	uint32_t *sid = (uint32_t *)start_address;
	uint16_t block = 0;  // 0 - 128 ブロック

	//128ブロックを走査
	for (block = 0; block < 128; ++block) {
		uint32_t idval = (uint32_t)sid[block];
		if (idval == (uint32_t)0xffffffff) {
			break;
		}
	}

	//第1引数はパスワード "1932"
	tok = strtok2(NULL, ",");
	if (tok == NULL || (tok != NULL && GetNum(tok, &val) <= 0)) {
		//第一引数がない場合
		val = 0;
		//Cmd_puts("Bad Parameter!!\r\n");
		//return;
	}
	pwd = (uint32_t)val;  //PWDを取得

	//第2引数(シリアル番号)を取得する
	tok = strtok2(NULL, ",");
	if (tok == NULL || (tok != NULL && GetNum(tok, &val) <= 0)) {
		//第2引数がない場合は現在の値を返す
		if (block == 0) {
			//一つも書かれていない時の時
			sprintf(Cmd.SndDt, "No ID!\n");
			Cmd_puts(Cmd.SndDt);
			Cmd_puts(OKStr);
			return;
		}
		else if (block == 128) {
			//満杯の時
			sprintf(Cmd.SndDt, "ID ROM space was full!\n");
			Cmd_puts(Cmd.SndDt);
			//満杯のときは、128ブロックのIDをとりあえずシリアル番号とする
			uint32_t idval = (uint32_t)sid[block-1] & (uint32_t)0x00FFFFFF;
//			sprintf(Cmd.SndDt, "Block[%d] 0x%08X,%lu\n", block - 1, idval, idval);
			sprintf(Cmd.SndDt, "Block[%u] %07lu\n", block - 1, idval);
			//Cmd_puts(Cmd.SndDt);
			//Cmd_puts(OKStr);
			//return;
		}
		else {
			uint32_t idval = (uint32_t)sid[block - 1] & (uint32_t)0x00FFFFFF;
//			sprintf(Cmd.SndDt, "Block[%d] 0x%08X,%lu\n", block - 1, idval, idval);
			sprintf(Cmd.SndDt, "Block[%u] %07lu\n", block - 1, idval);
		}
		Cmd_puts(Cmd.SndDt);
		Cmd_puts(OKStr);
		return;
	}

	if (block == 128) {
		sprintf(Cmd.SndDt, "ID ROM space was full!\n");
		Cmd_puts(Cmd.SndDt);
		Cmd_puts(OKStr);
		return;
	}
	//以下、引数2まであった場合//////
	serial_id = (uint32_t)val;	//シリアル番号を取得
	if (serial_id == 0 || serial_id > 9999999) {
		sprintf(Cmd.SndDt, "ID out of range!\n");
		Cmd_puts(Cmd.SndDt);
		Cmd_puts(OKStr);
		return;
	}

	//パスワードが違うければエラー
	if (pwd != 1932) {
		sprintf(Cmd.SndDt, "Incorrect Password!\n");
		Cmd_puts(Cmd.SndDt);
		Cmd_puts(OKStr);
		return;
	}
	//シリアル番号の書き込み
	uint32_t length = 4;
	uint8_t b;
	uint32_t address = start_address + block * 4;
	b = serial_id & 0x000000ff;
	detabuf[0] = b;
	b = (serial_id & 0x0000ff00) >> 8;
	detabuf[1] = b;
	b = (serial_id & 0x00ff0000) >> 16;
	detabuf[2] = b;
	//b=(serial_id & 0xff000000) >> 24;
	b = (0xff000000) >> 24; //予備としてFFのままにしておく
	detabuf[3] = b;
	sprintf(Cmd.SndDt, "Block=%u,address=0x%08lX,ID=%07ld\n", block, address, serial_id);
	Cmd_puts(Cmd.SndDt);

	int r = IapFlashWrite(address, length, detabuf);
	if (r == 0) {
		sprintf(Cmd.SndDt, "ID write success\n");
	}
	else {
		sprintf(Cmd.SndDt, "ID write failed! [%d]\n", r);
	}
	Cmd_puts(Cmd.SndDt);
	Cmd_puts(OKStr);
}


//********************************************************************
//	名称	：システムリセットする（0x8000000）
//　参考サイト　https://michaeltien8901.github.io/2020/05/30/Jump-to-Internal-Bootloader-STM32F4.html
//	関数名	：Cmd_SystemReset
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_SystemReset(void)
{
	//アプリからマイブートにジャンプしたらシリアルの受信ができなくなる（原因不明）
	//だが、システムリセットしたら、普通にマイブートが起動した。
	//しかも、SDRAMの状態は保持されていたので、プログラム書き込みに使える！
#if 1
	NVIC_SystemReset();
#else
	volatile uint32_t addr = 0x8000000; //Boot loader (0x1FFF0000～0x1FFF7FFF) 

//	HAL_RCC_DeInit(); //(USE_HAL_DRIVER)を使っている場合
#if defined(USE_STDPERIPH_DRIVER)	//CMSIS\GD\GD32F4xx\Include\gd32f4xx.h で宣言している
	rcu_deinit();	//G32FFの場合
#endif
	/** Step: Disable systick timer and reset it to default values */
	SysTick->CTRL = 0;
	SysTick->LOAD = 0;
	SysTick->VAL = 0;

	//割り込みの禁止
//	__disable_irq();	//コメントアウトしたら「Bootへジャンプ」 成功した

	//メモリ再配置レジスタをセット
//	00：0x0000 0000 にメインフラッシュメモリがマッピングされます。
//	01：0x0000 0000 にシステムフラッシュメモリがマッピングされます。
//	10：0x0000 0000 に FSMC バンク 1（NOR / PSRAM 1 および 2） マッピングされます。
//	11：0x0000 0000 に組み込み SRAM（SRAM1） マッピングされます。
	SYSCFG_CFG0 = 0x00;	//メインフラッシュメモリ
//	SYSCFG_CFG0 = 0x01;	//システムフラッシュメモリ

	//ここでベクターテーブルの再配置をする
//	nvic_vector_table_set(NVIC_VECTTAB_FLASH, 0x0);

	//ジャンプアドレスをシステムメモリのリセットアドレス（基準アドレス＋4）にセットする
	void(*SysMemBootJump)(void) = (void(*)(void)) (*((uint32_t *)(addr + 4))); //このやり方 正しかった

	//スタックポインタを基準アドレスにする
	__set_MSP(*(uint32_t *)addr);

	//ブートにジャンプ
	SysMemBootJump();
#endif
}

//********************************************************************
//	名称	：HALTする
//	関数名	：Cmd_Halt
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_Halt(void)
{
	__asm volatile ("wfi");
	///* PMU（電源管理ユニット）のクロックを有効化 */
	//rcu_periph_clock_enable(RCU_PMU);
	//pmu_to_deepsleepmode(PMU_LDO_NORMAL,PMU_LDO_LOWPOWER, WFE_CMD);
}

//********************************************************************
//	名称	：リミットスイッチモニタ
//	関数名	：Cmd_LimitS
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_LimitS()
{
	char* tok;
	tok = strtok2(NULL, ",");

	//引数Cなら連続
	if (*tok == 'C') {
		lsFlg = TRUE;
		sprintf(Cmd.SndDt, "LS Flag ON\r\n");
		Cmd_puts(Cmd.SndDt);
	}
	//引数なければ
	else {
		//センサーモニタフラグOFFする
		lsFlg = FALSE;
	}
	//いっかい表示
	b_hp = !digital_read(GPIO_SEN_BHP);
	x_hp = !digital_read(GPIO_SEN_XHP);
	z_hp = !digital_read(GPIO_SEN_ZHP);
	c_hp = !digital_read(GPIO_SEN_CHP);
	r_z = !digital_read(GPIO_SEN_RZ);
	l_hp = !digital_read(GPIO_SEN_LHP);
	jogPush = !digital_read(GPIO_JOG_S);
	sprintf(Cmd.SndDt, "B:%d X:%d Z:%d C:%d R:%d L:%d JOG:%d\r\n", b_hp, x_hp, z_hp, c_hp, r_z, l_hp, jogPush);
	Cmd_puts(Cmd.SndDt);
	Cmd_puts(OKStr);
}

//********************************************************************
//	名称	：エンコーダーのモニタ
//	関数名	：Cmd_Enc
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_Enc(void)
{
	char	*tok;

//	digital_write(GPIO_ENC_SW, 1);
	digital_write(GPIO_ENC_SW, 0);	//こっちが有効
	tok = strtok2(NULL, ",");

	//引数=Rならリセット
	if (*tok == 'R') {
		enc_setval(ENC_R, 0);	//Rエンコーダリセット
		enc_setval(ENC_L, 0);	//Lエンコーダリセット
	}
	//引数Cなら連続
	else if (*tok == 'C') {
		enmonFlg = TRUE;
		sprintf(Cmd.SndDt, "Encoder Flag ON\r\n");
		Cmd_puts(Cmd.SndDt);
	}
	//引数なければ
	else {
		enmonFlg = FALSE;	//モニタフラグをOFFする
		sprintf(Cmd.SndDt, "Encoder Flag OFF\r\n");
		Cmd_puts(Cmd.SndDt);
	}
	//いっかい表示
	encR = enc_getval(ENC_R);
	encL = enc_getval(ENC_L);
	sprintf(Cmd.SndDt, " encR , encL\r\n");
	Cmd_puts(Cmd.SndDt);
	sprintf(Cmd.SndDt, "%6d,%6d\r\n", encR, encL);
	Cmd_puts(Cmd.SndDt);
	Cmd_puts(OKStr);
}

//********************************************************************
//	名称	：モーターのマイクロステップを設定
//	関数名	：Cmd_Microstep
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_Microstep(void)
{

	//スタイラス補正
	stylus_revise(TraceData, SampleTraceData);

	for (int i = 0; i < 1200; ++i) {
		fprintf(stdout, "%4d,%d,%d,%d,%d\r\n", i, SampleTraceData[i], TraceData[i], RescanData[i], RescanCount[i]);
	}
	Cmd_puts(OKStr);


	/*
	char	*tok;
	unsigned long step;

	// ステップ
	tok = strtok2(NULL, ",");
	if (tok == NULL || (tok != NULL && GetNum(tok, &step) <= 0)) {
		//引数ないときは現在の設定値
		if (Mres == 6)  step = 4;
		if (Mres == 5)  step = 8;
		if (Mres == 4)  step = 16;
		if (Mres == 3)  step = 32;
		sprintf(Cmd.SndDt, "Step=%d\r\n", step);
		Cmd_puts(Cmd.SndDt);
		Cmd_puts(OKStr);
		return;
	}
	if(step != 4 && step != 8 && step != 16 && step != 32){
		Cmd_puts("Step= 4 or 8 or 16 or 32!!\r\n$");
		return;
	}

	//実行
	if(step == 4)  Mres = 6;
	if(step == 8)  Mres = 5;
	if(step == 16) Mres = 4;
	if(step == 32) Mres = 3;
	motor_initial();
	Cmd_puts(OKStr);
	*/
}

// ********************************************************************
//	名称	：モーターポジションリセット
//	関数名	：Cmd_Mposition
//	処理概要：
//	引数	：なし
//	戻り値	：なし
// ********************************************************************
void Cmd_Mposition(void)
{
	char* tok;
	tok = strtok2(NULL, ",");
	double x_distance;
	double z_distance;

	//引数なしなら表示だけ
	if (tok == NULL)
	{
		; //なんもしない
	}
	else if (*tok == 'R') {
	//	MechaInitial();
		//引数が[R]なら、全軸リセット
		B_OriginKnown = false;
		X_OriginKnown = false;
		Z_OriginKnown = false;
		T_OriginKnown = false;
		L_OriginKnown = false;
		CK_OriginKnown = false;

		//b_position = 0; 脱調チェックができなくなるので削除
		//x_position = 0; 脱調チェックができなくなるので削除
		//z_position = 0; 脱調チェックができなくなるので削除
		t_position = -1;
		l_position = -1;
		//B_FirstOriginFlg = false;
		//X_FirstOriginFlg = false;
		//Z_FirstOriginFlg = false;
	}
	else if (*tok == 'D') {
		//引数が[D]なら、全軸無効
		motor_disable();
	}
	else {
		Cmd_puts("Bad param!!\r\n$");
		return;
	}

	x_distance = (double)X_FEEDstp(x_position);
	z_distance = (double)Z_FEEDstp(z_position);
	sprintf(Cmd.SndDt, "[B] Cur:%2d Org:%d %5d[%d]\n",
		MotNowCurB, B_OriginKnown, b_position, B_OriginShift );
	Cmd_puts(Cmd.SndDt);
	sprintf(Cmd.SndDt, "[X] Cur:%2d Org:%d %5d[%d] %6.3f(mm)\n", 
		MotNowCurX, X_OriginKnown, x_position, X_OriginShift, x_distance);
	Cmd_puts(Cmd.SndDt);
	sprintf(Cmd.SndDt, "[Z] Cur:%2d Org:%d %5d[%d] %6.3f(mm)\n",
		MotNowCurZ, Z_OriginKnown, z_position, Z_OriginShift, z_distance);
	Cmd_puts(Cmd.SndDt);
	sprintf(Cmd.SndDt, "[T] Cur:%2d Org:%d %5d\n",
		MotNowCurT, T_OriginKnown, t_position);
	Cmd_puts(Cmd.SndDt);
	//sprintf(Cmd.SndDt, "[L] Cur:%2d Org:%d %5d\n",
	//	MotNowCurL, L_OriginKnown, l_position);
	sprintf(Cmd.SndDt, "[C] Cur:%2d Org:%d %5d\n",
		MotNowCurCK, CK_OriginKnown, ck_position);
	Cmd_puts(Cmd.SndDt);
	Cmd_puts(OKStr);
}


//********************************************************************
//	名称	：モーター駆動のテスト
//	関数名	：Cmd_Motortest
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_Motortest(void)
{
	char* tok;
	char motor;
	unsigned long cur;
	unsigned long ppm;
	unsigned long step;
	int	dir;
	int multi;
	unsigned long TCOOLTHRS = 0;
	int SGT = 0;

	// どのモータ？
	tok = strtok2(NULL, ",");
	if (*tok == 'B') {
		motor = 'B';
		multi = StepMultiB;
	}
	else if (*tok == 'X') {
		motor = 'X';
		multi = StepMultiX;
	}
	else if (*tok == 'Z') {
		motor = 'Z';
		multi = StepMultiZ;
	}
	else if (*tok == 'T') {
		motor = 'T';
		multi = StepMultiT;
	}
	else if (*tok == 'L') {
		motor = 'L';
		multi = StepMultiL;
	}
	else if (*tok == 'C') {
		motor = 'C';
		multi = StepMultiCK;
	}
	else {
		Cmd_puts("Bad Motor!!\r\n$");
		return;
	}

	step = 2147400000 / multi; //エンドレス

	// 電流
	tok = strtok2(NULL, ",");
	if (tok == NULL || (tok != NULL && GetNum(tok, &cur) <= 0)) {
		Cmd_puts("Bad Current!!\r\n$");
		return;
	}

	// 回転数
	tok = strtok2(NULL, ",");
	if (tok == NULL || (tok != NULL && GetNum(tok, &ppm) <= 0)) {
		Cmd_puts("Bad PPM!!\r\n$");
		return;
	}

	// 方向
	tok = strtok2(NULL, ",");
	if (*tok == 'F') {
		dir = 1;
	}
	else if (*tok == 'B') {
		dir = 2;
	}
	else {
		Cmd_puts("Bad DIR!!\r\n$");
		return;
	}

#if false
	// ステップ
	tok = strtok2(NULL, ",");
	if (tok == NULL)
	{	//引数がなければステップ= エンドレス
		step = 2147400000 / multi;
	}
	else if (GetNum(tok, &step) <= 0) {
		Cmd_puts("Bad Step!!\r\n$");
		return;
	}
#else
	// TCOOLTHRS 	
	tok = strtok2(NULL, ",");
	if (tok == NULL) {
		TCOOLTHRS = 500;
	}
	else if (GetNum(tok, &TCOOLTHRS) <= 0) {
		Cmd_puts("Bad TCOOLTHRS!!\r\n$");
		return;
	}
	// SGT 	
	tok = strtok2(NULL, ",");
	if (tok == NULL) {
		SGT = 0;
	}
	else{
		GetDecimal(tok, &SGT);
	}

	//TPWMTHRS = thres; //一般的には、TPWMTHRS と TCOOLTHRS を同じ値（または近い値）に設定して制御モードの切り替えとストール検出の有効化を同期させます。
#endif
	//速度セット
	BaseIntervalSet((unsigned short)ppm * multi); //逓倍を掛ける

	//電流セット
	switch (motor) {
	case 'B':
		b_motor_initial_SmallCurrent((int)cur);
		break;
	case 'X':
		x_motor_initial_SmallCurrent((int)cur);
		break;
	case 'Z':
		z_motor_initial_SmallCurrent((int)cur);
		break;
	case 'T':
		//電流は変更しない
		break;
	case 'L':
		//電流は変更しない
		break;
	case 'C':
		//IRUN			
		ck_motor_initial_IHOLD_IRUN_TCOOLTHRS_(3, (int)cur, (uint32_t)TCOOLTHRS, (uint32_t)SGT);
		StallCounter = 0;
		break;
	default:
		break;
	}

	//実行
	if (dir == 1) {
		switch (motor) {
		case 'B':
			mecha_b_motor(MotorDirForward);
			motorB_active = true;
			b_manual_count = step * multi;
			break;
		case 'X':
			mecha_x_motor(MotorDirForward);
			motorX_active = true;
			x_manual_count = step * multi;
			break;
		case 'Z':
			mecha_z_motor(MotorDirForward);
			motorZ_active = true;
			z_manual_count = step * multi;
			break;
		case 'T':
			mecha_t_motor(MotorDirForward);
			motorT_active = true;
			t_manual_count = step * multi;
			break;
		case 'L':
			mecha_l_motor(MotorDirForward);
			motorL_active = true;
			l_manual_count = step * multi;
		case 'C':
			mecha_ck_motor(MotorDirForward);
			motorCK_active = true;
			ck_manual_count = step * multi;
			break;
		default:
			break;
		}
	}
	else if (dir == 2) {
		switch (motor) {
		case 'B':
			mecha_b_motor(MotorDirBackward);
			motorB_active = true;
			b_manual_count = step * multi;
			break;
		case 'X':
			mecha_x_motor(MotorDirBackward);
			motorX_active = true;
			x_manual_count = step * multi;
			break;
		case 'Z':
			mecha_z_motor(MotorDirBackward);
			motorZ_active = true;
			z_manual_count = step * multi;
			break;
		case 'T':
			mecha_t_motor(MotorDirBackward);
			motorT_active = true;
			t_manual_count = step * multi;
			break;
		case 'L':
			mecha_l_motor(MotorDirBackward);
			motorL_active = true;
			l_manual_count = step * multi;
			break;
		case 'C':
			mecha_ck_motor(MotorDirBackward);
			motorCK_active = true;
			ck_manual_count = step * multi;
			break;
		default:
			break;
		}
	}
	Cmd_puts("\r\nOK\r\n$");
}

// ********************************************************************
//	名称	：モーターを希望する位置に移動させる
//	関数名	：Cmd_Motormove
//	処理概要：
//	引数	：なし
//	戻り値	：なし
// ********************************************************************
void Cmd_Motormove(void)
{
	char* tok;
	char motor;
	int	dir;
	int pos;
	int multi;
//	int step;

	// モータ
	tok = strtok2(NULL, ",");
	if (*tok == 'B') {
		motor = 'B';
	}
	else if (*tok == 'X') {
		motor = 'X';
	}
	else if (*tok == 'Z') {
		motor = 'Z';
	}
	else if (*tok == 'T') {
		motor = 'T';
	}
	else if (*tok == 'L') {
		motor = 'L';
	}
	else if (*tok == 'C') {
		motor = 'C';
	}
	else {
		Cmd_puts("Bad Motor!!\r\n$");
		return;
	}
	// 位置
	tok = strtok2(NULL, ",");
	if (tok == NULL)
	{	//引数がなければ
		Cmd_puts("Bad Position!!\r\n$");
		return;
	}
	GetDecimal(tok, &pos);  
	////距離(mm)にする
	//GetDouble(tok, &pos);
	//step = (double)X_FEEDstp(x_position);

	//実行
	if (motor == 'B') {
		b_destination = pos;
		b_mv_phase = PhaseBegin;	//B_MOVEを発行
	}
	else if (motor == 'X') {
		x_destination = pos;
		x_mv_phase = PhaseBegin;	//X_MOVEを発行
	}
	else if (motor == 'Z') {
		z_destination = pos;
		z_mv_phase = PhaseBegin;	//Z_MOVEを発行
	}
	else if (motor == 'T') {
		t_destination = pos;
		t_mv_phase = PhaseBegin;	//
	}
	else if (motor == 'L') {
		l_destination = pos;
		l_mv_phase = PhaseBegin;
	}
	else if (motor == 'C') {
		ck_destination = pos;
		ck_mv_phase = PhaseBegin;
	}
	Cmd_puts(OKStr);
}


//********************************************************************
//	名称	：TMC2130の停止電流、運転電流、STALLしきい値をセット
//	関数名	：Cmd_SetTMC
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_SetTMC(void)
{
	char* tok;
	uint8_t stt, tstt;
	static unsigned long ihold, irun, thres = 0, sgt;

	// 引数なしのときは現在値を表示する
	tok = strtok2(NULL, ",");
	if (tok == NULL || (tok != NULL && GetNum(tok, &ihold) <= 0)) {
	//	ihold = (uint32_t)4;
	//	irun = 30;
		//tmc_read(B_MOTOR, REG_TCOOLTHRS, &stt, &thres); REG_TCOOLTHRSは読み出し不可
		//sprintf(Cmd.SndDt, "ihold=%d irun=%d TCOOLTHRS=%d TPWMTHRS=%d\n", ihold, irun, thres, TPWMTHRS);
		//Cmd_puts(Cmd.SndDt);
		//REG_TSTEPを読む
		tstt = tmc_ReadWrite(L_MOTOR, REG_TSTEP);
		fprintf(stdout, "TSTEP[%d]\n", tstt);
		////CKモータ止める
		//motorCK_active = false;
		//mecha_ck_motor(MotorDirStop);
		//BaseIntervalSet(DefaultPPS);
		//Cmd_puts("\nCK_MOTOR_STOP");
		Cmd_puts("\n$");
		return;
	}
	//第1引数あり
	else {
		//第2引数あり
		tok = strtok2(NULL, ",");
		if (tok != NULL && GetNum(tok, &irun) > 0) {
			//第3引数あり
			tok = strtok2(NULL, ",");
			if (tok != NULL && GetNum(tok, &thres) > 0) {
				//第4引数あり
				tok = strtok2(NULL, ",");
				if (tok != NULL && GetNum(tok, &sgt) > 0) {
					//value_parameter[0] = (short)ihold;	//B
					//value_parameter[1] = (short)irun;	//B
					//value_parameter[4] = (short)ihold;	//Z
					//value_parameter[5] = (short)irun;	//Z
					ck_motor_initial_IHOLD_IRUN_TCOOLTHRS_((uint32_t)ihold, (uint32_t)irun, (uint32_t)thres, (uint32_t)sgt);
					sprintf(Cmd.SndDt, "SET ihold=%d irun=%d TCOOLTHRS=%d sgt=%d\n", ihold, irun, thres, sgt);
					Cmd_puts(Cmd.SndDt);
					Cmd_puts("\n$");
				}
				else {
					fprintf(stdout, "Bad parameter 4\n$");
				}
			}
			else {
				fprintf(stdout, "Bad parameter 3\n$");
			}
		}
		else {
			fprintf(stdout, "Bad parameter 2\n$");
		}
	}
}


//********************************************************************
//	名称	：PPSをRead
//	関数名	：Cmd_ReadPPS
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_ReadPPS(void)
{
	//PPSの現在値を表示する
	sprintf(Cmd.SndDt, "SYSTEM :%d\n", BaseIntervalRead());
	Cmd_puts(Cmd.SndDt);
	sprintf(Cmd.SndDt, "B MOTOR:%d\n", motor_b_speed_read());
	Cmd_puts(Cmd.SndDt);
	sprintf(Cmd.SndDt, "X MOTOR:%d\n", motor_x_speed_read());
	Cmd_puts(Cmd.SndDt);
	sprintf(Cmd.SndDt, "Z MOTOR:%d\n", motor_z_speed_read());
	Cmd_puts(Cmd.SndDt);
	Cmd_puts("\n$");
	return;
}


//********************************************************************
//	名称	：PPSをセット
//	関数名	：Cmd_SetPPS
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_SetPPS(void)
{
	char* tok;
	uint8_t dt;
	int ms = 100;	//インターバル
	static volatile int nowT;
	static volatile int time;
	static unsigned long pps;
	int mrs = 1;
	unsigned long maxpps;

	// 回転数、引数なしのときは現在値を表示する
	tok = strtok2(NULL, ",");
	if (tok == NULL || (tok != NULL && GetNum(tok, &pps) <= 0)) {
		sprintf(Cmd.SndDt, "PPS=%d\n", BaseIntervalRead());
		Cmd_puts(Cmd.SndDt);
		Cmd_puts("\n$");
		return;
	}
	// アップ続ける?
	tok = strtok2(NULL, ",");
	if (tok == NULL || (tok != NULL && GetNum(tok, &maxpps) <= 0)) {
		//引数がなければ一定速度セット
		BaseIntervalSet(pps);
		fprintf(stdout, "Set PPS [%d]\nOK\r\n$", pps);
	} 
	else {
		//徐々にアップする
		nowT = time = common_timer;
		while (1) {
			if ((common_timer - time) > TIMEms(ms)) {
				pps += 40 * mrs;
				BaseIntervalSet(pps);
				if (pps % 200) {
					fprintf(stdout, "PPS[%d]\n", pps);
				}
				time = common_timer;
			}
			if (SerialGetc(&dt) == true) {
				if (dt == '\r') break; // C/Rを受信したら終わり
			}
			if (pps >= maxpps) break;
		}
		fprintf(stdout, "Time:%d(ms)\n", (common_timer - nowT) / 1000);
	}
	Cmd_puts(OKStr);
}


// ********************************************************************
//	名称	：モーターJOGダイヤル駆動
//	関数名	：Cmd_MotorJog
//	処理概要：
//	引数	：なし
//	戻り値	：なし
// ********************************************************************
void Cmd_MotorJog(void)
{
	char* tok;
	char motor;
	int multi;
	int cnt;
	int16_t saveCout, nowCout;
	int algnS;
	double algnd;

	// どのモータ？
	tok = strtok2(NULL, ",");
	if (*tok == 'B') {
		motor = 'B';
		multi = StepMultiB;
	}
	else if (*tok == 'X') {
		motor = 'X';
		multi = StepMultiX;
	}
	else if (*tok == 'Z') {
		motor = 'Z';
		multi = StepMultiZ;
	}
	else if (*tok == 'T') {
		motor = 'T';
		multi = StepMultiT;
	}
	else if (*tok == 'L') {
		motor = 'L';
		multi = StepMultiL;
	}
	else {
		Cmd_puts("Bad Motor!!\r\n$");
		return;
	}
	fprintf(stdout, "Befor B:%05d X:%05d Z:%05d T:%05d L:%05d\r\n", b_position, x_position, z_position, t_position, l_position);
	algnS = 0;
	//速度セット
	BaseIntervalSet(400 * multi); //逓倍を掛ける

	//最初のJOGダイヤルをセット
	saveCout = jog_getval();

	while (1) {
		//実行
		nowCout = jog_getval();
		//プラスに回した
		if (nowCout > saveCout) {
			cnt = nowCout - saveCout;
			saveCout = nowCout;
		//	fprintf(stderr, "+%d\n", cnt);
			cnt = cnt * multi;	//逓倍数を掛ける
			while (1) {
				switch (motor) {
				case 'B':
					b_motor_forward();
					//++b_position;
					break;
				case 'X':
					x_motor_forward();
					//++x_position;
					break;
				case 'Z':
					z_motor_forward();
					//++z_position;
					break;
				case 'T':
					t_motor_forward();
					++t_position;
					break;
				case 'L':
					l_motor_forward();
					++l_position;
					break;
				}
				++algnS;
				if (--cnt <= 0)
				{
					//表示する [ステップ],[mm]
					switch (motor) {
					case 'B':
						algnd = (double)algnS / (double)StepMultiB;
						sprintf(Cmd.SndDt, "B %d(step) %d(step/4)\n", algnS, (int)algnd);
						break;
					case 'X':
						algnd = (double)algnS / (50.0 * (double)StepMultiX);
						sprintf(Cmd.SndDt, "X %d(step) %0.3f(mm)\n", algnS, algnd);
						break;
					case 'Z':
						algnd = (double)algnS / (50.0 * (double)StepMultiZ);
						sprintf(Cmd.SndDt, "Z %d(step) %0.3f(mm)\n", algnS, algnd);
						break;
					case 'T':
						algnd = (double)algnS / (50.0 * (double)StepMultiT);
						sprintf(Cmd.SndDt, "T %d(step) %0.3f(mm)\n", algnS, algnd);
						break;
					case 'L':
						algnd = (double)algnS / (50.0 * (double)StepMultiL);
						sprintf(Cmd.SndDt, "L %d(step) %0.3f(mm)\n", algnS, algnd);
						break;
					}
					Cmd_puts(Cmd.SndDt);
					break;
				}
				delay_ms(1);
			}
		}
		//マイナスに回した
		else if (nowCout < saveCout) {
			cnt = saveCout - nowCout;
			saveCout = nowCout;
		//	fprintf(stderr, "-%d\n", cnt);
			cnt = cnt * multi;	//逓倍数を掛ける
			while (1) {
				switch (motor) {
				case 'B':
					b_motor_backward();
					//--b_position;
					break;
				case 'X':
					x_motor_backward();
					//--x_position;
					break;
				case 'Z':
					z_motor_backward();
					//--z_position;
					break;
				case 'T':
					t_motor_backward();
					--t_position;
					break;
				case 'L':
					l_motor_backward();
					--l_position;
					break;
				}
				--algnS;
				if (--cnt <= 0) {
					//表示する [ステップ],[mm]
					switch (motor) {
					case 'B':
						algnd = (double)algnS / (double)StepMultiB;
						sprintf(Cmd.SndDt, "B %d(s) %d(step/4)\n", algnS, (int)algnd);
						break;
					case 'X':
						algnd = (double)algnS / (50.0 * (double)StepMultiX);
						sprintf(Cmd.SndDt, "X %d(s) %0.3f mm\n", algnS, algnd);
						break;
					case 'Z':
						algnd = (double)algnS / (50.0 * (double)StepMultiZ);
						sprintf(Cmd.SndDt, "Z %d(s) %0.3f mm\n", algnS, algnd);
						break;
					case 'T':
						algnd = (double)algnS / (50.0 * (double)StepMultiT);
						sprintf(Cmd.SndDt, "T %d(s) %0.3f mm\n", algnS, algnd);
						break;
					case 'L':
						algnd = (double)algnS / (50.0 * (double)StepMultiL);
						sprintf(Cmd.SndDt, "L %d(s) %0.3f mm\n", algnS, algnd);
						break;
					}
					Cmd_puts(Cmd.SndDt);
					break;
				}
				delay_ms(1);
			}
		}
		delay_ms(10);
		//JOG Sが押されたら終わり
		if (digital_read(GPIO_JOG_S)) break;
	}
	fprintf(stdout,"After B:%05d X:%05d Z:%05d T:%05d L:%05d\r\n", b_position, x_position, z_position, t_position, l_position);
	Cmd_puts("OK\r\n$");
	BaseIntervalSet(DefaultPPS);	//速度戻す
}


//********************************************************************
//	名称	：各軸／全軸の原点復帰
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_HomeP()
{
	char* tok;
	unsigned long arg;

	tok = strtok2(NULL, ",");
	if (tok == NULL)
	{
		Cmd_puts("No parameter!!\n$");
		return;
	}
	if (tok[0] == 'B') {
		//B軸原点復帰スタート
		B_OriginKnown = false;
		b_hp_phase = PhaseBegin;
	}
	else if (tok[0] == 'X') {
		//X軸原点復帰スタート
		X_OriginKnown = false;
		x_hp_phase = PhaseBegin;
	}
	else if (tok[0] == 'Z') {
		//Z軸原点復帰スタート
		Z_OriginKnown = false;
		z_hp_phase = PhaseBegin;
	}
	else if (tok[0] == 'T') {
		//Traser 原点復帰スタート
		T_OriginKnown = false;
		t_phase = PhaseBegin;
	}
	else if (tok[0] == 'C') {
		//CK 原点復帰スタート
		CK_OriginKnown = false;
		ck_hp_phase = PhaseBegin;
	}
	else if (tok[0] == 'A') {
		B_OriginKnown = false;
		X_OriginKnown = false;
		Z_OriginKnown = false;
		T_OriginKnown = false;
		//ALL軸原点復帰スタート
		t_phase = PhaseBegin;
		while (1) {
			if (t_phase == PhaseExit)
				break;
		}
		b_hp_phase = PhaseBegin;
		x_hp_phase = PhaseBegin;
		z_hp_phase = PhaseBegin;
		chuck_release();
	}
	else {
		Cmd_puts("Bad parameter!!\n$");
	}
	Cmd_puts(OKStr);
}


//********************************************************************
//	名称	：キャリブレーション位置へ移動
//	関数名	：Cmd_GoCalibration //Cmd_GoAlignment
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_GoCalibration(void)
{
	char* tok;
	unsigned long stone;

	ManualStoneCalib = false;
	StoneCalibCheck = false;
	StoneCalibCheckLens = false;

	//第1引数
	tok = strtok2(NULL, ",");
	if (tok == NULL) {
		Cmd_puts("Please input \"GCAL Stone(1-9)[,M/J/L]\" \r\n");//HELP
		Cmd_puts(OKStr);
		return;
	}
	//砥石番号
	else {
		GetNum(tok, &stone);
		if (stone < 1 || stone > 9)
		{
			Cmd_puts("Bad Stone!!\r\n");
			Cmd_puts(OKStr);
			return;
		}
		else {
			WheelSelect = (int)stone - 1; //グローバルに反映(WheelSelectは'0'から'8')
		}
	}

	//第2引数が"M"のときはマニュアルのキャリブレーション
	tok = strtok2(NULL, ",");
	if (*tok == 'M'){
		ManualStoneCalib = true;
	}
	//第2引数が"J"のときはキャリブレーションをジグで結果チェック
	else if (*tok == 'J') {
		StoneCalibCheckLens = false;
		StoneCalibCheck = true;
	}
	//第2引数が"L"のときはキャリブレーションをレンズで結果チェック
	else if (*tok == 'L') {
		StoneCalibCheckLens = true;
		StoneCalibCheck = true;
	}

#if false
	double xTable[] =
	{
		0.20,
		0.40,
		0.60,
		0.80,
		1.00,
		1.20,
		1.40,
		1.60,
		1.80,
		2.00,
		2.20,
		2.40,
		2.60,
		2.80,
		3.00,
		3.20,
		3.40,
		3.60,
		3.80,
		4.00,
		4.20,
		4.40,
	};
	double yTable[] =
	{
		45.13,
		44.90,
		44.81,
		44.73,
		44.58,
		44.34,
		44.18,
		44.02,
		43.94,
		43.86,
		43.86,
		43.86,
		43.86,
		44.02,
		44.34,
		44.58,
		44.73,
		44.98,
		45.13,
		45.38,
		45.54,
		45.62,
	};
	double xx, yy;
	QuadraticFitting(xTable, yTable, 22,&xx, &yy);
#else
	if (JobId != JID_NOP) {
		//JOBが動作中…
		Cmd_puts("JOB BUSY\r\n");
	}
	else {
		JobId = JID_STONE_ALIGN;	//砥石アライメント
		JobAlgnState = JST_BEGIN;	//開始
		//Cmd_puts("===========\nAdjust Jog dial\nPress the button to toggles X/Y\nLong push to complete the process\n========\n");
	}
#endif
}

//********************************************************************
//	名称	：マテリアルトレース動作
//	関数名	：Cmd_MTrace
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_MTrace(void)
{
	char* tok;

	TraceAlignment = 0; //忘れずに

	tok = strtok2(NULL, ",");

	//引数 "R" なら現在の動作を伴わずにデータだけ送信
	if (*tok == 'R')
	{
		RpiMaterialDataSend(); //マテリアルデータ送信プロセスを起動
		Cmd_puts(OKStr);
		return;
	}

	JobId = JID_MTRACE;		//マテリアルトレース
	JobTraceState = JST_BEGIN;	//開始
	MaterialTraceAuto = false;	//オートで動くフラグOFF
	Cmd_puts(OKStr);
}

//********************************************************************
//	名称	：トレース動作（ジグトレース含む）
//	関数名	：Cmd_Trace
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_Trace(void)
{
	char* tok;

	tok = strtok2(NULL, ",");
	//引数[A]のときはアライメント
	if (*tok == 'A')
	{
		TraceAlignment = 1;
	}
	else if (*tok == 'T')//テスト
	{
		TraceAlignment = 2;	//テスト
	}
	else {
		TraceAlignment = 0; //トレース
	}

	JobId = JID_TRACE;		//形状トレース
	JobTraceState = JST_BEGIN;	//開始
	Cmd_puts(OKStr);
}

//********************************************************************
//	名称	：厚み測定動作
//	関数名	：Cmd_Thick
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_Thick(void)
{
	char* tok;
	unsigned long margin;	//単位:um

	tok = strtok2(NULL, ",");

	//引数 "R" なら現在の厚みデータを送信
	if (*tok == 'R')
	{
		//現在の厚みデータを送信するテスト
		RpiThickDataSend();
		Cmd_puts(OKStr);
		return;
	}
	else if(tok != NULL && GetNum(tok, &margin) <= 0)
	{
		//margin = 2500;
	}
	//それ以外の引数
	else if (tok != NULL)
	{
		Cmd_puts("Wrong parameter!\r\n$");
		return;
	}

	JobId = JID_THICK;		//厚み測定
	JobThickTrcState = JST_BEGIN;	//開始
	Cmd_puts(OKStr);
}


///ダミー
void Cmd_RestStart(void)
{
	;
}


//********************************************************************
//	名称	：モニターモード
//	関数名	：Cmd_MonitorMode
//	処理概要：
//********************************************************************
void Cmd_MonitorMode(void)
{
	char	*tok;

	tok = strtok2(NULL, ",");

	//一回だけ
	if (*tok == '1')
	{
		out_Status(true);
	}
	//連続モード
	else if (*tok == 'Y')
	{   //フラグをONするだけ
		monitorMode = true;
		TimerCnt = common_timer;
	}
	//それ以外は全部、OFFにする
	else
	{
		monitorMode = false;
	}
	Cmd_puts(OKStr);
}

//********************************************************************
//	名称	：チャック
//	関数名	：Cmd_Chk
//	処理概要：
//********************************************************************
void Cmd_Chk(void)
{
	char* tok;

	tok = strtok2(NULL, ",");

	//パラメータがなければチェックリセット
	if (tok == NULL)
	{
		chuck_reset();
	}
	//オープン
	else if (*tok == 'O')
	{
		chuck_release();
	}
	//クローズ
	else if (*tok == 'C')
	{  
		chuck_catch();
	}
	//オルタネーター
	else if (*tok == 'M')
	{
		chuck_move();
	}
	//
	else if (*tok == 'T')
	{
		chuck_force_control(12); //閉めこみ強度最強
		chuck_tighten();
	}
	//else if (*tok == 'S')
	//{
	//	chuck_force_control(1); //閉めこみ強度最低
	//	chuck_tighten();
	//}
	//それ以外は全部、OPENにする
	else
	{
		chuck_release();
	}

	Cmd_puts(OKStr);
}


/// <summary>
/// 新チャック
/// </summary>
/// <param name=""></param>
void Cmd_Chu(void)
{
	char* tok;
	unsigned long step;
	ChuckTightenStep = 0; //締め付けステップ = 0

	tok = strtok2(NULL, ",");
	//第1引数='A' ->キャリブレーション	
	if (*tok == 'A') {
		ChuckAlifnFlg = 1;
	}
	//第1引数='T' ->レンズ厚みを測定
	else if (*tok == 'T') {
		ChuckAlifnFlg = 2;
	}
	//第1引数='O' ->チャック開
	else if (*tok == 'O') {
		ChuckAlifnFlg = 0;
		ChuckTightenStep = -1; //-1でオープン
	}
	//引数stepが数字
	else if (tok != NULL && GetNum(tok, &step) > 0) {
		ChuckAlifnFlg = 0;
		ChuckTightenStep = (int)step; //締め付けステップを指定
	}
	else {
		; //引数なし
	}
	chuckPhase = PhaseBegin;
}


//********************************************************************
//	名称	：加工開始
//	関数名	：Cmd_Cut
//	処理概要：
//	引数	：CUT stone, F/B, rpm
//	戻り値	：なし
//********************************************************************
void Cmd_Cut(void)
{
#if false
	//====JobCutPrepare()のテストをしたいだけ=====
	char* tok;
	tok = strtok2(NULL, ",");

	if (*tok == '1'){
		DebugPrint("Single\n");
		PathDataType = 1; //シングル
		memcpy(DramPathData3, RomPathData1, (1001 * 3 * 2)); //shortなので2
	}
	else if (*tok == '2') {
		DebugPrint("Gloove\n");
		PathDataType = 2;	//溝
		for (int i = 0; i < 1001; ++i) {
			DramPathData4[i][0] = RomPathData1[i][0];		//X1
			DramPathData4[i][1] = RomPathData1[i][1];		//Z1
			DramPathData4[i][2] = RomPathData1[i][2];		//T1
			DramPathData4[i][3] = RomPathData1[i][1] + 100;	//Z2
		}
	}
	else if (*tok == '3') {
		DebugPrint("Ara 2 times\n");
		PathDataType = 3;	//粗2回
		for (int i = 0; i < 1001; ++i) {
			DramPathData6[i][0] = RomPathData3[i][0];		//X1
			DramPathData6[i][1] = RomPathData3[i][1];		//Z1
			DramPathData6[i][2] = RomPathData3[i][2];		//T1
			DramPathData6[i][3] = RomPathData3[i][6];		//X2
			DramPathData6[i][4] = RomPathData3[i][7];		//Z2
			DramPathData6[i][5] = RomPathData3[i][8];		//T2
		}
	}
	else if (*tok == '4') {
		DebugPrint("Finish 2 times\n");
		PathDataType = 4;	//仕上げ2回
		memcpy(DramPathData3, RomPathData1, (1001 * 3 * 2)); //shortなので2
	}
	else if (*tok == '5') {
		DebugPrint("Ara 3 times\n");
		PathDataType = 5;	//粗3回
		for (int i = 0; i < 1001; ++i) {
			DramPathDataUint[i][0] = RomPathData3[i][0];	    //X1
			DramPathDataUint[i][1] = RomPathData3[i][1];		//Z1
			DramPathDataUint[i][2] = RomPathData3[i][2];		//T1
			DramPathDataUint[i][3] = RomPathData3[i][3];	    //X2
			DramPathDataUint[i][4] = RomPathData3[i][4];		//Z2
			DramPathDataUint[i][5] = RomPathData3[i][5];		//T2
			DramPathDataUint[i][6] = RomPathData3[i][6];		//X3
			DramPathDataUint[i][7] = RomPathData3[i][7];		//Z3
			DramPathDataUint[i][8] = RomPathData3[i][8];		//T3
		}
	}
#endif
	DebugFlg2 = true;
	PathDataType = Polish;	//ポリッシュ
	JobCutPrepare();
	/*
	//切削データが設定されているか？
	for (i = 0; i < 100; ++i) {
		if (DramPathData3[i][0] != 0) break;
	}
	if (i > 99) {
		Cmd_puts("***** No path data. Then use sample data instead!! ******\r\n");//設定なし
		//ROMのサンプルツールパスデータをSDRMにコピー
		//memcpy(DramPathData3, RomPathData1, (PATH_DATA_LEN + 4) * 3 * 4);
		return;
	}
	tok = strtok2(NULL, ",");
	//第1引数（どの砥石）がなければエラー
	if (tok == NULL || (tok != NULL && GetNum(tok, &stone) <= 0)) {
		Cmd_puts("No Stone!!\r\n");//設定なし
		Cmd_puts(OKStr);
		return;
	}
	else {
		if (stone < 0 || stone > 6)
		{
			Cmd_puts("Bad Stone!!\r\n");	
			Cmd_puts(OKStr);
			return;
		}
	}
	dir = strtok2(NULL, ",");
	//第2引数（スピンドル方向）がなければエラー
	if (dir == NULL || (*dir != 'F' && *dir != 'B')) {
		Cmd_puts("No Direction!!\r\n");//設定なし
		Cmd_puts(OKStr);
		return;
	}
	else {
		//
	}
	tok = strtok2(NULL, ",");
	//第3引数（スピンドル速度）がなければエラー
	if (tok == NULL || (tok != NULL && GetNum(tok, &acm_speed) <= 0)) {
		Cmd_puts("No Motor Speed!!\r\n");//モーター速度設定なし
		Cmd_puts(OKStr);
		return;
	}
	//引数があればACモーターを起動する
	else {
		//引数があっても0ならモータ動かさない
		if (acm_speed == 0) {
			AC_MotorSpeed = 0;
		}
		else {
			AC_MotorSpeed = (int)acm_speed;	//速度設定をグローバルに
			//if (*dir == 'F') {
			//	IvtStartStop(1);	//回転方向（正転）
			//}
			//else {
			//	IvtStartStop(2);	//回転方向（逆転）
			//}
			//delay_ms(500);
			//if (!IvtSpeedSet(AC_MotorSpeed))
			//{
			//	sprintf(Cmd.SndDt, "Speed set Error!\r\n");	//ときどきエラーになる?
			//	Cmd_puts(Cmd.SndDt);
			//}
		}
	}

	//JOB が空きなら切削…
	if (JobId == JID_NOP) {
	//	//ROMのサンプルツールパスデータをSDRMにコピー
		memcpy(DramPathData3, RomPathData1, (PATH_DATA_LEN + 4) * 4 * 4);
		//デバッグ表示
		for (int i = 0; i < 10; i++) {
			fprintf(stdout, "%d ", i);
			for (int j = 0; j < 3; j++) {
				fprintf(stdout, "%d ", DramPathData3[i][j]);
			}
			fprintf(stdout, "\n");
		}
		fprintf(stdout, ":\n");
		//デバッグ表示
		for (int i = 990; i < 1004; i++) {
			fprintf(stdout, "%d ", i);
			for (int j = 0; j < 3; j++) {
				fprintf(stdout, "%d ", DramPathData3[i][j]);
			}
			fprintf(stdout, "\n");
		}

		//切削処理を起動 //////
		WheelSelect = stone;	//砥石
		JobId = JID_BCUT;		//カット
		JobState = JST_BEGIN;	//開始

	}
	else {
		//JOBが動作中…
		Cmd_puts("JOB BUS!!Y\r\n");
	}
*/
	Cmd_puts(OKStr);
}

//********************************************************************
//	名称	：モーター制限値設定
//	関数名	：Cmd_MotorSetlimit
//********************************************************************
void Cmd_MotorSetlimit(void)
{
	char	*axis, *tok;
	unsigned long 	min, max;
	Cmd_puts(OKStr);
}

//********************************************************************
//	名称	：WATI 計測
//	関数名	：Cmd_Wait
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_Wait(void)
{
	char	*tok;
	double	val;
	int ms;
	static volatile uint32_t time;
	uint8_t dt;

	tok = strtok2(NULL, ",");
	if (tok == NULL || (tok != NULL && GetDouble(tok, &val) != true)) {
		Cmd_puts("Input parameter!\r\n$");
		return;
	}
	ms = (int)val;
	time = common_timer;
	while(1) {
		if ((common_timer - time) > TIMEms(ms)) {
			Cmd_puts("@\r\n");
			time = common_timer;
		}
		if (SerialGetc(&dt) == true) {
			if (dt == '\r') break; // C/Rを受信したら終わり
		}
	}
	Cmd_puts(OKStr);
}



//********************************************************************
//	名称	：BASE64のテスト
//	関数名	：Cmd_Base64
//********************************************************************
void Cmd_Base64(void)
{
	//const int _sampleData[][3] =
	//{
	//	{ 100665,4711,1234 },
	//	{ 87471,4711,5701627 },
	//	{ 87499,4711,24147 },
	//	{ 87538,4711,23426 },
	//	{ 87567,4712,23032 },
	//	{ 87597,4712,22415 },
	//	{ 87618,4712,21952 },
	//	{ 87659,4712,21523 },
	//	{ 87682,4713,20785 },
	//	{ 87716,4713,20339 },
	//	{ 87484,4711,24490 },
	//	{ 90484,4711,1500000 }
	//};

#if true
	//BASE64のテスト
	const int binLen = 1004 * 3 * sizeof(int);

	// intは通常4バイト。4要素×4byte×12個の配列
	static uint8_t byteArray[1004 * 3 * sizeof(int)];

	// ★★★memcpyでまとめてコピーすれば、並びの順番に配置される★★★
	memcpy(byteArray, RomPathData1, binLen);

	//RomPathData1 を BASE64に変換
	char outAsciiBuff[binLen * 4 / 3 + 10];	// ASCIIサイズ
	int asciiLen = encodeBase64(byteArray, outAsciiBuff, binLen);
	printf("Ascii size = %d bytes\n", asciiLen);
	outAsciiBuff[asciiLen] = 0;
	printf("ASCII:%s\n", outAsciiBuff);

	//BASE64をbyte列に変換
	uint8_t bin_buff[1004 * 3 * sizeof(int)];
	int binsize = decodeBase64(bin_buff, outAsciiBuff, asciiLen);
	fprintf(stdout, "BIN size = % d bytes\n", binsize);
#if false
	//Byteで表示するだけ
	for (int i = 0; i < binsize; i++) {
		fprintf(stdout, "%02x ", bin_buff[i]);
		if((i + 1) % 4 == 0) fprintf(stdout, "\n");
	}
	fprintf(stdout, "\n");
#else
	//byte配列を int配列に変換
    // ★★★ポインタをキャストしてint配列として扱う★★★
	int32_t* intArray = (int32_t*)bin_buff;
	for (int i = 0; i < 1004 * 3; i++) {
		fprintf(stdout, "%d ", intArray[i]);
		if ((i + 1) % 3 == 0) fprintf(stdout, "\n");
	}

#endif

#else
	///
	/// 以下は int 配列を byte 配列に変換するテストプログラム
	///
	int intArray[] = { 1, 2, 3, 4 };
	const int n = sizeof(intArray) / sizeof(intArray[0]); // 16/4=4

	// intは通常4バイト。4要素×4バイト = 16バイトのバイト配列
	uint8_t byteArray[n * sizeof(int)];

	// memcpyでまとめてコピー
	memcpy(byteArray, intArray, sizeof(intArray));

	// 結果表示
	fprintf(stdout, "Byte Array: ");
	for (int i = 0; i < sizeof(intArray); i++) {
		fprintf(stdout, "%02x ", byteArray[i]);
	}
	fprintf(stdout, "\n");
#endif
}


/// <summary>
/// EEPROMのテスト
/// </summary>
void Cmd_EepromTest(void)
{
	static const uint8_t  DEVICE_ADR = 0x50;
	char* tok;
	uint8_t basechar;
	uint8_t writeData[2 + 32]; //アドレス2バイト＋最大32バイトのデータが書き込み可能
	uint8_t readBuff[35];		//読み出しバッファ（1回でメモリ全部を読み出すことができる）
	int len = 32;
	eepStatus ans;

	//引数をチェック
	tok = strtok2(NULL, ",");


	if (*tok == 'D' || *tok == 'R' || *tok == 'C')
	{
		fprintf(stdout, "*** Reset Motor ***\n");
		//★★ステッピングモーター初期化（特にx_motor_initial）を実行するとEEPROMが制御できなくなるので
		//★★一旦ステッピングモーターを無効にして、かつSPIを初期化したら制御できるようになる
		motor_disable();
		delay_ms(100);
		tmc_init(); //ステッピングモータードライバ初期化
		//	i2c_init(); //これは不要
		i2c_reset_bus();
	}

	//引数なしならエラー
	if (tok == NULL)
	{
		fprintf(stdout, "No Parameter!\n");
		return;
	}
	// 'D'ならデフォルト値を書き込んでグローバル配列にセット
	else if (*tok == 'D')
	{
		//デフォルト値を書き込み
		ans = EepSetValueParameter(true);
		if (ans != EEP_Ok) {
			fprintf(stdout, "EepSetValueParameter Error\n");
		}
		ans = EepReadValueParameter();
		if (ans != EEP_Ok) {
			fprintf(stdout, "EepReadValueParameter Error\n");
		}
		for (int i = 0; i < Value_COUNT; ++i) {
			fprintf(stdout, "%23s: %6.3f\r\n", ValueDataName[i], ReadValueData(i));
		}
	}
	//'RE'ならEEPROMから読み出してグローバル変数にセット
	else if (tok[0] == 'R')
	{
		//読み出し
		ans = EepReadValueParameter();
		if (ans != EEP_Ok) {
			fprintf(stdout, "EepReadValueParameter Error\n");
		}
		for (int i = 0; i < Value_COUNT; ++i) {
			fprintf(stdout, "%23s: %6.3f\r\n", ValueDataName[i], ReadValueData(i));
		}
	}
	//'M'ならグローバル変数から読み出すだけ
	else if (tok[0] == 'M')
	{
		for (int i = 0; i < Value_COUNT; ++i) {
			fprintf(stdout, "%23s: %6.3f\r\n", ValueDataName[i], ReadValueData(i));
		}
	}
	//'C'なら現在の変更の値(Current value)を書き込み
	else if (tok[0] == 'C') {
		//現在の値を書き込み
		ans = EepSetValueParameter(false);
		if (ans != EEP_Ok) {
			fprintf(stdout, "EepSetValueParameter Error\n");
		}
		else {
			Cmd_puts("Set Current Value to EEPROM Complete.\r\n");
		}
	}

	//'T'なら ？？
	else if (*tok == 'T')
	{
//		uint16_t adr = 4064;	//0FE0 ここから32 byte - 0FFF 可能
//		uint16_t adr = 3782;	//0FC6 ここから26 byte - 0FDF 可能
//		uint16_t adr = 4080;	//0FF0 ここから16 byte - 0FFF 可能
		uint16_t adr = 8160;	//1FE0 ここから32 byte - 1FFF 可能

		basechar = '0';
		//データのセット
		for (int i = 0; i < len; ++i)
		{
			writeData[i] = basechar;
			++basechar;
		}
		eeprom_write(adr, writeData, len);
		delay_ms(100); //★待ち
		eeprom_read(adr, readBuff, len);
		//デバッグ
		for (int i = 0; i < len; ++i)
		{
			DebugPrint2(LEVEL_DEBUG, "(*R*)%2d,%02X\n", i, readBuff[i]);
		}
	}
	//それ以外なら引数あればテスト
	else
	{
		basechar = *tok;
#if true //連続書き込み／連続読み出し
		//ベースアドレス設定
		writeData[0] = 0x00;
		writeData[1] = 0x00;
		//データのセット
		for (int i = 0; i < 32; ++i)
		{
			writeData[2 + i] = basechar; //データは3バイト目から
			basechar += 1;
		}

		//書き込み
		if (i2c_write(DEVICE_ADR, writeData, 34)) //アドレス2バイト＋データ32バイト
		{
			delay_ms(30);	//ACKNOWLEDGE POLLINGしているので不要

			//読み出し時のアドレス指定
			if (i2c_write(DEVICE_ADR, writeData, 2))	//アドレス2バイトだけ
			{
				//データだけ読み出し
				if (i2c_read(DEVICE_ADR, readBuff, 32))
					//	if(i2c_readNew(icAddr, 0, 0, readBuff, 32))
				{
					for (int i = 0; i < 32; ++i)
					{
						sprintf(Cmd.SndDt, "(R)ADR:%2d, %02X\r\n", i, readBuff[i]);
						Cmd_puts(Cmd.SndDt);
					}
				}
				else
				{	//読み出し失敗
					Cmd_puts("EEPROM Read Error(2)!\r\n");
				}
			}
			else
			{
				//読み出し時のアドレス指定で失敗
				Cmd_puts("EEPROM Read Error(1)!\r\n");
			}
		}
		else
		{	//書き込み失敗
			Cmd_puts("EEPROM Write Error!\r\n");
		}
#else 
		//1バイト書き込み／1バイト読み出し
		writeBuff[0] = 0x00; //メモリアドレス(H)の設定
		//書き込み
		for (uint8_t i = 0; i < 32; ++i)
		{
			writeBuff[1] = i;	//メモリアドレス

			sprintf(Cmd.SndDt, "(W)ADR:%2d, %02X\r\n", writeBuff[1], basechar);
			Cmd_puts(Cmd.SndDt);
			writeBuff[2] = basechar;	//書き込むデータ
			++basechar;
			//書き込み
			if (i2c_write(icAddr, writeBuff, 3)) //アドレス2バイト＋データ1バイト
			{
				//delay_ms(3); //★待ち →ACKNOWLEDGE POLLINGしているので不要
			}
			else
			{
				Cmd_puts("EEPROM Write Error 1!\r\n");
				break;
			}
		}
		//delay_ms(3); //★待ち必要 →ACKNOWLEDGE POLLINGしているので不要
		//1バイトずつの読み出し
		for (uint8_t i = 0; i < 32; ++i)
		{
			uint8_t readData;
			//読み出し
			if (i2c_read2(icAddr, writeBuff[0], i, &readData))	//新規作成
			{
				sprintf(Cmd.SndDt, "(R)ADR:%2d, %02X\r\n", i, readData);
				Cmd_puts(Cmd.SndDt);
				//	delay_ms(5); 読み出しはWAIT不要と思う
			}
			else
			{	//読み出し失敗
				Cmd_puts("EEPROM Read Error(1)!\r\n");
				break;
			}
		}
#endif
	}
	if (*tok == 'D' || *tok == 'R')
	{
		motor_initial();	//ステッピングモーター初期化
		fprintf(stdout, "*** Restart Motor ***\n$");
	}
}

//********************************************************************
//	名称	：パラメータを設定する
//	関数名	：Cmd_EditPara
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
static void Cmd_EditPara(void)
{
	char* tok;
	unsigned long val;
	double dval;
	int pno;
	float data;
	char kind;

	tok = strtok2(NULL, ",");
	//引数なしなら全部を表示する
	if (tok == NULL) {
		Cmd_puts("-----Value parameter--------\n");
		for (int i = ValueTemp + 1; i < Value_COUNT; ++i) {
			fprintf(stdout, "%2d,%23s: %6.3f\r\n", i, ValueDataName[i], ReadValueData(i));
		}
		Cmd_puts(OKStr);
		return;
	}
	//引数1はパラメータ番号
	if (tok != NULL && GetNum(tok, &val) <= 0) {
		fprintf(stdout, "Bad parameter!\r\n");
		Cmd_puts(OKStr);
		return;
	}
	//	GetNum(tok, &val);
	pno = (int)val;  //パラメータ番号 

	//引数3はパラメータ（値）
	tok = strtok2(NULL, ",");
	//引数3（値）がない場合は表示するだけ
	if (tok == NULL) {
		fprintf(stdout, "%2d,%23s: %6.3f\r\n", pno, ValueDataName[pno], ReadValueData(pno));
	}
	//値があればその値をセット
	else {
		GetDouble(tok, &dval);	//引数を数値にする(ここだけ実数)
		//パラメータ配列への書き込み
		data = (float)dval;
		SetValueData(pno, data);
		fprintf(stdout, "%2d,%23s: %6.3f\r\n", pno, ValueDataName[pno], ReadValueData(pno));
	//	ReadAlign(); //他のグローバル変数に読み出し
	}
	Cmd_puts(OKStr);
}


//********************************************************************
//	名称	：インバーター設定
//	関数名	：Cmd_Inverter
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_Inverter(void)
{
	char* tok;
	char* dir;	//方向
	unsigned long val;	//回転数rpm

	dir = strtok2(NULL, ",");
	//引数なしなら停止 or 回転数読み出し
	if (dir == NULL) {
#if false
		IvtStartStop(0); //停止
		return;
#else
		////.これ動かない
		////引数なしならステータス読み出し
		//uint8_t stt;
		//if (IvtReadStatus(&stt)){
		//	sprintf(Cmd.SndDt, "Status=%02X,\r\n$", stt);
		//	Cmd_puts(Cmd.SndDt);
		//	return;
		//}
		//sprintf(Cmd.SndDt, "Inverter TIMEOUT\r\n$", stt);

		//回転数読み出し
		uint32_t speed = GetAcMotorSpped();
		sprintf(Cmd.SndDt, "AC Motor Speed:%d\r\n$", speed);
		Cmd_puts(Cmd.SndDt);
		return;
#endif
	}

	else if (*dir != 'F' && *dir != 'B' && *dir != 'T') {
		Cmd_puts("Bad Direction!!\r\n$");
		return;
	}

	//回転数
	tok = strtok2(NULL, ",");
	if (tok == NULL || GetNum(tok, &val) <= 0 || val > 90000)
	{
		Cmd_puts("Bad Speed!!\r\n$");
		return;
	}
	//回転数が0なら停止
	else if (val == 0)
	{
		if (!IvtStartStop(0))	//停止
		{
			sprintf(Cmd.SndDt, "Operation Stop Error!\r\n");
			Cmd_puts(Cmd.SndDt);
		}
	}
	//回転数が0以外なら回転開始
	else //
	{
		if (!IvtSpeedSet((int)val))
		{
			sprintf(Cmd.SndDt, "Speed set Error!\r\n");
			Cmd_puts(Cmd.SndDt);
		}
		delay_ms(300);
		if (*dir == 'F') {
			if (!IvtStartStop(1))	//回転方向（正転）
			{
				sprintf(Cmd.SndDt, "Can't Forword!\r\n");
			}
		}
		else if (*dir == 'B') {
			if (!IvtStartStop(2))//回転方向（逆転）
			{
				sprintf(Cmd.SndDt, "Can't Reverse!\r\n");
			}
		}
		else if (*dir == 'T') {
			Cmd_puts("Inverter Test...");
			IvtTest();
			Cmd_puts("Done");
			return;
		}
		Cmd_puts(Cmd.SndDt);

	}
	Cmd_puts(OKStr);
}


//********************************************************************
//	名称	：メカの割り込み制御(オルターネート動作)
//	関数名	：Cmd_Interrupt
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_Interrupt(void)
{
	if (IntrFlg == false)
	{
		sprintf(Cmd.SndDt, "Interrupt ON\r\n");
		IntrFlg = true;
	}
	else
	{
		sprintf(Cmd.SndDt, "Interrupt OFF\r\n");
		IntrFlg = false;
	}
	Cmd_puts(Cmd.SndDt);
	Cmd_puts(OKStr);
}

//********************************************************************
//	名称	：モーターポジション、センサー、ACモータ回転数 を出力する
//	関数名	：out_Status
//	処理概要：
//	引数	：sw true=必ず表示、false=変化があったら表示
//	戻り値	：なし
//********************************************************************

void out_Status(bool sw)
{
	// OK はない
}

//********************************************************************
//	名称	：データのダンプ
//	関数名	：Cmd_DDataPrint
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_DDataPrint(void)
{
	for (int i = 0; i < 1200; ++i) {
		sprintf(Cmd.SndDt, "%d,%d,%d\r\n", i, ThickDataUp[i], ThickDataDn[i]);
		Cmd_puts(Cmd.SndDt);
	}
}


//********************************************************************
//	名称	：ポンプのON/OFF
//	関数名	：Cmd_Pump
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_Pump(void)
{
	digital_toggle(GPIO_PUMP_SW);
	int sw = digital_read(GPIO_PUMP_SW);
	sprintf(Cmd.SndDt, "PUMP:%d\r\nOK\r\n", sw);
	Cmd_puts(Cmd.SndDt);
}

//********************************************************************
//	名称	：緊急停止
//	関数名	：Cmd_Stop
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_Stop(void)
{
	StopFlag = true;
	Cmd_puts(Cmd.SndDt);
}

//********************************************************************
//	名称	：RPiにメッセージを送信する
//	関数名	：Cmd_PiSend
//	処理概要：
//	引数	：なし
//	戻り値	：なし
//********************************************************************
void Cmd_PiSend(void)
{
	char* tok;
	tok = strtok2(NULL, ",");
	if (tok == NULL) {
		sprintf(Cmd.SndDt, "Input Command!!\r\nOK\r\n");
		Cmd_puts(Cmd.SndDt);
		return;
	}
	sprintf(Cmd.SndDt, "%s\r\n", tok);
	PiSerialPuts(Cmd.SndDt);
	sprintf(Cmd.SndDt, "Send:%s\r\nOK\r\n", tok);
	Cmd_puts(Cmd.SndDt);
}


//**********************************************************************************************************************************
//		ここからシリアル制御 関係
//**********************************************************************************************************************************


//********************************************************************
//	名称	：端末へデータ送信
//	処理概要：文字列を端末へ送信する
//	引数	：char *s	端末へ送信するヌル終端文字列
//	戻り値	：なし
//********************************************************************
void Cmd_puts(const char *s)
{
	int	len = strlen(s);
	int	ii;
	//__disable_irq(); //割り込み禁止
	for (ii = 0; ii < len; ii++) {
		serial_write(com3, s[ii]); // SIOへデータを出力 エラー処理なし
	}
	//__enable_irq(); //割り込み許可
}

/**
  * @brief 1文字受信する（受信を待たない）※メカが動いてないときだけ受信確認する 20221214
  * @param 受信した文字
  * @retval データなし:false、データあり:true
 */
bool SerialGetc( uint8_t * const ch)
{
	#if 0
	if (mecha_busy()) {
		return false;
	}
	else {
		return  serial_read(com3, ch);
	}
#else
	if (serial_available(com3) == true) {
		return  serial_read(com3, ch);
	}
	else {
		return false;
	}
#endif
}

//
//https://blog.csdn.net/Enosji/article/details/122575528
//

/* Base address of the Flash sectors */
//https://github.com/pellepl/generic_embedded/blob/master/src/arch/cortex/stm32/f4/bootloader_hal_flash.c
#define ADDR_FLASH_SECTOR_0     ((uint32_t)0x08000000) /* Base @ of Sector 0, 16 Kbytes */
#define ADDR_FLASH_SECTOR_1     ((uint32_t)0x08004000) /* Base @ of Sector 1, 16 Kbytes */
#define ADDR_FLASH_SECTOR_2     ((uint32_t)0x08008000) /* Base @ of Sector 2, 16 Kbytes */
#define ADDR_FLASH_SECTOR_3     ((uint32_t)0x0800C000) /* Base @ of Sector 3, 16 Kbytes */
#define ADDR_FLASH_SECTOR_4     ((uint32_t)0x08010000) /* Base @ of Sector 4, 64 Kbytes */
#define ADDR_FLASH_SECTOR_5     ((uint32_t)0x08020000) /* Base @ of Sector 5, 128 Kbytes */
#define ADDR_FLASH_SECTOR_6     ((uint32_t)0x08040000) /* Base @ of Sector 6, 128 Kbytes */
#define ADDR_FLASH_SECTOR_7     ((uint32_t)0x08060000) /* Base @ of Sector 7, 128 Kbytes */
#define ADDR_FLASH_SECTOR_8     ((uint32_t)0x08080000) /* Base @ of Sector 8, 128 Kbytes */
#define ADDR_FLASH_SECTOR_9     ((uint32_t)0x080A0000) /* Base @ of Sector 9, 128 Kbytes */
#define ADDR_FLASH_SECTOR_10    ((uint32_t)0x080C0000) /* Base @ of Sector 10, 128 Kbytes */
#define ADDR_FLASH_SECTOR_11    ((uint32_t)0x080E0000) /* Base @ of Sector 11, 128 Kbytes */
#define ADDR_FLASH_SECTOR_12    ((uint32_t)0x08100000) /* Base @ of Sector 12, 128 Kbytes */ //←これは怪しい

/*==============================================================================
関数名		: IapGetSecNum
機能		: アドレスからセクタ番号を取得
入力パラメーターの説明
			: addr: アドレス
戻り値の説明: セクター番号、この関数はここではもう少し複雑です
------------------------------------------------------------------------------*/
uint32_t IapGetSecNum(uint32_t addr)
{
	if ((addr >= ADDR_FLASH_SECTOR_0) && (addr < ADDR_FLASH_SECTOR_1))
		return 0;
	else if ((addr >= ADDR_FLASH_SECTOR_1) && (addr < ADDR_FLASH_SECTOR_2))
		return 1;
	else if ((addr >= ADDR_FLASH_SECTOR_2) && (addr < ADDR_FLASH_SECTOR_3))
		return 2;
	else if ((addr >= ADDR_FLASH_SECTOR_3) && (addr < ADDR_FLASH_SECTOR_4))
		return 3;
	else if ((addr >= ADDR_FLASH_SECTOR_4) && (addr < ADDR_FLASH_SECTOR_5))
		return 4;
	else if ((addr >= ADDR_FLASH_SECTOR_5) && (addr < ADDR_FLASH_SECTOR_6))
		return 5;
	else if ((addr >= ADDR_FLASH_SECTOR_6) && (addr < ADDR_FLASH_SECTOR_7))
		return 6;
	else if ((addr >= ADDR_FLASH_SECTOR_8) && (addr < ADDR_FLASH_SECTOR_9))
		return 8;
	else if ((addr >= ADDR_FLASH_SECTOR_9) && (addr < ADDR_FLASH_SECTOR_10))
		return 9;
	else if ((addr >= ADDR_FLASH_SECTOR_11) && (addr < ADDR_FLASH_SECTOR_12))
		return 11;
	//else if ((addr >= ADDR_FLASH_SECTOR_12) && (addr < ADDR_FLASH_SECTOR_13))
	//	return 12;
	//else if ((addr >= ADDR_FLASH_SECTOR_13) && (addr < ADDR_FLASH_SECTOR_14))
	//	return 13;
	//else if ((addr >= ADDR_FLASH_SECTOR_14) && (addr < ADDR_FLASH_SECTOR_15))
	//	return 14;
	return 0;
}

/*==============================================================================
 関数名		: IapEraseSector
 機能		: 関連セクターの消去
 入力パラメータの説明:
	  addr_start: 開始アドレス
	  addr_end	: 終了アドレス
------------------------------------------------------------------------------*/
fmc_state_enum IapEraseSector(uint32_t addr_start, uint32_t addr_end)
{
	//DebugPrint("erase...\n");
	uint32_t start_sec, end_sec;
	uint32_t i = 0;

	start_sec = IapGetSecNum(addr_start);
	end_sec = IapGetSecNum(addr_end);

	fmc_unlock();        //
	for (i = start_sec; i <= end_sec; i++)
	{
		if ((i >= 12) && (i <= 23))
		{
			if ((fmc_sector_erase(CTL_SN(i + 4))) != FMC_READY)
			{
				return FMC_WPERR;
			}
		}
		else if ((i >= 24) && (i <= 27))
		{
			if ((fmc_sector_erase(CTL_SN(i - 12))) != FMC_READY)
			{
				return FMC_WPERR;
			}
		}
		else
		{
			if ((fmc_sector_erase(CTL_SN(i))) != FMC_READY)
			{
				return FMC_WPERR;
			}
		}
	}
	fmc_lock();
	return FMC_READY;
}

#define IAP_FLASH_PAGE_SIZE  4
/*==============================================================================
関数名		: IapFlashWrite
機能		: フラッシュへの書き込み
入力パラメータの説明:
  dwAddr	: Flashへの書き込み開始アドレス、0から始まるオフセットアドレス
  dwLen 	: 書き込むデータのバイト数
  pbyBuf	: 書き込むデータのバッファ。 4 バイトアラインされている必要があります。
戻り値の説明: 成功した場合は 0 を返し、失敗した場合は -1 またはエラー コードを返します。
------------------------------------------------------------------------------*/
int32_t IapFlashWrite(uint32_t dwAddr, uint32_t dwLen, uint8_t *pbyBuf)
{
	fmc_state_enum tRtn;

	/* 書き込まれるデータのバイト数は 4 バイト、つまりページのサイズである必要があり不十分な場合は埋められます */
	if (dwLen % IAP_FLASH_PAGE_SIZE)
	{
		dwLen = (dwLen / IAP_FLASH_PAGE_SIZE + 1) * IAP_FLASH_PAGE_SIZE;
	}

	if (((uint32_t)pbyBuf) % 4)
		return -4;

	fmc_unlock();

	while (dwLen)
	{
		fmc_flag_clear(FMC_FLAG_END | FMC_FLAG_OPERR | FMC_FLAG_WPERR | \
			FMC_FLAG_PGMERR | FMC_FLAG_PGSERR);
		tRtn = fmc_word_program(dwAddr, *(uint32_t *)pbyBuf);
		if (tRtn != FMC_READY)
		{
			//DebugPrint("failed, rtn=%d\n", tRtn);
			return -5;
		}
		dwAddr += IAP_FLASH_PAGE_SIZE;
		pbyBuf += IAP_FLASH_PAGE_SIZE;
		dwLen -= IAP_FLASH_PAGE_SIZE;
	}
	fmc_lock();
	return 0;
}

