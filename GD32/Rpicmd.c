
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <assert.h>
#include <ctype.h>
#include <stdbool.h>
#include <math.h>

#include "board.h"
#include "Testcmd.h"
#include "Rpicmd.h"
#include "common.h"
#include "MyFunc.h"
#include "mecha.h"
#include "chuck.h"
#include "Job.h"
#include "Base64.h"
#include "SampleData.h"

#define		ENDMK		(-1)		/* End mark */
#define 	OK		"OK\r\n"
#define 	NG		"NG\r\n"
#ifndef 	NULL
#define 	NULL	'\0'
#endif

////  構造体定義・変数定義	//////
typedef	void  (*funp)();		/* #define	funp void (*)() */

typedef struct _TBLCmd_Task			// ｺﾏﾝﾄﾞ処理ﾀｽｸ用ﾃｰﾌﾞﾙ
{
	char	TaskName[8];		// ﾃｰﾌﾞﾙの先頭にﾀｽｸ名称を設定
	int		RcvLen;			    // 受信データ長
	char	RcvDt[1024];	    // 受信データバッファ
	char	SndDt[256];		    // 送信データバッファ
} TBLCmd_Task;

typedef struct	_TCMDTBL {	/* ｺﾏﾝﾄﾞﾃｰﾌﾞﾙ */
	char*   piCmd;			/* ｺﾏﾝﾄﾞ */
	funp	CmdFunc;		/* ｺﾏﾝﾄﾞ関数 */
} TCMDTBL;

bool isAck = false;
TBLCmd_Task	piCmd;	// ｺﾏﾝﾄﾞ処理ﾀｽｸ用ﾃｰﾌﾞﾙ
static int32_t process_time;

toolPathReadyFlg ToolPathReadyFlg; //ツールパスを受信できたかフラグ

/// ここまで /////////////////

/// <summary>
///  厚みデータを送信するプロセス状態遷移
/// </summary>
static enum
{
	TDataSendSeqIdle,   // =0
	TDataSendSeqBegin,
	TDataSendSeqAckWait1,
	TDataSendSeqContinue,
	TDataSendSeqAckWait2,
	TDataSendSeqLast,
	TDataSendSeqAckWait3,
	TDataSendSeqComplete,
	TDataSendSeqError,
} TDataSendSeq;

/// <summary>
///  マテリアルデータを送信するプロセス状態遷移
/// </summary>
static enum
{
	MDataSendSeqIdle,   // =0
	MDataSendSeqBegin,
	MDataSendSeqAckWait1,
	MDataSendSeqContinue,
	MDataSendSeqAckWait2,
	MDataSendSeqLast,
	MDataSendSeqAckWait3,
	MDataSendSeqComplete,
	MDataSendSeqError,
} MDataSendSeq;


//関数プロトタイプ宣言  //////////////////////////////////
void	piCmd_OK();
void	piCmd_Chk();
void	piCmd_Home();
//void	piCmd_Shape();
void	piCmd_ToolPath();
void	piCmd_Start();
void	piCmd_Material();
void	piCmd_Thick();
void	piCmd_Complete();
void	piCmd_Stop();
void	piCmd_Interrupt();
void	piCmd_AlgnT();
void	piCmd_AlgnW();
void	piCmd_AlgnM();
void	piCmd_AlgnJ();
void	piCmd_AlgnE();
void	piCmd_AlgnC();

void	piCmd_Vdata();
void	piCmd_VdataAll();

///外部ファンクション・変数////////////////////
extern int	GetNum(char* dt, unsigned long* val);
extern int	GetDecimal(char* dt, int* val);
extern int	GetDouble(char* dt, double* val);
extern float valueData[];


//コマンドテーブル（ホストからメカへの指令）///////////////
static const TCMDTBL tCmdTbl[] = {
	//基本
	{"OK"		, &piCmd_OK			},
	{"CHK"		, &piCmd_Chk		},	// "CHK,OPEN/CLOSE"
	{"STOP"     , &piCmd_Stop		},	// "STOP" プロセスを停止
	{"INTR"     , &piCmd_Interrupt	},	// 割込み停止／開始
	{"HOME"     , &piCmd_Home		},	// "HOME"					原点復帰
//	{"SHAPE"    , &piCmd_Shape		},	// "SHAPE,S/C/E,AABX..."	形状データ
	{"TPATH"    , &piCmd_ToolPath   },	// "TPATH,S/C/E,(wheel,)sQABA..."	ツールパスデータ
	{"START"    , &piCmd_Start		},	// "START"					切削開始
	{"MATER"    , &piCmd_Material	},	// "MATER"					マテリアル測定開始
	{"COMPLETE" , &piCmd_Complete	},	// "COMPLETE"				切削完了
	{"VDATA"    , &piCmd_Vdata		},	// "VDATA,23,456.78"		Valueパラメータ受信	
	{"VADATA"   , &piCmd_VdataAll	},	// "VADATA,1.23,4,56,7,89........" 全Valueパラメータ受信
	{"THICK"    , &piCmd_Thick		},	// "THICK"					厚み測定開始
	{"ALGNT"    , &piCmd_AlgnT		},	// "ALGNT"					トレースアライメント
	{"ALGNW"    , &piCmd_AlgnW		},	// "ALGNW"					砥石アライメント
	{"ALGNM"    , &piCmd_AlgnM		},	// "ALGNM,n"				砥石マニュアルキャリブレーション開始（UI）
	{"ALGNJ"    , &piCmd_AlgnJ		},	// "ALGNJ,X|Z,um"			マニュアル: X/Zを動かす
	{"ALGNE"    , &piCmd_AlgnE		},	// "ALGNE"					マニュアル: 完了（記録）
	{"ALGNC"    , &piCmd_AlgnC		},	// "ALGNC"					マニュアル: 取消し
	{(char*)ENDMK	,NULL			}
};

/////スタックを自作	//////////////////
#define MAX_STACK_SIZE Value_COUNT

//valuDataのペア構造体
typedef struct  {
	int		id;
	float	val;
} valueDataPair;

// スタック構造体の定義
typedef struct {
	valueDataPair pair[MAX_STACK_SIZE];
	int top; // 現在の要素数を兼ねるインデックス
} Stack;

//valuDataのスタックの実態
Stack valueDataStack;

// スタックの初期化
void initStack() 
{
	valueDataStack.top = 0;
}

// スタックが満杯かチェック
bool isStackFull() 
{
	return valueDataStack.top >= MAX_STACK_SIZE;
}

// スタックが空か (空=true）
bool isStackEmpty() 
{
	return valueDataStack.top <= 0;
}

// データの追加 (Push)
bool StackPush(valueDataPair data)
{
	if (isStackFull()) {
		fprintf(stdout, "Stack Full!!\n");
		return false;
	}
	valueDataStack.pair[valueDataStack.top].id = data.id;
	valueDataStack.pair[valueDataStack.top].val = data.val;
	valueDataStack.top++;
	return true;
}

// データの取り出し (Pop)
valueDataPair StackPop()
{
	valueDataPair data;
	if (isStackEmpty()) {
	//	printf("エラー: スタックが空です\n");
		data.id = 0;
		data.val = 0.0;
	}
	else {
		valueDataStack.top--;
		data.id  = valueDataStack.pair[valueDataStack.top].id;
		data.val = valueDataStack.pair[valueDataStack.top].val;
	}
	return data;
}

// 最上位の要素にアクセス★データは残す★
valueDataPair StackTop() 
{
	valueDataPair data;
	if (isStackEmpty()) {
		//	printf("エラー: スタックが空です\n");
		data.id = 0;
		data.val = 0.0;
	}
	else {
	//	valueDataStack.top--;
		data.id  = valueDataStack.pair[valueDataStack.top -1].id;
		data.val = valueDataStack.pair[valueDataStack.top -1].val;
	}
	return data;
}

//// ここまで	////////////////////


