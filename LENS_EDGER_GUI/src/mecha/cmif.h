// cmif.h
//

#ifndef	__CMIF_H__
#define	__CMIF_H__

    // enum cmif
    // {
    // 	CMIF_Default,	// 2025/07/18
    // 	CMIF_1,      	// 2025/07/30
    // 	CMIF_Now     	// 2026/01/06
    // };

#define	VersionLength	(16 + 2)
#define TOOL_PATH_ADJ	50000 //Xは一律50mmマイナス

//
//	status
//
    // enum console_status
    // {
    // 	CS_Normal,
    // 	CS_Error_Default,
    // 	CS_Error_LCD,
    // 	CS_Error_LCD_USB,
    // 	CS_Error_EEPROM,
    // 	CS_Error_EEPROM_Data,
    // 	CS_Error_CMIF,
    // 	CS_Error_Mecha,
    // 	CS_Count
    // };

    // enum mecha_status
    // {
    // 	MS_Normal,
    // 	MS_Error_Default,
    // 	MS_Error_BHP,
    // 	MS_Error_XHP,
    // 	MS_Error_ZHP,
    // 	MS_Error_CHP,
    // 	MS_Error_THP,
    // 	MS_Error_LHP,
    // 	MS_Error_Chuck,
    // 	MS_Error_Trace,
    // 	MS_Error_ACmotor,
    // 	MS_Count
    // };

//
//	sequence
//
    // enum process_sequence
    // {
    // 	PSeq_Default,
    // 	PSeq_MaterialTracing,
    // 	PSeq_MaterialTraced,
    // 	PSeq_MaterialConfirm,
    // 	PSeq_ToolPath,
    // 	PSeq_ToolPathCompleted,
    // 	PSeq_Roughing,
    // 	PSeq_RoughingCompleted,
    // 	PSeq_EdgeTracing,
    // 	PSeq_EdgeTraced,
    // 	PSeq_EdgeMonitor,
    // 	PSeq_VPAdjust,
    // 	PSeq_TryCutting,
    // 	PSeq_SpotCutting,
    // 	PSeq_FlatFinishing,
    // 	PSeq_FlatFinishingCompleted,
    // 	PSeq_Beveling,
    // 	PSeq_BevelingCompleted,
    // 	PSeq_FlatPolishing,
    // 	PSeq_FlatPolishingCompleted,
    // 	PSeq_BevelPolishing,
    // 	PSeq_BevelPolishingCompleted,
    // 	PSeq_Grooving,
    // 	PSeq_GroovingCompleted,
    // 	PSeq_SafetyBeveling,
    // 	PSeq_SafetyBevelingCompleted,
    // 	PSeq_ErrorStop,
    // 	PSeq_Complete,
    // 	PSeq_Count
    // };

enum toolPathType
{
    Rough1st,
    Rough2nd,
    Rough3rd,
    Finish1st,
    Finish2nd,
    Polish,
    Grooveing,
    RoughMulti, //粗N回（1周ずつ送る。TPATH,RM / TPATH,RN）★末尾に追加
    FinishMulti //仕上げ平/V・鏡面平/V のN回（TPATH,FN / TPATH,PN 1回だけ送る）★末尾に追加
};

//粗削り回数の上限（設定画面の選択肢の数。プロトコルとメカ側には上限なし）
#define ROUGH_COUNT_MAX 10   //1工程の周回数の上限（Yoshi 2026-12-07: 10回まで）

