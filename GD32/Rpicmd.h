#pragma once

#define		PI_COM_PORT	com2	//ラズパイ通信ポートを使う場合
//#define	PI_COM_PORT	com3    //テストコマンド通信ポートを使う場合


//ツールパス受信のフラグの意味
typedef enum  {
    NotReady = 0,
    Ready,
    Complete    //切削終了動作に入る
} toolPathReadyFlg;

//変数定義
extern serial_port_t* com2;	//Rpi通信用
extern serial_port_t* com3;	//テストコマンド用
extern toolPathReadyFlg ToolPathReadyFlg; //ツールパスを受信できたかフラグ



//関数プロトタイプ
void PiSerialPuts(const char* dt);
void PiCommandSend(const char* command);
void RpiCommand(void);
void RpiThickDataSend(void);
void RpiMaterialDataSend(void);

void RpiSendValueData(int id, float val);