/// <summary>
/// 文字列を切り取る
/// </summary>
/// <param name="s1"></param>
/// <param name="s2"></param>
/// <returns>切り取った文字列を返す</returns>
static char* strtok3(const char* s1, const char* s2)
{
    static char* top = NULL, * next = NULL;

    if (s1 != NULL) {
        top = (char*)s1;
    }
    else if (top == NULL) {
        return(NULL);
    }
    else {
        if (next == NULL) return(NULL);
        top = next + 1;
    }

    next = strpbrk(top, s2);
    if (next != NULL) {
        *next = 0;
    }
    while (*top == ' ') top++;	// 余分なスペースを除去
    return(top);
}


///////////////////// 以下、共通関数 //////////////////////////////////////////////////////

/// <summary>
/// 1文字受信する（受信を待たない）
/// </summary>
/// <param name="dt">受信した文字</param>
/// <returns>データなし:false、データあり:true</returns>
static bool piSerialGetc(uint8_t* const dt)
{
	if (serial_available(PI_COM_PORT) == true) {
		return  serial_read(PI_COM_PORT, dt);
	}
	else {
		return false;
	}
}

/// <summary>
/// 文字列を送信する 
/// </summary>
/// <param name="dt">送信する文字列</param>
/// <returns></returns>
void PiSerialPuts(const char* dt)
{
	int	len = strlen(dt);
	for (int i = 0; i < len; i++) {
//	for (int i = 0; ; i++) {
		serial_write(PI_COM_PORT, dt[i]);
		if (dt[i] == '\n') break;
	}
}

/// <summary>
/// RPiにコマンドを送信する（上記と同じだが分かりやすいように） 
/// </summary>
/// <param name="command"></param>
void PiCommandSend(const char* command)
{
	PiSerialPuts(command);
}


/// <summary>
/// 受信した文字列のコマンド部分を解析
/// </summary>
/// <returns>処理関数</returns>
static funp piCmdAnalyze()
{
    char* tok;
    int	ii, len;

//  tok = strtok3(piCmd.RcvDt, " ");
    tok = strtok3(piCmd.RcvDt, ",");
	//コマンド部分を大文字にする
	//for(ii = 0; ii < strlen(tok); ++ii) tok[ii] = toupper(tok[ii]);

	//コマンドテーブルを参照して一致するのがあるか…
    for (ii = 0; tok && tCmdTbl[ii].piCmd != (char*)ENDMK; ii++) {
        len = strlen(tCmdTbl[ii].piCmd);
        /* ｺﾏﾝﾄﾞ一致 */
        if (strncmp(tCmdTbl[ii].piCmd, tok, len) == 0)
        {
            ////長さが一致すること
            //if (strlen(tok) == len)
            return(tCmdTbl[ii].CmdFunc);	/* ｺﾏﾝﾄﾞ関数 */
        }
    }
    return(0);
}

/// <summary>
/// 受信データ蓄積、解析、処理
/// </summary>
/// <param name="dt"></param>
static void	piCmdReceive(uint8_t dt)
{
    funp CmdFunc; /* ｺﾏﾝﾄﾞ関数 */
#if false
    // エコーバック
    serial_write(PI_COM_PORT, dt);
#endif
	if (dt == '\n') // 改行(LF)
//	if (dt == '\r') // CR→CR+LF変換しない場合
		{
        if (piCmd.RcvLen > 0) {
            piCmd.RcvDt[piCmd.RcvLen] = 0;
            CmdFunc = piCmdAnalyze();	// コマンド解析
            if (CmdFunc == 0) {			// コマンド未定義
				fprintf(stdout, "Undefine Command![%s]\n", piCmd.RcvDt);
            }
            else {
                CmdFunc();					// コマンド処理実行
            }
            piCmd.RcvLen = 0;
        }
        else {
			//PiSerialPuts(OK);
		}
    }
    // 復帰 (C/R) or 無効なデータ
    else if ((dt == '\r') || (dt == '\0')) {
        ; //なにもしない
    }
    //有効なデータを蓄積する
    else {
        if (piCmd.RcvLen < sizeof(piCmd.RcvDt) - 1) {
            piCmd.RcvDt[piCmd.RcvLen] = dt; // toupper(dt);
            piCmd.RcvLen++;
        }
    }
}


/// <summary>
/// 厚みデータを送信するプロセス
/// </summary>
static void thickDataSendSequence(void)
{
	const int RECORD_LEN = 1000;	//1回の長さ
	const uint64_t timeout = 1000 * 3000;
	static int asciiLen, lastLen, binLen;
	static int count;
	static char tmpStr[1001];
	static char message[1020];
	static int nowTime;
	const bool debugFLG = false; //true ならACKを待たない

	switch (TDataSendSeq)
	{
		//最初のレコード送信
	case TDataSendSeqBegin:
		process_time = common_timer; //経過時間を計る
		nowTime = common_timer;
		//元データのサイズ
		binLen = PATH_DATA_LEN * 2 * 3; // sizeof(SampleThick);
		// 2次元配列のポインタを1次元配列にキャス
	//	uint8_t(*dataP) = (uint8_t*)SampleThick;
		uint8_t(*dataP) = (uint8_t*)ThickDataUpDn;
		//BASE64に変換
		asciiLen = encodeBase64(dataP, Base64Array, binLen);
		fprintf(stdout, "dataSize:%d asciSize:%d\n", binLen, asciiLen);
	//	fprintf(stdout, "BASE64: \n%s\n", Base64Array);
		count = 0;
		strcpy(message, "THICK,S,");
		memset(tmpStr, '\0', sizeof(tmpStr)); // tmp[]全体をヌル
		strncpy(tmpStr, Base64Array + count, RECORD_LEN);
		strcat(message, tmpStr);
		strcat(message, "\r\n");
		PiSerialPuts(message);
		isAck = false;
		count += RECORD_LEN;
		fprintf(stdout, "count:%d\n", count);
		TDataSendSeq = TDataSendSeqAckWait1;
		break;

		//ACK待ち1
	case TDataSendSeqAckWait1:
		if (common_timer - nowTime > timeout) {
			TDataSendSeq = TDataSendSeqError;
		}
		else if (isAck) {
			TDataSendSeq = TDataSendSeqContinue;
		}
		//デバッグでACKをパス
		else if (debugFLG && common_timer - nowTime >= 100 * 1000) {
			TDataSendSeq = TDataSendSeqContinue;
		}
		break;

		//継続レコード送信
	case TDataSendSeqContinue:
		strcpy(message, "THICK,C,");
		memset(tmpStr, '\0', sizeof(tmpStr)); // tmp[]全体をヌル
		strncpy(tmpStr, Base64Array + count, RECORD_LEN);
		strcat(message, tmpStr);
		strcat(message, "\r\n");
		PiSerialPuts(message);
		isAck = false;
		count += RECORD_LEN;
		fprintf(stdout, "count:%d\n", count);
		//残り1000バイト以下かどうか?
		if (RECORD_LEN >= asciiLen - count) {
			TDataSendSeq = TDataSendSeqLast;
			break;
		}
		nowTime = common_timer;
		TDataSendSeq = TDataSendSeqAckWait2;
		break;

		//ACK待ち2
	case TDataSendSeqAckWait2:
		if (common_timer - nowTime > timeout) {
			TDataSendSeq = TDataSendSeqError;
		}
		else if (isAck) {
			TDataSendSeq = TDataSendSeqContinue;
		}
		//デバッグでACKをパス
		else if (debugFLG && common_timer - nowTime >= 100 * 1000) {
			TDataSendSeq = TDataSendSeqContinue;
		}
		break;

		//最後のレコード送信
	case TDataSendSeqLast:
		lastLen = asciiLen - count;
		strcpy(message, "THICK,E,");
		memset(tmpStr, '\0', sizeof(tmpStr)); // tmp[]全体をヌルにしないと1000文字全部コピーされる
		strncpy(tmpStr, Base64Array + count, lastLen);
		strcat(message, tmpStr);
		strcat(message, "\r\n");
	//	int len = strlen(message);
		PiSerialPuts(message);
		isAck = false;
		count += lastLen;
	//	fprintf(stdout, "count:%d lastLen:%d realLen:%d\n ", count, lastLen);
		fprintf(stdout, "count:%d\n", count);
		nowTime = common_timer;
		TDataSendSeq = TDataSendSeqAckWait3;
		break;

	case TDataSendSeqAckWait3:
		if (common_timer - nowTime > timeout) {
			TDataSendSeq = TDataSendSeqError;
		}
		else if (isAck) {
			TDataSendSeq = TDataSendSeqComplete;
		}
		//デバッグでACKをパス
		else if (debugFLG && common_timer - nowTime >= 100 * 1000) {
			TDataSendSeq = TDataSendSeqComplete;
		}
		break;

	case TDataSendSeqComplete:
		// 経過時間を取得
		int keikaTime = (common_timer - process_time) / 1000;
		fprintf(stdout, "TDataSendComplete TIME(ms):%d\n", keikaTime);
		TDataSendSeq = TDataSendSeqIdle;
		break;

	case TDataSendSeqError:
		fprintf(stdout, "TDataSendSeqError (;_;)\n");
		TDataSendSeq = TDataSendSeqIdle;
		break;
	default:
		break;
	}
}

