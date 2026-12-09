#pragma once
#include "board.h"

#ifndef 	true
#define 	true	(0==0)
#endif
#ifndef 	false
#define 	false	(0!=0)
#endif

extern	int	debugflg;
extern	int	debugentrytimer;
extern unsigned char LEDbinaryBak; //デバッグ用LED記録
extern	char ConsoleVersionStr[];	//コンソールバージョン 20170515
extern	int	IntrFlg;
extern char DeviceID[];		//24桁＋NULL
extern char SerialID[];		//7桁＋NULL
extern bool DebugFlg2;	

void 	DebugPrint( const char* format, ... );
void 	DebugPrint2( int, const char* format, ...);	//レベル付き 20230208
void	TestCommand(void);
void	Cmd_puts(const char *s);	//20171219
void 	Cmd_RestStart();	//外部ソースから参照する20191127
bool    GetSerialID(uint32_t *);	//20230209

extern int	motorB_active;
extern int	motorX_active;
extern int	motorZ_active;
extern int	motorT_active;
extern int	motorL_active;
extern int	motorCK_active;

//DebugPrint2のレベル
enum
{
	LEVEL_NULL,		
	LEVEL_DEBUG,	//コンソールだけに出力する。（debugflgに依存する）
	LEVEL_INFO,		//コンソールとUSBに出力する。（debugflgに依存する）
	LEVEL_ERROR		//コンソールとUSBに出力する。（debugflgに依存しない）	
};

//CCMRAMエリア
#define CCMRAM 0x10000000

#define	CUT_DATA_OFFSET		160		//切り込みデータのサイズ 4(int) x 4(X, Z, C, Speed) x 10 = 160
#define FIRMWARE_SIZE		(1024 * 512)
#define CUTDATA_SIZE		(CUT_DATA_OFFSET + CUT_DATA_POINT * 4 * 4)
#define SHAPEDATA_SIZE		9600

//SDRAMエリア
#define EXT_FREE_SDRAM		0xC0000000			//ファームウェア書き換え
#define EXT_SDRAM_CUTDATA	(EXT_FREE_SDRAM    + FIRMWARE_SIZE)	//切削データ

//#define EXT_SDRAM_SHAPEDATA	(EXT_SDRAM_CUTDATA + CUTDATA_SIZE)	//Shapeデータ
//#define EXT_SDRAM_END		(EXT_SDRAM_SHAPEDATA + SHAPEDATA_SIZE)	//SDデータの最後

//シリアルポート選択
#define COM_GET()		HostComm_Enable()
#define COM_RELEASE()	HostComm_Disable()

//新基板のデバッグ	main,k_function,Menu,Testcmd のオブジェクトを削除してコンパイルすること
//#define NEW_DEBUG

//JOG Sの割り込みを有効にする
#define JOG_S_INTR

//原点復帰の時、必ずセンサーをチェックする
//#define	c