//
//	parameter
//
	enum select_parameter
	{
		SelectTemp,
        SelectRL,
        SelectMaterial,
        SelectFrame,
        SelectProcMode,
        SelectCurve,
        SelectRepeat,
        SelectPolish,
        SelectBevelRear,
        SelectBevelFront,
        SelectSoftMode,
		SelectParameterCount
	};

	enum value_parameter
	{
		ValueTemp,
        //アライメント
        AlgnXis,	//mm
        AlgnZis,	//mm
        AlgnBis,	//
        AlgnTis,	//トレースアームが直角になるときのL軸Step
        AlgnLis,	//
        AlgnJigRad, //アライメント時の治具の半径 mm
        AlgnJigThic,//アライメント時の治具の厚み mm
        AlgnXmagin, //アライメント開始時、治具端面と刃物端面の空白 mm
        AlgnTrcXp,  //トレースアライメント(ジグ当ててEncR = 150時のXpos)
        AlgnThiZup,	//厚みアライメント上
        AlgnThiZdn,	//厚みアライメント下
        AlgnChuck,  //レンズ厚み0の時のチャック位置
        //仕上ヤゲンの位置(アライメントを反映させる)
        AlignBaseXis,
        AlignBaseZis,
        OriginBis,
        OriginTis,
        OriginLis,
        //初期時の各軸の位置 mm
        StandbyXis,
        StandbyZis,
        StandbyTmp1,
        StandbyTmp2,
        StandbyTmp3,
        //軸の限界(step)
        MaxXis,
        MinXis,
        MaxZis,
        MinZis,
        MaxBis,
        MinBis,
        MaxTis,
        MinTis,
        MaxLis,
        MinLis,
        //モータ電流
        ValXMtIHold,
        ValXMtIRun,
        ValZMtIHold,
        ValZMtIRun,
        ValBMtIHold,
        ValBMtIRun,
        ValTMtIHold,
        ValTMtIRun,
        ValLMtIHold,
        ValLMtIRun,
        Val_ex1,
        Val_ex2,
        Val_ex3,
        //砥石選択
        Wheel1_Select,
        Wheel2_Select,
        Wheel3_Select,
        Wheel4_Select,
        Wheel5_Select,
        Wheel6_Select,
        Wheel7_Select,
        Wheel8_Select,
        Wheel9_Select,
        //砥石の半径(mm)
        Wheel1_Radius,
        Wheel2_Radius,
        Wheel3_Radius,
        Wheel4_Radius,
        Wheel5_Radius,
        Wheel6_Radius,
        Wheel7_Radius,
        Wheel8_Radius,
        Wheel9_Radius,
        //砥石のX方向差分(mm)
        Wheel1_Xoffset,
        Wheel2_Xoffset,
        Wheel3_Xoffset,
        Wheel4_Xoffset,
        Wheel5_Xoffset,
        Wheel6_Xoffset,
        Wheel7_Xoffset,
        Wheel8_Xoffset,
        Wheel9_Xoffset,
        //砥石のZ方向差分(mm)
        Wheel1_Zoffset,
        Wheel2_Zoffset,
        Wheel3_Zoffset,
        Wheel4_Zoffset,
        Wheel5_Zoffset,
        Wheel6_Zoffset,
        Wheel7_Zoffset,
        Wheel8_Zoffset,
        Wheel9_Zoffset,
        //砥石の速度(rpm)
        Wheel1_Speed,
        Wheel2_Speed,
        Wheel3_Speed,
        Wheel4_Speed,
        Wheel5_Speed,
        Wheel6_Speed,
        Wheel7_Speed,
        Wheel8_Speed,
        Wheel9_Speed,
        //寸法系
        SafetyB_SizeS,      //面取り小のサイズ(um)
        SafetyB_SizeL,      //面取り大のサイズ(um)
        Finish_Depth,       //仕上げの切込み量(um)
        Fiinsh2Threshold,   //仕上げを2回にするときのレンズ最大厚み閾値(um)
        ThicMargin,         //厚み測定の余白(um)
        Size_Temp3,
        //#define系
        EnableInverter,
        EnablePump,
        EnableMTrace,
        EnableTTrace,
        SafetyFrontOnly,
        SafetyRearOnly,
        ValueParameterCount
	};

    // enum rl_select
    // {
    // 	RL_Default,0,
    // 	RL_R,
    // 	RL_L,
    // 	RL_Count
    // };

    // enum material_select
    // {
    // 	Material_Glass,
    // 	Material_Plastic,
    // 	Material_Polycarbonate,
    // 	Material_Trivex,
    // 	Material_HiPlastic,
    // 	Material_Count
    // };

    // enum frame_select
    // {
    // 	Frame_Plastic,
    // 	Frame_Metal,
    // 	Frame_Flat,
    // 	Frame_Groove,
    // 	Frame_Count
    // };

    // enum mode_select
    // {
    // 	Mode_Auto,
    // 	Mode_SemiAuto,
    // 	Mode_Manual,
    // 	Mode_Repeat,
    // 	Mode_Count
    // };

    // enum curve_select
    // {
    // 	Curve_Auto,
    // 	Curve_Mode,
    // 	Curve_Ratio,
    // 	Curve_Front,
    // 	Curve_Rear,
    // 	Curve_Count
    // };

    // enum bevel_select
    // {
    // 	Bevel_No,
    // 	Bevel_Small,
    // 	Bevel_Large,
    // 	Bevel_Count
    // };

    // enum framesize_select
    // {
    // 	FrameSize_Display,
    // 	FrameSize_Hide,
    // 	FrameSize_Count
    // };

    // enum saucer_select
    // {
    // 	Saucer_Normal,
    // 	Saucer_Small,
    // 	Saucer_Count
    // };

    // enum dataformat_select
    // {
    // 	DataFormat_Default,
    // 	DataFormat_Decimal,
    // 	DataFormat_Count
    // };

    // enum datadir_select
    // {
    // 	DataDir_Default,
    // 	DataDir_CW,
    // 	DataDir_CCW,
    // 	DataDir_Count
    // };

    // enum tpformat_select
    // {
    // 	TPFormat_Default,
    // 	TPFormat_Rough,
    // 	TPFormat_Count
    // };

    enum grindstone_select
    {
        Grindstone_Default,     	// 0,
        Grindstone_RoughPlastic,	// 1,
        Grindstone_RoughGlass,  	// 2,
        Grindstone_FinishYagen, 	// 3,
        Grindstone_FinishFlat,  	// 4,
        Grindstone_MirrorYagen, 	// 5,
        Grindstone_MirrorFlat,  	// 6,
        Grindstone_Groove,      	// 7,
        Grindstone_MirrorG,     	// 8,
        Grindstone_HighCurve,   	// 9,
        Grindstone_HGroove,     	// 10,
        Grindstone_FinishV07,   	// 11,
        Grindstone_Mirror2Yagen,	// 12,
        Grindstone_Mirror2Flat, 	// 13,
        Grindstone_RoughGlass2, 	// 14,
        Grindstone_SafetyBevel, 	// 15,
        Grindstone_Spacer17000, 	// 16,
        Grindstone_Spacer4000,  	// 17,
        Grindstone_Spacer13000, 	// 18,
        Grindstone_Spacer5485,  	// 19,
        Grindstone_Spacer9315,  	// 20,
        Grindstone_Spacer4P8000,	// 21,
        Grindstone_Count
    };

    // enum pd_input
    // {
    // 	PDinput_Delta,
    // 	PDinput_PD,
    // 	PDinput_FPDPD,
    // 	PDinput_Count
    // };

    // enum dt_input
    // {
    // 	DTinput_Delta,
    // 	DTinput_PDHeight,
    // 	DTinput_FittingHeight,
    // 	DTinput_Count
    // };

    // enum rough_wheel
    // {
    // 	RoughWheel_Glass,
    // 	RoughWheel_Plastic,
    // 	RoughWheel_Count
    // };