/// <summary>
/// マテリアルデータを送信するプロセス
/// </summary>
static void materialDataSendSequence(void)
{
	const int RECORD_LEN = 1000;	//1回の長さ
	const uint64_t timeout = 1000 * 3000;
	static int asciiLen, lastLen, binLen;
	static int count;
	static char tmpStr[1001];
	static char message[1020];
	static int nowTime;
	const bool debugFLG = false; //true ならACKを待たない

	switch (MDataSendSeq)
	{
		//最初のレコード送信
	case MDataSendSeqBegin:
		process_time = common_timer; //経過時間を計る
		nowTime = common_timer;
		//元データのサイズ
		binLen = PATH_DATA_LEN * 2; // 1000*short;
		// uint16_tの配列をchar型ポインタにキャスト
		uint8_t* mtDataP = (uint8_t*)ShapeMaterialTmp;
		//BASE64に変換
		asciiLen = encodeBase64(mtDataP, Base64Array, binLen);
		fprintf(stdout, "Ascii size : %d\n", asciiLen);
		//	fprintf(stdout, "BASE64: \n%s\n", Base64Array);
		count = 0;
		strcpy(message, "MATERIAL,S,");
		memset(tmpStr, '\0', sizeof(tmpStr)); // tmp[]全体をヌル
		strncpy(tmpStr, Base64Array + count, RECORD_LEN);
		strcat(message, tmpStr);
		strcat(message, "\r\n");
		PiSerialPuts(message);
		isAck = false;
		count += RECORD_LEN;
		fprintf(stdout, "count:%d\n", count);
		MDataSendSeq = MDataSendSeqAckWait1;
		break;

		//ACK待ち1
	case MDataSendSeqAckWait1:
		if (common_timer - nowTime > timeout) {
			MDataSendSeq = MDataSendSeqError;
		}
		else if (isAck) {
			MDataSendSeq = MDataSendSeqContinue;
		}
		//デバッグでACKをパス
		else if (debugFLG && common_timer - nowTime >= 100 * 1000) {
			MDataSendSeq = MDataSendSeqContinue;
		}
		break;

		//継続レコード送信
	case MDataSendSeqContinue:
		strcpy(message, "MATERIAL,C,");
		memset(tmpStr, '\0', sizeof(tmpStr)); // tmp[]全体をヌル
		strncpy(tmpStr, Base64Array + count, RECORD_LEN);
		strcat(message, tmpStr);
		strcat(message, "\r\n");
		PiSerialPuts(message);
		isAck = false;
		count += RECORD_LEN;
		fprintf(stdout, "count:%d\n", count);
		//残り1000バイト以下かどうか?
		if (RECORD_LEN >= asciiLen - count) {
			MDataSendSeq = MDataSendSeqLast;
			break;
		}
		nowTime = common_timer;
		MDataSendSeq = MDataSendSeqAckWait2;
		break;

		//ACK待ち2
	case MDataSendSeqAckWait2:
		if (common_timer - nowTime > timeout) {
			MDataSendSeq = MDataSendSeqError;
		}
		else if (isAck) {
			MDataSendSeq = MDataSendSeqContinue;
		}
		//デバッグでACKをパス
		else if (debugFLG && common_timer - nowTime >= 100 * 1000) {
			MDataSendSeq = MDataSendSeqContinue;
		}
		break;

		//最後のレコード送信
	case MDataSendSeqLast:
		lastLen = asciiLen - count;
		strcpy(message, "MATERIAL,E,");
		memset(tmpStr, '\0', sizeof(tmpStr)); // tmp[]全体をヌルにしないと1000文字全部コピーされる
		strncpy(tmpStr, Base64Array + count, lastLen);
		strcat(message, tmpStr);
		strcat(message, "\r\n");
		PiSerialPuts(message);
		isAck = false;
		count += lastLen;
		//	fprintf(stdout, "count:%d lastLen:%d realLen:%d\n ", count, lastLen);
		fprintf(stdout, "count:%d\n", count);
		nowTime = common_timer;
		MDataSendSeq = MDataSendSeqAckWait3;
		break;

	case MDataSendSeqAckWait3:
		if (common_timer - nowTime > timeout) {
			MDataSendSeq = MDataSendSeqError;
		}
		else if (isAck) {
			MDataSendSeq = MDataSendSeqComplete;
		}
		//デバッグでACKをパス
		else if (debugFLG && common_timer - nowTime >= 100 * 1000) {
			MDataSendSeq = MDataSendSeqComplete;
		}
		break;

	case MDataSendSeqComplete:
		// 経過時間を取得
		int keikaTime = (common_timer - process_time) / 1000;
		fprintf(stdout, "MDataSendComplete TIME(ms):%d\n", keikaTime);
		MDataSendSeq = MDataSendSeqIdle;
		break;

	case MDataSendSeqError:
		fprintf(stdout, "MDataSendSeqError (;_;)\n");
		MDataSendSeq = MDataSendSeqIdle;
		break;
	default:
		break;
	}
}


/// <summary>
/// ラスパイにValueパラメータを送信する（スタックに積むだけ）
/// </summary>
/// <param name="id"></param>
/// <param name="val"></param>
void RpiSendValueData(int id, float val)
{
	valueDataPair data;
	//スタックに積む
	data.id = id;
	data.val = val;
	StackPush(data);
}

//Valueデータ送信シーケンス
static enum
{
	ValueDataSendIdele,
	ValueDataSendBegin,
	ValueDataSendAckWait,
	ValueDataSendComlete,
	ValueDataSendError,
} valueDataSendSeq;

