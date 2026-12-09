#ifndef MECHA_ACTION_H
#define MECHA_ACTION_H

#include "../global.h"
#include "../mecha/mecha.h"

void sendOperationType();
void sendPassiveMode();
void sendLensSide();

void sendFrameType();
void sendMaterialType();
void sendSoftType();
void sendPolishType();

void sendFrontSaftyBevelType();
void sendRearSaftyBevelType();

void sendFrameScaleSize(Side side, double size);
void sendFtHeight(Side side);
void sendPdHeight(Side side);
void sendEpHeight(Side side);
void sendPupilDistance(Side side);
void sendFramePointDistance(Side side);

void sendBevelCurveRatio(Side side, double ratio);
void sendBevelPosFromFront(Side side);
void sendBevelPosFromRear(Side side);
void sendBevelCurve(Side side, double curve);
//void sendBevelPosition(Side side, double pos);
//void sendBevelPosition();

void sendGrooveDepth(Side side);
void sendGrooveWidth(Side side);

#endif // MECHA_ACTION_H
