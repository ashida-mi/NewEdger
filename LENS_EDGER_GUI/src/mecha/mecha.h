// mecha.h

#ifndef	__MECHA_H__
#define	__MECHA_H__

#include <QApplication>
#include <QDateTime>

#include "cmif.h"
//#include "parameter.h"
//#include "cm_com.h"

#define	ShapeDataSize	1000

extern char serial_number[];
extern char console_version[];
extern char mecha_version[];

extern enum chuck_status chuckStatus;
extern enum tpath_status TpassStatus;
extern enum shape_status ShapeStatus;

extern int thickness_data_rf_height[];
extern int thickness_data_rr_height[];
extern int thickness_data_lf_height[];
extern int thickness_data_lr_height[];
extern int ShapeDataFromMecha[];

extern int material_data[];

void SetValueData(int id, float value);
float ReadValueData(int id);
void SendValueDataAllAndHome(void);

//新通信仕様
void commandSend(QString str);
void CommandAnalysis(QString str);
void McuComunication(void);
void ToolPathDataSend(QByteArray base64);
//void ShapeDataSend(); 削除
void AckSend(void);
void MechaOrder(enum MechaOrderId);
void MechaStart(QString start);

extern bool AckSendRequest;
extern bool IsAck;

#endif