/// <summary>
/// Valueパラメータをラスパイに送信するシーケンス
/// </summary>
/// <param name=""></param>
static void  valueDataSendSequence(void)
{
	const uint64_t timeout = 1000 * 3000;
	valueDataPair dataPair;
	static int id;
	static float value;
	static char message[20];
	static char idStr[4];
	static char valueStr[10];
	const bool debugFLG = false; //true ならACKを待たない
	static int nowTime;

	//スタックが空ならなにもしない
	if (isStackEmpty()) {
		return;
	}
	//アイドルなら転送開始
	if (valueDataSendSeq == ValueDataSendIdele) {
		valueDataSendSeq = ValueDataSendBegin;
	}
	//転送開始
	switch (valueDataSendSeq)
	{
		//転送開始
	case ValueDataSendBegin:
		nowTime = common_timer;
		// 最新のデータを取得する（スタックは変化しない）
		dataPair = StackTop();
		id = dataPair.id;
		// 数値を文字列に変換（カンマ付き）
		snprintf(idStr, sizeof(idStr), "%d,", id);
		value = dataPair.val;
		// 数値を文字列に変換（CRLF付き）
		snprintf(valueStr, sizeof(valueStr), "%.2f\r\n", value);
		//送信メッセージを作る
		strcpy(message, "VDATA,");
		strcat(message, idStr);
		strcat(message, valueStr);
		PiSerialPuts(message);
		isAck = false;
		valueDataSendSeq = ValueDataSendAckWait;
		break;
		//ACK待ち
	case ValueDataSendAckWait:
		if (common_timer - nowTime > timeout) {
			valueDataSendSeq = ValueDataSendError;
		}
		else if (isAck) {
			valueDataSendSeq = ValueDataSendComlete;
		}
		//デバッグでACKをパス
		else if (debugFLG && common_timer - nowTime >= 100 * 1000) {
			valueDataSendSeq = ValueDataSendComlete;
		}
		break;
		//成功
	case ValueDataSendComlete:
		StackPop(); // データを削除
		valueDataSendSeq = ValueDataSendIdele;
		fprintf(stdout, "ValueDataSend OK\n");
		break;
		//エラー
	case ValueDataSendError:
		StackPop(); // エラーでもとりあえずデータを削除
		fprintf(stdout, "ValueDataSendSeqError(;_;)\n");
		valueDataSendSeq = ValueDataSendIdele;
		break;
	default:
		break;
	}
}


/// <summary>
/// Rpiコマンド処理のメイン
/// </summary>
/// <param name=""></param>
void RpiCommand(void)
{
	uint8_t dt;

	//受信を監視
    if (piSerialGetc(&dt)) 
    {   //データがあればコマンド解析処理

        ////CR / LFを受信したら…
        //if (dt == '\r' || dt == '\n')
        //{
        //}

        piCmdReceive(dt); //コマンド解析
    }

	//厚みデータを送信するプロセス
	thickDataSendSequence();

	//マテリアlデータを送信するプロセス
	materialDataSendSequence();

	//Valueパラメータを送信するプロセス
	valueDataSendSequence();
}


//プロセス起動///////

/// <summary>
/// 厚みデータ送信プロセスを起動する
/// </summary>
/// <param name=""></param>
void RpiThickDataSend(void)
{
	//プロセス起動
	if (TDataSendSeq == TDataSendSeqIdle) {
		TDataSendSeq = TDataSendSeqBegin;
	}
	else {
		fprintf(stdout, "ThickDataSendProcess Busy!!\n");
	}
}

/// <summary>
/// マテリアルデータ送信プロセスを起動する
/// </summary>
/// <param name=""></param>
void RpiMaterialDataSend(void)
{
	//MaterialData（intの1000）をuint16_tにキャストしてShapeMaterialTmp（ushort）にコピー
	for (int i = 0; i < 1000; ++i) {
		//uint16_tにキャスト
		ShapeMaterialTmp[i] = (uint16_t)MaterialData[i];
	}
	//プロセス起動
	if (MDataSendSeq == MDataSendSeqIdle) {
		MDataSendSeq = MDataSendSeqBegin;
	}
	else {
		fprintf(stdout, "MaterialDataSendProcess Busy!!\n");
	}
}


////////////////////////////////////////////////////////////////////////////////////////////////
/////コマンドファンクション実装 ////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////

#if false
/// <summary>
/// ホストからShapeデータを受信 "SHAPE"
/// </summary>
/// <param name=""></param>
void piCmd_Shape(void)
{
	char* mode;	    //S:最初、C:続きあり、E:終わり
	char* asciiData;
	static int totalBinLen;

	mode = strtok3(NULL, ",");

	//第１引数は継続モード
	if (*mode != 'S' && *mode != 'C' && *mode != 'E') {
		PiSerialPuts(NG);
		return;
	}
	//第２引数はShapeデータ
	asciiData = strtok3(NULL, ",");

	//応答を送信
	PiSerialPuts(OK);

	//開始レコード
	if (*mode == 'S') {
		strcpy(Base64Array, asciiData);	//ASCIIバッファにコピー
	}
	//開始レコード以外
	else {
		strcat(Base64Array, asciiData);	//ASCIIバッファに追加
	}
	//終了レコードならASCIIをデコードしてint配列にイメージ格納する
	if (*mode == 'E') {
		uint8_t* bytePtr = (uint8_t*)ShapeMaterialTmp;	//shortの配列をchar型ポインタにキャスト
		int totalBase64Len = strlen(Base64Array);
		//バイナリにデコード
		totalBinLen = decodeBase64(bytePtr, Base64Array, totalBase64Len);
		fprintf(stdout, "\n[%c] AsciiLen:%d BinLen:%d\n", *mode, totalBase64Len, totalBinLen);
		if (totalBinLen != (1000 * sizeof(short))) {
			fprintf(stdout, "Shape Bin Length Error:%d\n", totalBinLen);
		}
		//int16_tの1000ポイントを1200ポイントのintにして移動平均する
		//(1)int16_t[]をint[]にキャストして置き換える
		for (int i = 0; i < PATH_DATA_LEN; i++) {
			TraceData[i] = (int)ShapeMaterialTmp[i];
		}

		//1000ポイントデバッグ表示
	//	fprintf(stdout, "=======RPi Shape Data=====\nRR,XX,YY\r\n");
		fprintf(stdout, "=======RPi Shape Data=====\nRR\r\n");
		for (int i = 0; i < 1000; i += 1) {
			//double theta = 2.0 * 3.1415 * (double)(i) / (double)1000;
			//int xx = (int)((double)TraceData[i] * sin(theta));
			//int yy = (int)((double)TraceData[i] * cos(theta));
			//fprintf(stdout, "%d,%d,%d\r\n", TraceData[i], xx, yy);
			fprintf(stdout, "%d,", TraceData[i]);
		}
		fprintf(stdout, "\n");

		//1000ポイントを1200ポイントに拡張
		DataExpand(TraceData, TraceData, TRACE_DATA_LEN);

		////移動平均
		//simplLPF(TRACE_DATA_LEN, TraceData, TraceData, 0); //コピーするだけ

		////デバッグ表示
		//for (int i = 0; i < 10; i += 1)
		//	fprintf(stdout, "%d, %d\r\n", i, TraceData[i]);
		//fprintf(stdout, ":\n");
		//for (int i = TRACE_DATA_LEN - 10; i < TRACE_DATA_LEN; i += 1)
		//	fprintf(stdout, "%d, %d\r\n", i, TraceData[i]);

		//Shapeデータの読み出しが終了したらフラグをON
		ShapeDataExists = true;
		//PiSerialPuts("SHAPE,REAED\r\n");
	}
}
#endif

