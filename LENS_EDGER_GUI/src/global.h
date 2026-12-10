#ifndef GLOBAL_H
#define GLOBAL_H

// #include <vector>
// #include <string>
// #include <utility>

#include <QVector>
#include <vector>
#include <QString>
#include "mecha/cmif.h"

#define PRODUCTION_MODE

#ifdef PRODUCTION_MODE
#define LCD_DPI 117.51  // 10.1in LCD dispay with 1024x600 resolution
//#define LCD_DPI 100.51  //芦田の場合 ashida
#else
#define LCD_DPI 96
#endif

// Constant definitions
#define DEFAULT_FRAME_TYPE "Bevel-PLA"
#define DEFAULT_OPERATION_TYPE "Auto"
#define DEFAULT_LENS_SIDE Side::Right
#define UNKNOWN_LENS_SIDE Side::None

// Macro definitions
#define STR(a) QString::number(a)
#define STR_N(a, b, c) QString::number(a, b, c)
#define STRF0(a) QString::number(a,'f',0)   //ashida
#define STRF1(a) QString::number(a,'f',1)   //ashida
#define STRF2(a) QString::number(a,'f',2)   //ashida

#define vecMax(a) (*(std::max_element((a.begin()), (a.end()))))
#define vecMaxIndex(a) ((std::max_element(a.begin(), a.end())) - a.begin())
#define vecMin(a) (*(std::min_element((a.begin()), (a.end()))))
#define vecMinIndex(a) ((std::min_element(a.begin(), a.end())) - a.begin())

// Max wait time for mecha actions (mileseconds)
#define MECHA_CHECK_INTERVAL             300
#define MAX_CHUCK_CATCH_TIME            5000
#define MAX_CHUCK_RELEASE_TIME          5000
#define MAX_PAUSE_RESUME_TIME           8000
#define MAX_STOP_TIME                   8000
#define MAX_ALIGN_TIME                  8 * 60 * 1000 // 8 mins
#define MAX_PROCESSING_COMPLETION_TIME  5 * 60 * 60 * 1000 // 5 hours

#define PI  3.141592

// Enumerations

// Indices for elements from front to rear
enum LENS_ELEMENT
{
    ELEM_FRONT = 0,
    ELEM_BEVEL_START,
    ELEM_GROOVE_FRONT_START,
    ELEM_GROOVE_FRONT_CORNER,
    ELEM_GROOVE_REAR_CORNER,
    ELEM_GROOVE_REAR_END,
    ELEM_BEVEL_END,
    ELEM_REAR
};

enum ShowMode
{
    Undefined,
    PreviewMode,
    FrameEditMode,
    ShapeEditMode,  //サイズ調整画面モード
    SectionMode,
    ShapeCompareMode,
    BevelEditMode,
};

enum Side
{
    None = 0,
    Right = 1,
    Left = 2,
    RightAndLeft = 3,
    Up = 4,
    Down = 8,
    Perspective = 16,
};

enum EndShape
{
    BevelShape = 0,
    FlatShape = 1,
};

enum BevelType
{
    Flat = 0,
    VBevel = 1,
    Groove = 2,
};

enum ShowHeightType
{
    ShowFTHeight = 0,
    ShowPDHeight,
    ShowEPHeight
};

enum AXIS_3D
{
    X_AXIS,
    Y_AXIS,
    Z_AXIS,
};

class Global
{
public:
    static bool InitialSequence;
    static int AlignmentStatus;     //0:実行中 1:完了 -1:エラー 2:取消し(マニュアル)
    //砥石マニュアルキャリブレーション（ALGNM）2026-12-10
    static int ManualCalibReady;    //1: "ALGN_READY" を受信（キャリブレーション位置に着いた）
    static int ManualCalibPosSeq;   //"ALGN_POS" を受信するたびに +1
    static double ManualCalibDx;    //開始位置からのX移動量(mm)
    static double ManualCalibDz;    //開始位置からのZ移動量(mm)
    static Side lensSide;
    static bool isFrameCenterMode;
    static ShowHeightType showHeightType;
    static QString operationType;
    static QString frameType;
    static QString materialType;
    static QString softType;
    static QString polishType;
    static QString defaultJobNumber;
    static int refreshCounter;
    static bool doorOpened;
    static bool isTestWithoutMecha;
    static bool MaterialTraceFlg;  //マテリアルトレースデータが存在するか？
    static bool ThicknessTraceFlg;  //厚みデータがあるか？

    static uint16_t ToolPathAryR1[][4];
    static uint16_t ToolPathAryR2[][7];
    static uint16_t ToolPathAryR3[][10];
    static uint16_t ToolPathAryFn[][3];
    static uint16_t ToolPathAryGr[][4];
    //粗N回(RoughMulti): 1周目は ToolPathAryR1 (S,X,Z,T) を使い、2周目以降はここ (X,Z,T × 1001) を1周ずつ送る
    static std::vector<std::vector<uint16_t>> ToolPathAryRN;   //[周回-2][1001*3]
    static int RoughPassSending;    //送信中(送信済み)の周回番号 1..LapCount
    //1周ずつ送る方式（粗・仕上げ平/V・鏡面平/V 共通。ToolPathType=RoughMulti）
    static int LapCount;            //今の砥石の総周回数 N（RPiが決める）
    static bool LapNoShape;         //true: 1周目も X,Z,T だけ ("RL")。仕上げ/鏡面。false: 粗 ("RM")
    //仕上げ平/V・鏡面平/V のN回（FinishMulti）
    static int FinishPassCount;     //N
    static int FinishPassStepUm;    //1周ごとに寄せる量 d(um)。k周目は 形+(N-k)*d


    static mainStatus MainStatus;

    static uint16_t ShapeDataAry[];
    static int SampleData[][4];
   // static int SampleThick[][2];
    static int RoughCutCount;
    static toolPathType ToolPathType;
 // static int FinishCutCount;
    static int WheelSelect;
//    static bool WheelEnable[];
    static int ProcessNumber;
    static ShowMode Show_Mode;
    static QList<QList<int>>  PrcsCaseByCondition;
    static QList<QList<int>> WheelOrderByCase;
    static QList<int> CurrentWheelList;
    static int CurrentWheelIndex;
    static int MaxEdgeThickness;
    // static double SizeAdjustRight;
    // static double SizeAdjustLeft;
    // static double SizeAdjustUp;
    // static double SizeAdjustDown;
    // static double SizeAdjustScale;

};

#endif // GLOBAL_H