//
//	console <-> mecha data
//
    // enum
    // {
    // 	CMD_CLData,
    // 	CMD_SelectParameter,
    // 	CMD_ValueParameter,
    // 	CMD_ShapeDataR,
    // 	CMD_ShapeDataL,
    // 	CMD_MaterialDataR,
    // 	CMD_MaterialDataL,
    // 	CMD_ThicknessFrontR,
    // 	CMD_ThicknessFrontL,
    // 	CMD_ThicknessRearR,
    // 	CMD_ThicknessRearL,
    // 	CMD_ToolPath_B,
    // 	CMD_ToolPath_X,
    // 	CMD_ToolPath_Z,
    // 	CMD_ToolPath_T,
    // 	CMD_Bevel_F_B,
    // 	CMD_Bevel_F_X,
    // 	CMD_Bevel_F_Z,
    // 	CMD_Bevel_F_T,
    // 	CMD_Bevel_R_B,
    // 	CMD_Bevel_R_X,
    // 	CMD_Bevel_R_Z,
    // 	CMD_Bevel_R_T,
    // 	CMD_FullName,
    // 	CMD_FullName_temporary = CMD_FullName - 1,
    // 	CMD_ConsoleVersion,
    // 	CMD_MechaVersion,
    // 	CMD_ConsoleStatus,
    // 	CMD_MechaStatus,
    // 	CMD_MechaRemote,
    // 	CMD_MotorPPS,
    // 	CMD_ChuckStatus,
    // 	CMD_ChuckForce,
    // 	CMD_MinimumSize,
    // 	CMD_Count
    // };