/// <summary>
/// ツールパス受信の共通ファンクション
/// </summary>
void piCmd_ToolPath()
{
	char* tok;
	char* mode;
		// R1:粗1回
		// R2:粗2回
		// R3:粗3回
		// RM:粗N回の1周目   "TPATH,RM,wheel,N,data"  data=S,X,Z,T (R1と同じ並び) N=総周回数
		// RN:粗N回のk周目   "TPATH,RN,wheel,k,data"  data=X,Z,T (Shapeなし) k=2..N
		// RL:1周ずつ送るN回の1周目（Shapeなし、仕上げ平/V・鏡面平/V など）"TPATH,RL,wheel,N,data" data=X,Z,T
		//    2周目以降は RN。どの砥石でも、何周・どこを・どの速さで削るかは RPi が決める
		// F1:仕上げ1回
		// F2:仕上げ2回
		// G1:溝 
		// C:続きあり
		// E:終わり
		// T:テスト
    char* asciiData;
	static int binLenA;
	static int binLenB;
	unsigned long wheel;	//砥石
	static uint8_t* bytePtr;
	unsigned long passNo = 0;	//粗N回: RM=総周回数N, RN=周回番号k
	unsigned long passStep = 0;	//仕上げ/鏡面N回: 1周ごとに寄せる量 d(um)
	static bool rxNextPass = false;	//今受信中のデータは粗N回の2周目以降(RN)
	static bool rxNextPassErr = false;	//RNの開始レコードが不正だった
	static int rxPassNo = 0;
	static bool rxLapNoShape = false;	//RL: 1周目に Shape がない（X,Z,T だけ）
	mode = strtok3(NULL, ",");

	//第2引数が 'R, F, G, P, T'の場合、第3引数は砥石番号
	if (*mode == 'R' || *mode == 'F' || *mode == 'G' || *mode == 'P' || *mode == 'T') {
		tok = strtok3(NULL, ",");
		//砥石番号
		if (tok == NULL || (tok != NULL && GetNum(tok, &wheel) <= 0)) {
			fprintf(stdout, "No Wheel No!!\r\n");//砥石設定なし
			return;
		}
		//砥石番号をグローバル変数に設定
		else {
			WheelSelect = (int)wheel; //砥石 0-8
			fprintf(stdout, "Wheel No(1-9):%d,Name[%s]\r\n", WheelSelect, StoneName[WheelSelect - 1]);
			WheelSelect -= 1;	//Qtのホイールテーブルは1から始まるので(-1)しておく 0-8 
		}
		//仕上げ/鏡面N回(FN/PN)は 第4引数が回数N、第5引数が寄せ量d(um)、第6引数がパスデータ
		if ((*(mode + 0) == 'F' || *(mode + 0) == 'P') && *(mode + 1) == 'N') {
			tok = strtok3(NULL, ",");
			if (tok == NULL || GetNum(tok, &passNo) <= 0 || passNo < 1) {
				fprintf(stdout, "No Finish Pass No!!\r\n");
				return;
			}
			tok = strtok3(NULL, ",");
			if (tok == NULL || GetNum(tok, &passStep) < 0) {
				fprintf(stdout, "No Finish Pass Step!!\r\n");
				return;
			}
		}
		//粗N回(RM/RN)は 第4引数が回数、第5引数がパスデータ
		if (*(mode + 0) == 'R' && (*(mode + 1) == 'M' || *(mode + 1) == 'N' || *(mode + 1) == 'L')) {
			tok = strtok3(NULL, ",");
			if (tok == NULL || GetNum(tok, &passNo) <= 0) {
				fprintf(stdout, "No Rough Pass No!!\r\n");
				return;
			}
		}
		// 第4引数は パスデータ
		asciiData = strtok3(NULL, ",");
	}
	//'C" or 'E' の場合、第2引数はToolPathデータ
	else{
		//ToolPath データ
		asciiData = strtok3(NULL, ",");
	}
	//応答を送信
	PiSerialPuts(OK);

	//給水モード "W<n>"（開始レコードのモードの後ろ、例 "F1W3"）。RN(粗N回の2周目以降)は1周目の設定のまま
	if ((*mode == 'R' || *mode == 'F' || *mode == 'G' || *mode == 'P') && !(*(mode + 0) == 'R' && *(mode + 1) == 'N')) {
		char* w = strchr(mode, 'W');
		CutWaterMode = (w != NULL && w[1] >= '0' && w[1] <= '3') ? (w[1] - '0') : -1;
	}

	//開始レコード
	if (*mode == 'R' || (*mode == 'F' && *(mode + 1) != 'N') || *mode == 'G' || *mode == 'T') {
		strcpy(Base64Array, asciiData);	//ASCIIバッファにコピー
		rxNextPass = false;
		rxNextPassErr = false;
		//粗N回の1周目（RM: S,X,Z,T は粗1回と同じ並び / RL: X,Z,T だけ）
		if (*(mode + 0) == 'R' && (*(mode + 1) == 'M' || *(mode + 1) == 'L')) {
			rxLapNoShape = (*(mode + 1) == 'L');
			if (rxLapNoShape) {
				bytePtr = (uint8_t*)DramPathDataUi3;
				binLenA = 1001 * 3 * sizeof(short); //X,Z,T
			}
			else {
				bytePtr = (uint8_t*)DramPathDataUi4;
				binLenA = 1001 * 4 * sizeof(short); //S,X,Z,T
			}
			PathDataType = RoughMulti;
			RoughPassTotal = (int)passNo;
			RoughPassRecv = 0;
			RoughNextRxFlg = false;
			RoughLapReady = 0;
			RoughLapStarted = 0;
			rxPassNo = 1;
		}
		//粗N回の2周目以降 ★切削中に受信する。PathDataTypeは変えない（割込みが参照中）★
		else if (*(mode + 0) == 'R' && *(mode + 1) == 'N') {
			bytePtr = (uint8_t*)DramPathDataUi3;
			binLenA = 1001 * 3 * sizeof(short); //X,Z,T
			rxNextPass = true;
			rxPassNo = (int)passNo;
			if (PathDataType != RoughMulti || rxPassNo != RoughPassRecv + 1 || rxPassNo > RoughPassTotal) {
				fprintf(stdout, "!!!!! Rough Pass Order Error: type:%d recv:%d now:%d total:%d !!!!!\n",
					PathDataType, rxPassNo, RoughPassRecv, RoughPassTotal);
				rxNextPassErr = true;	//終了レコードで捨てる → JOB側のタイムアウトでエラー停止
			}
		}
		//粗1回
		else if (*(mode + 0) == 'R' && *(mode + 1) == '1') {
			bytePtr = (uint8_t*)DramPathDataUi4;	//shortの配列をchar型ポインタにキャスト
			binLenA = 1001 * 4 * sizeof(short); //S,X,Z,T
			PathDataType = Rough1st;
		}
		//粗2回
		else if (*(mode + 0) == 'R' && *(mode + 1) == '2') {
			bytePtr = (uint8_t*)DramPathDataUi7;	//shortの配列をchar型ポインタにキャスト
			binLenA = 1001 * 7 * sizeof(short); //S,X1,Z1,T1,X2,Z2,T2
			PathDataType = Rough2nd;
		}
		//粗3回
		else if (*(mode + 0) == 'R' && *(mode + 1) == '3') {
			bytePtr = (uint8_t*)DramPathDataUi10;	//shortの配列をchar型ポインタにキャスト
			binLenA = 1001 * 10 * sizeof(short); //S,X1,Z1,T1,X2,Z2,T2,X3,Z3,T3
			PathDataType = Rough3rd;
		}
		//仕上げ1回
		else if (*(mode + 0) == 'F' && *(mode + 1) == '1') {
			bytePtr = (uint8_t*)DramPathDataUi3;	//shortの配列をchar型ポインタにキャスト
			binLenA = 1001 * 3 * sizeof(short); //X1,Z1,T1
			PathDataType = Finish1st;
		}
		//仕上げ2回
		else if (*(mode + 0) == 'F' && *(mode + 1) == '2') { //X,Z,Tで1回目と2回目はオフセットXだけ変化させる
			bytePtr = (uint8_t*)DramPathDataUi3;	//shortの配列をchar型ポインタにキャスト
			binLenA = 1001 * 3 * sizeof(short); //
			PathDataType = Finish2nd;
		}
		//溝
		else if (*(mode + 0) == 'G' && *(mode + 1) == '1') {
			bytePtr = (uint8_t*)DramPathDataUi4;	//shortの配列をchar型ポインタにキャスト
			binLenA = 1001 * 4 * sizeof(short); //X,Z1,T,Z2
			PathDataType = Grooveing;
		}

		fprintf(stdout, "ToolPath Receive Mode:[%s]\n", mode);
	}
	//仕上げ/鏡面N回 (FN/PN)
	else if ((*(mode + 0) == 'F' || *(mode + 0) == 'P') && *(mode + 1) == 'N') {
		strcpy(Base64Array, asciiData);	//ASCIIバッファにコピー
		bytePtr = (uint8_t*)DramPathDataUi3;
		binLenA = 1001 * 3 * sizeof(short); //X,Z,T
		PathDataType = FinishMulti;
		rxNextPass = false;
		rxNextPassErr = false;
		FinishPassTotal = (int)passNo;
		FinishPassStepUm = (int)passStep;
		fprintf(stdout, "ToolPath Receive Mode:[%s] N=%d d=%dum\n", mode, FinishPassTotal, FinishPassStepUm);
	}
	//ポリッシュ
	else if(*mode == 'P'){
		strcpy(Base64Array, asciiData);	//ASCIIバッファにコピー
		bytePtr = (uint8_t*)DramPathDataUi3;
		binLenA = 1001 * 3 * sizeof(short); //X1,Z1,T1
		PathDataType = Polish;	//ポリッシュ
	}
	//開始レコード以外
	else {
		strcat(Base64Array, asciiData);	//ASCIIバッファに追加
	}
	//終了レコードならASCIIをデコードしてint配列にイメージ格納する
	if (*mode == 'E') {
		int totalBase64Len = strlen(Base64Array);
		//バイナリにデコード
		binLenB = decodeBase64(bytePtr, Base64Array, totalBase64Len);
		fprintf(stdout, "[%c] AsciiLen:%d BinLen:%d,%d\n", *mode, totalBase64Len, binLenA, binLenB);
		//粗N回の2周目以降(RN)はここで完結する（割込みが使っているテーブルには触らない）
		if (rxNextPass) {
			rxNextPass = false;
			if (rxNextPassErr || binLenA != binLenB) {
				//エラー: フラグを立てない → JOB側のタイムアウトでエラー停止（IntrFlg=falseで固まらせない）
				fprintf(stdout, "!!!!!Rough Pass[%d] Receive Error:%d !!!!!!\n", rxPassNo, binLenB);
				return;
			}
			for (int i = 0; i <= PATH_DATA_LEN; ++i) {
				DramPathDataInt[i][0] = (uint32_t)DramPathDataUi3[i][0]; //X
				DramPathDataInt[i][1] = (int16_t)DramPathDataUi3[i][1];  //Z（面取り等でマイナスがあるので符号付き）
				DramPathDataInt[i][2] = (uint32_t)DramPathDataUi3[i][2]; //T
			}
			RoughPassRecv = rxPassNo;
			fprintf(stdout, "-----Rough Pass [%d/%d] Received-----\n", RoughPassRecv, RoughPassTotal);
			PiSerialPuts("TPATH_READ\r\n");
			RoughNextRxFlg = true;	//JOB側で展開する（ToolPathReadyFlgは使わない）
			return;
		}
		if (binLenA != binLenB) {
			/// !!!!!!!エラー!!!!!!!!
			fprintf(stdout, "!!!!!Tool Path Bin Length Error:%d !!!!!!\n", binLenB);
			IntrFlg = false; //メカを止める
		}
		//fprintf(stdout, "%s\n", Base64Array);

		//すべてのuint16_t型データをuint32_t型のDramPathDataInt[]に置き換える
		for (int i = 0; i <= PATH_DATA_LEN; ++i) {
			// 仕上げ1回 / 仕上げ・鏡面N回
			if (PathDataType == Finish1st || PathDataType == FinishMulti) { 
				//Shapeデータなし
				DramPathDataInt[i][0] = (uint32_t)DramPathDataUi3[i][0]; //X
				DramPathDataInt[i][2] = (uint32_t)DramPathDataUi3[i][2]; //T
				//面取りの時にZがマイナスになるときがあるので修正する ★uint16の範囲は-32768～32767
				int tmpData = DramPathDataUi3[i][1];
				if (tmpData >= 32767) 
					DramPathDataInt[i][1] = tmpData - 65536;			  //Z
				else 
					DramPathDataInt[i][1] = tmpData;					  //Z
			}
			// ポリッシュ (2026-12-05 fix: この分岐がなく、前の仕上げのXZTのままポリッシュしていた)
			else if (PathDataType == Polish) {
				DramPathDataInt[i][0] = (uint32_t)DramPathDataUi3[i][0]; //X
				DramPathDataInt[i][2] = (uint32_t)DramPathDataUi3[i][2]; //T
				int tmpData = DramPathDataUi3[i][1];
				if (tmpData >= 32767)
					DramPathDataInt[i][1] = tmpData - 65536;			  //Z
				else
					DramPathDataInt[i][1] = tmpData;					  //Z
			}
			// 仕上げ2回
			else if (PathDataType == Finish2nd) {	// S,X1,Z1,T1
				//Shapeデータなし
				DramPathDataInt[i][0] = (uint32_t)DramPathDataUi3[i][0]; //X
				DramPathDataInt[i][1] = (uint32_t)DramPathDataUi3[i][1]; //Z
				DramPathDataInt[i][2] = (uint32_t)DramPathDataUi3[i][2]; //T
			}
			//溝
			else if (PathDataType == Grooveing) {	// S,X,Z1,T,Z2
				//Shapeデータなし
				DramPathDataInt[i][0] = (uint32_t)DramPathDataUi4[i][0]; //X
				DramPathDataInt[i][1] = (uint32_t)DramPathDataUi4[i][1]; //Z1
				DramPathDataInt[i][2] = (uint32_t)DramPathDataUi4[i][2]; //T
				DramPathDataInt[i][3] = (uint32_t)DramPathDataUi4[i][3]; //Z2
			}
			//1周ずつ送るN回の1周目で Shape なし (RL): X,Z,T
			else if (PathDataType == RoughMulti && rxLapNoShape) {
				DramPathDataInt[i][0] = (uint32_t)DramPathDataUi3[i][0]; //X
				DramPathDataInt[i][1] = (int16_t)DramPathDataUi3[i][1];  //Z（符号付き）
				DramPathDataInt[i][2] = (uint32_t)DramPathDataUi3[i][2]; //T
			}
			//粗1回 / 粗N回の1周目
			else if (PathDataType == Rough1st || PathDataType == RoughMulti) { // S,X,Z,T
				TraceData[i]          = (uint32_t)DramPathDataUi4[i][0]; // Shapeデータあり
				DramPathDataInt[i][0] = (uint32_t)DramPathDataUi4[i][1]; //X
				DramPathDataInt[i][1] = (uint32_t)DramPathDataUi4[i][2]; //Z
				DramPathDataInt[i][2] = (uint32_t)DramPathDataUi4[i][3]; //T
			}
			//粗2回
			else if (PathDataType == Rough2nd) {		// S,X1,Z1,T1,X2,Z2,T2
				TraceData[i]          = (uint32_t)DramPathDataUi7[i][0]; // Shapeデータあり
				DramPathDataInt[i][0] = (uint32_t)DramPathDataUi7[i][1]; //X1
				DramPathDataInt[i][1] = (uint32_t)DramPathDataUi7[i][2]; //Z1
				DramPathDataInt[i][2] = (uint32_t)DramPathDataUi7[i][3]; //T1
				DramPathDataInt[i][3] = (uint32_t)DramPathDataUi7[i][4]; //X2
				DramPathDataInt[i][4] = (uint32_t)DramPathDataUi7[i][5]; //Z2
				DramPathDataInt[i][5] = (uint32_t)DramPathDataUi7[i][6]; //T2
			}
			//粗3回
			else if (PathDataType == Rough3rd) {		// S,X1,Z1,T1,X2,Z2,T2,X3,Z3,T3
				TraceData[i]          = (uint32_t)DramPathDataUi10[i][0]; // Shapeデータあり
				DramPathDataInt[i][0] = (uint32_t)DramPathDataUi10[i][1]; //X1 
				DramPathDataInt[i][1] = (uint32_t)DramPathDataUi10[i][2]; //Z1
				DramPathDataInt[i][2] = (uint32_t)DramPathDataUi10[i][3]; //T1
				DramPathDataInt[i][3] = (uint32_t)DramPathDataUi10[i][4]; //X2
				DramPathDataInt[i][4] = (uint32_t)DramPathDataUi10[i][5]; //Z2
				DramPathDataInt[i][5] = (uint32_t)DramPathDataUi10[i][6]; //T2
				DramPathDataInt[i][6] = (uint32_t)DramPathDataUi10[i][7]; //X3
				DramPathDataInt[i][7] = (uint32_t)DramPathDataUi10[i][8]; //Z3
				DramPathDataInt[i][8] = (uint32_t)DramPathDataUi10[i][9]; //T3
			}
		}
		//デバッグ表示
		//Shapeデータがあるとき…
		if (PathDataType == Rough1st || PathDataType == Rough2nd || PathDataType == Rough3rd || (PathDataType == RoughMulti && !rxLapNoShape)) {
			////1000ポイントデバッグ表示
			//fprintf(stdout, "=======RPi Shape Data=====\nRR\r\n");
			//for (int i = 0; i < 1000; i += 10) {
			//	fprintf(stdout, "%d,", TraceData[i]);
			//}
			//fprintf(stdout, "\n");
	
			//1000ポイントを1200ポイントに拡張
			DataExpand(TraceData, TraceData, TRACE_DATA_LEN);
			//ShapeデータありますフラグをON
			ShapeDataExists = true;
		}

		//デバッグ表示
		fprintf(stdout, "-----Tool Path Data-----\n");
		if (PathDataType == RoughMulti) {
			RoughPassRecv = 1;
			fprintf(stdout, "-----Rough Pass [1/%d] Received-----\n", RoughPassTotal);
		}
	//	if (PathDataType == Rough1st || PathDataType == Finish1st) {
		if (PathDataType == Rough1st || PathDataType == Finish1st || PathDataType == Finish2nd || PathDataType == Polish ||
			PathDataType == RoughMulti || PathDataType == FinishMulti) {
			//デバッグ表示
			for (int i = 0; i < 6; i++) {
				fprintf(stdout, "%4d,", i);
				for (int j = 0; j < 3; j++) {
					fprintf(stdout, "%5d,", DramPathDataInt[i][j]);
				}
				fprintf(stdout, "\n");
			}
			fprintf(stdout, ":\n");
			for (int i = 995; i <= 1000; i++) {
				fprintf(stdout, "%4d,", i);
				for (int j = 0; j < 3; j++) {
					fprintf(stdout, "%5d,", DramPathDataInt[i][j]);
				}
				fprintf(stdout, "\x08\n");
			}
		}
		else if (PathDataType == Rough2nd){
			//デバッグ表示
			for (int i = 0; i < 6; i++) {
				fprintf(stdout, "%4d,", i);
				for (int j = 0; j < 6; j++) {
					fprintf(stdout, "%5d,", DramPathDataInt[i][j]);
				}
				fprintf(stdout, "\n");
			}
			fprintf(stdout, ":\n");
			for (int i = 995; i <= 1000; i++) {
				fprintf(stdout, "%4d,", i);
				for (int j = 0; j < 6; j++) {
					fprintf(stdout, "%5d,", DramPathDataInt[i][j]);
				}
				fprintf(stdout, "\x08\n");
			}
		}
		else if (PathDataType == Rough3rd) {
			//デバッグ表示
			for (int i = 0; i < 6; i++) {
				fprintf(stdout, "%4d,", i);
				for (int j = 0; j < 9; j++) {
					fprintf(stdout, "%5d,", DramPathDataInt[i][j]);
				}
				fprintf(stdout, "\n");
			}
			fprintf(stdout, ":\n");
			for (int i = 995; i <= 1000; i++) {
				fprintf(stdout, "%4d,", i);
				for (int j = 0; j < 9; j++) {
					fprintf(stdout, "%5d,", DramPathDataInt[i][j]);
				}
				fprintf(stdout, "\x08\n");
			}
		}

		//IntrFlg = false; 		//デバッグのため停止
 
		//パスの読み出しが終了したら応答を返す
		PiSerialPuts("TPATH_READ\r\n");
		//ツールパス受信完了フラグ ON
		SetTpathReadyFlg(Ready); 
	}
}


/// <summary>
/// 原点復帰
/// </summary>
void piCmd_Home(void)
{
	t_phase = PhaseBegin;
	while (1) {
		if (t_phase == PhaseExit)
			break;
	}
	b_hp_phase = PhaseBegin;
	x_hp_phase = PhaseBegin;
	z_hp_phase = PhaseBegin;
	chuck_release();
	PiSerialPuts(OK); //応答
	SetTpathReadyFlg(NotReady);
}


//// "OK" なら ACK
void piCmd_OK(void)
{
	isAck = true;
	fprintf(stdout, "<ACK>\n");
}

/// <summary>
/// 切削開始
/// </summary>
void piCmd_Start()
{
//	char* tok;
//	unsigned long acm_speed;
	//tok = strtok3(NULL, ",");
	////第1引数（砥石速度）がなければエラー
	//if (tok == NULL || (tok != NULL && GetNum(tok, &acm_speed) <= 0)) {
	//	fprintf(stdout, "No Motor Speed!!\r\n");//砥石速度設定なし
	//	return;
	//}
	////引数があれば・・・
	//else {
	//	AC_MotorSpeed = (int)acm_speed;	//速度設定をグローバルに
	//}

	//切削処理を起動 //////
	JobId = JID_BCUT;			//ヤゲンカット
	JobCutState = JST_BEGIN;	//開始
	PiSerialPuts(OK); //応答
	fprintf(stdout, "<<Receive [START]>>\n");
}