//#define	CMD_Binary	CMD_CLData
#define	ShapeDataMax	4800
#define	ToolPathRound	1600
#define	ToolPathMax	16384
#define	ThickDataLength	1000

    enum MechaOrderId
    {
        Nop,
        Home,
        ChuckOpen,
        ChuckClose,
        ChuckMove,
        ProcessStop,
        InterruptStop,
    };

	enum chuck_status
	{
		Chuck_Normal,
		Chuck_Release,
		Chuck_Catch,
		Chuck_Move,
		Chuck_Tighten,
		Chuck_Error,
		Chuck_Count
	};

    enum tpath_status
    {
        TpathNull,
        TpathProgress,
        TpathComplete,
        TpathError,
        TpathCount
    };

    enum shape_status
    {
        ShapeNull,
        ShapeProgress,
        ShapeComplete,
        ShapeError,
        ShapeCount
    };

    // enum wheelSelect
    // {
    //     Wheel_00,
    //     Wheel_01,
    //     Wheel_02,
    //     Wheel_03,
    //     Wheel_04,
    //     Wheel_05,
    //     Wheel_06
    // };

    // enum wheelSelect
    // {
    //     WheelNull,				//仮想基準	Whee00
    //     WheelMirrorFlat,		//鏡面平		Whee01
    //     WheelMirrorBevel,		//鏡面ヤゲン	Whee02
    //     WheelFinishFlat,		//仕上平		Whee03
    //     WheelFinishBevel,		//仕上ヤゲン	Whee04
    //     WheelRough1,			//粗1		Whee05
    //     WheelRough2,			//粗2		Whee06
    // };


    //メインの状態
    enum mainStatus
    {
        MStatusIdle,
        MStatusMaterial,        //マテリアル測定
        MStatusMaterialWC,      //マテリアル測定
        MStatusRounghStart,     //粗切削開始
        MStatusRounghStartWC,   //粗のTPATH待ち
        MStatusRough1,          //粗削り1回目
        MStatusRough1WC,        //粗削り1回目中
        MStatusRough2,          //粗削り2回目
        MStatusRough2WC,        //粗削り2回目中
        MStatusPreComlete,      //一旦停止
        MStatusPreComleteWC,    //一旦停止待ち
        MStatusThickness,       //厚み測定
        MStatusThicknessWC,     //厚みデータ受信完了待ち
        MStatusFinishStart,     //仕上げ切削開始
        MStatusFinishStartWC,   //仕上げのTPATH待ち
        MStatusWaitAdjust,      //調整
        MStatusWaitAdjustWC,    //調整中
        MStatusFinish,          //仕上切削
        MStatusFinishWC,        //仕上切削中
        // MStatusPolish,       //磨き切削
        // MStatusPolishWC,     //磨き切削中
        // MStatusSafetyLow,    //下面取り
        // MStatusSafetyLowWC,  //下面取り中
        // MStatusSafetyUpp,    //上面取り
        // MStatusSafetyUppWC,  //上面取り中
        MStatusError,
        MStatusEnd,
    };

    //TOOL(砥石)の名前
    enum wheelSelect
    {
        WheelNOP,          // 0 該当砥石なし
        WheelPlaRough,     // 1 Plastic Roughing 粗（プラ）
        WheelGlassRough,   // 2 Glass Roughing   粗（ガラス）
        WheelFinishBevel,  // 3 Finish: V bevel  仕上ヤゲン
        WheelFinishFlat,   // 4 Finish: Flat     仕上平
        WheelPolishBevel,  // 5 Polish: V bevel  鏡面ヤゲン
        WheelPolishFlat,   // 6 Polish: Flat     鏡面平
        WheelGroove,       // 7 Groove           溝
        WheelSafetyLower,  // 8 Safety: Lower    裏面取り
        WheelSafetyUpper,  // 9 Safety: Upper    表面取り
    };

    enum lensSelect
    {
        lensNOP,
        lensGL,
        lensPL_HI,
        lensPC_TR,
    };

    enum FlameSelect
    {
        FlameBevel,
        FlameFlat,
        FlameGroove
    };

    enum polishSelect
    {
        polishAny,  //どっちでもよい
        polishOff,
        polishOn
    };

    enum safetySelect
    {
        safetyAny,  //どっちでもよい
        safetyOff,
        safetyOn
    };

    enum pumpOperation
    {
        pumpOff,
        pumpOn,
        pumpFin //最後の回だけ水を流す
    };

    // enum shave_command
    // {
    // 	ShaveCommand_Default,
    // 	ShaveCommand_ToolPath,
    // 	ShaveCommand_Rough,
    // 	ShaveCommand_Finish,
    // 	ShaveCommand_Full,
    // 	ShaveCommand_Spot,
    // 	ShaveCommand_Test,
    // 	ShaveCommand_Trace,
    // 	ShaveCommand_TryCut,
    // 	ShaveCommand_Monitor,
    // 	ShaveCommand_CurvePosition,
    // 	ShaveCommand_SizeEnough,
    // 	ShaveCommand_Confirm,
    // 	ShaveCommand_Allow,
    // 	ShaveCommand_Break,
    // 	ShaveCommand_Error,
    // 	ShaveCommand_Count
    // };

    // enum shave_error
    // {
    // 	ShaveError_Normal,
    // 	ShaveError_Default = ShaveCommand_Count,
    // 	ShaveError_Command,
    // 	ShaveError_Parameter,
    // 	ShaveError_Pattern,
    // 	ShaveError_PDDT,
    // 	ShaveError_Size,
    // 	ShaveError_Inadequate,
    // 	ShaveError_Busy,
    // 	ShaveError_Chuck,
    // 	ShaveError_Mecha,
    // 	ShaveError_Trace,
    // 	ShaveError_ACmotor,
    // 	ShaveError_Volume,
    // 	ShaveError_Count
    // };

    // enum shave_suspend
    // {
    // 	ShaveSuspend_Default,
    // 	ShaveSuspend_Stop,
    // 	ShaveSuspend_Free,
    // 	ShaveSuspend_Toggle,
    // 	ShaveSuspend_JogNormal,
    // 	ShaveSuspend_JogIgnore,
    // 	ShaveSuspend_Count
    // };

    // enum monitor_action
    // {
    // 	Monitor_Default,
    // 	Monitor_Suspend,
    // 	Monitor_Pass,
    // 	Monitor_Finish,
    // 	Monitor_Temp,
    // 	Monitor_Standby,
    // 	Monitor_Rest,
    // 	Monitor_Count
    // };

    // enum toolpath_format
    // {
    // 	ToolPath_Default,
    // 	ToolPath_Rough,
    // 	ToolPath_BevelFront,
    // 	ToolPath_BevelRear,
    // 	ToolPath_Count
    // };

    // enum trace_status
    // {
    // 	TraceStatus_Normal,
    // 	TraceStatus_Break,
    // 	TraceStatus_Error,
    // 	TraceStatus_Busy,
    // 	TraceStatus_Chuck,
    // 	TraceStatus_Count
    // };

    // enum alignment_status
    // {
    // 	AlignmentStatus_Normal,
    // 	AlignmentStatus_Break,
    // 	AlignmentStatus_Error,
    // 	AlignmentStatus_Busy,
    // 	AlignmentStatus_Chuck,
    // 	AlignmentStatus_Count
    // };

    // enum wheel_select
    // {
    // 	Wheel_Default,

    // 	Wheel_min,
    // 	Wheel_min_temporary = Wheel_min - 1,

    // 	Wheel_1,
    // 	Wheel_2,
    // 	Wheel_3,
    // 	Wheel_4,
    // 	Wheel_5,
    // 	Wheel_6,
    // 	Wheel_7,
    // 	Wheel_8,
    // 	Wheel_9,
    // 	Wheel_10,

    // 	Wheel_max_temporary,
    // 	Wheel_max = Wheel_max_temporary - 1,

    // 	Wheel_Count
    // };

    // enum motor_switch
    // {
    // 	motor_Stop,
    // 	motor_Forward,
    // 	motor_Backward,
    // 	motor_Keep,
    // 	motor_Count
    // };

    // enum acmotor_switch
    // {
    // 	acmotor_Stop,
    // 	acmotor_Low,
    // 	acmotor_Middle,
    // 	acmotor_High,
    // 	acmotor_Max,
    // 	acmotor_Count
    // };

#endif