/// <summary>
/// マテリアルトレース開始
/// </summary>
void piCmd_Material()
{
	//マテリアル測定起動 //////
	JobId = JID_MTRACE;			//マテリアル測定
	JobTraceState = JST_BEGIN;	//開始
	MaterialTraceAuto = true;	//オートで動くフラグON
	TraceAlignment = 0;		//アライメントじゃない 忘れずに
	PiSerialPuts(OK); //応答
	fprintf(stdout, "<<Receive [MATER]>>\n");
}


/// <summary>
/// 厚み測定開始
/// </summary>
void piCmd_Thick()
{
	JobId = JID_THICK;				//厚み測定
	JobThickTrcState = JST_BEGIN;	//開始
	PiSerialPuts(OK); //応答
	fprintf(stdout, "<<Receive [THICK]>>\n");
}

/// <summary>
/// トレースアライメント開始
/// </summary>
void piCmd_AlgnT()
{
	TraceAlignment = 1;
	JobId = JID_TRACE;		//形状トレース
	JobTraceState = JST_BEGIN;	//開始
	PiSerialPuts(OK); //応答
	fprintf(stdout, "<<Receive [ALGNT]>>\n");
}

/// <summary>
/// 砥石アライメント開始
/// </summary>
void piCmd_AlgnW()
{
	char* tok;
	unsigned long  val;

	//引数は砥石番号 1-9
	tok = strtok3(NULL, ",");
	//パラメータなし
	if (tok == NULL) {
		fprintf(stdout, "No parameter!!\n");
		PiSerialPuts(NG); //NG応答
		return;
	}
	//数値変換に失敗したらエラーで終わる（1-9 以外も NG。前は && で効いていなかった 2026-12-10）
	if (GetNum(tok, &val) != true || val < 1 || val > 9){
		fprintf(stdout, "Invalid Parameter!!\n");
		PiSerialPuts(NG); //NG応答
		return;
	}

	if (JobId == JID_NOP) {
		//グローバル砥石番号にセット
		WheelSelect = (int)val - 1; //グローバルに反映(WheelSelectは'0'から'8')
		//自動（STALL）。テストコマンドのマニュアル/確認のフラグが残っていても自動で動かす
		ManualStoneCalib = false;
		StoneCalibCheck = false;
		UiManualCalib = false;
		JobId = JID_STONE_ALIGN;			//アライメント
		JobAlgnState = JST_BEGIN;	//開始
		PiSerialPuts(OK); //応答
		fprintf(stdout, "<<Receive [ALGNW]>>\n");
	}
	else {
		//JOBが動作中…
		PiSerialPuts(NG); //NG応答
	}
}



/// <summary>
/// 砥石マニュアルキャリブレーション開始（UIから。JOGダイヤルを使わない）2026-12-10
/// "ALGNM,n" n=砥石番号 1-9 → キャリブレーション位置へ移動 → "ALGN_READY"
/// </summary>
void piCmd_AlgnM()
{
	char* tok;
	unsigned long  val;

	tok = strtok3(NULL, ",");
	if (tok == NULL || GetNum(tok, &val) != true || val < 1 || val > 9) {
		fprintf(stdout, "Invalid Parameter!!\n");
		PiSerialPuts(NG); //NG応答
		return;
	}
	if (JobId == JID_NOP) {
		WheelSelect = (int)val - 1;	//0-8
		ManualStoneCalib = true;	//マニュアル
		UiManualCalib = true;		//UIから（JOGダイヤルを見ない）
		StoneCalibCheck = false;
		UiCalibReq = 0;
		JobId = JID_STONE_ALIGN;	//アライメント
		JobAlgnState = JST_BEGIN;	//開始
		PiSerialPuts(OK); //応答
		fprintf(stdout, "<<Receive [ALGNM,%d]>>\n", (int)val);
	}
	else {
		PiSerialPuts(NG); //JOBが動作中
	}
}

/// <summary>
/// マニュアルキャリブレーション: X/Zを動かす "ALGNJ,X,-20" (um, 符号付き、1回 ±5000um まで)
/// 動き終わったら "ALGN_POS,dX,dZ"
/// </summary>
void piCmd_AlgnJ()
{
	char* ax;
	char* tok;
	int um;

	ax = strtok3(NULL, ",");
	tok = strtok3(NULL, ",");
	if (!UiManualCalib || JobId != JID_STONE_ALIGN || UiCalibReq != 0 ||
	    ax == NULL || tok == NULL || GetDecimal(tok, &um) != true || um < -5000 || um > 5000 ||
	    (ax[0] != 'X' && ax[0] != 'Z')) {
		fprintf(stdout, "ALGNJ Invalid!!\n");
		PiSerialPuts(NG);
		return;
	}
	UiCalibAxis = (ax[0] == 'X') ? 0 : 1;
	UiCalibUm = um;
	UiCalibReq = 1;
	PiSerialPuts(OK);
	fprintf(stdout, "<<Receive [ALGNJ,%c,%d]>>\n", ax[0], um);
}

/// <summary>
/// マニュアルキャリブレーション: 完了（記録）"ALGNE"
/// </summary>
void piCmd_AlgnE()
{
	if (!UiManualCalib || JobId != JID_STONE_ALIGN) {
		PiSerialPuts(NG);
		return;
	}
	UiCalibReq = 2;
	PiSerialPuts(OK);
	fprintf(stdout, "<<Receive [ALGNE]>>\n");
}

/// <summary>
/// マニュアルキャリブレーション: 取消し（記録しない）"ALGNC"
/// </summary>
void piCmd_AlgnC()
{
	if (!UiManualCalib || JobId != JID_STONE_ALIGN) {
		PiSerialPuts(NG);
		return;
	}
	UiCalibReq = 3;
	PiSerialPuts(OK);
	fprintf(stdout, "<<Receive [ALGNC]>>\n");
}

/// <summary>
/// 加工ここで終わり
/// </summary>
void piCmd_Complete()
{
	ToolPathReadyFlg = Complete;  //これで切削終了動作に入る
	PiSerialPuts(OK); //応答
	fprintf(stdout, "<<Receive [COMPLETE]>>\n");

}

/// <summary>
/// チャック開／閉
/// </summary>
void piCmd_Chk(void)
{
	char* mode;	    // OPEN / CLOSE
	char* asciiData;
	static int totalBinLen;

	mode = strtok3(NULL, ",");

	//第１引数はOPEN/CLOSE
	if (strcmp(mode, "OPEN") == 0) {
		chuck_release();
	}
	else if (strcmp(mode, "CLOSE") == 0) {
		chuck_catch();
	}
	//未定義
	else {
		;
	}
	PiSerialPuts(OK); //応答
}

/// <summary>
/// Valueデータを受信
/// </summary>
/// <param name=""></param>
void piCmd_Vdata(void)
{
	char* tok;	    // ID
	unsigned long id;	//ID
	double	val;

	//第１引数はID
	tok = strtok3(NULL, ",");
	if (tok == NULL || GetNum(tok, &id) <= 0 || id > 300)
	{
		fprintf(stdout, "Parameter ID Error!!\n");
		return;
	}
	//第2引数は値
	tok = strtok3(NULL, ",");
	if (tok == NULL || (tok != NULL && GetDouble(tok, &val) != true)) {
		fprintf(stdout, "Parameter Value Error!!\n");
		return;
	}
	//グローバルにセット
	//SetValueData((int)id, (float)val); これを使うとRPiに送信するのでダメ
	fprintf(stdout, "Receive Value Data: %d, %.2f\n", id, val);
	valueData[id] = (float)val;
	//応答を送信
	PiSerialPuts(OK);
}

/// <summary>
/// 全部のValueデータを受信＆原点復帰する
/// </summary>
/// <param name=""></param>
void piCmd_VdataAll(void)
{
	char* tok;	    // val 文字
	int id = 0;		//ID
	double	val;

	while (1) {
		//ID=0のデータから書かれているはず
		tok = strtok3(NULL, ",");
		//tok = NULLならそこで終わり
		if (tok == NULL) {
			fprintf(stdout, "All Value Parameter Read Complete [%d]\n", id);
			break;
		}
		//数値変換に失敗したらエラーで終わる
		if (GetDouble(tok, &val) != true)
		{
			fprintf(stdout, "Parameter ID=%d Value Error!!\n", id);
			return;
		}
		//グローバルにセット
		valueData[id] = (float)val;
		++id;
	}
	//応答を送信
	PiSerialPuts(OK);

	//全軸リセット
	B_OriginKnown = false;
	X_OriginKnown = false;
	Z_OriginKnown = false;
	T_OriginKnown = false;
	L_OriginKnown = false;
	//b_position = 0; 脱調チェックができなくなるので削除
	//x_position = 0; 脱調チェックができなくなるので削除
	//z_position = 0; 脱調チェックができなくなるので削除
	t_position = -1;
	l_position = -1;
	//原点復帰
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


/// <summary>
/// プロセスを停止
/// </summary>
void piCmd_Stop(void)
{
	StopFlag = true;
	PiSerialPuts(OK);
}

/// <summary>
/// 割込み停止／開始
/// </summary>
void piCmd_Interrupt(void)
{
	if (IntrFlg == false)
	{
		fprintf(stdout, "Interrupt ON\r\n");
		//急に動かすと脱調するので速度最低から始める
		MotortSpeedX = MIN_SPPED_X;//速度最低
		MotortSpeedPheseX = true; //加速フェーズ
		MotortSpeedZ = MIN_SPPED_X;//速度最低
		MotortSpeedPheseZ = true; //加速フェーズ
		MotortSpeedB = MIN_SPPED_X;//速度最低
		MotortSpeedPheseB = true; //加速フェーズ
		IntrFlg = true;	//割込み許可
	}
	else
	{
		fprintf(stdout, "Interrupt OFF\r\n");
		IntrFlg = false;	//割込み停止
	}
	PiSerialPuts(OK);
}
