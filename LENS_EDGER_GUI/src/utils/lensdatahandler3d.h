#ifndef LENSDATAHANDLER_3D_H
#define LENSDATAHANDLER_3D_H

#include <QSettings>
#include <GL/freeglut.h>

#include <QColor>
#include "../global.h"

#define DATA_LEN 1000
#define FRONT_ROUND 720
#define REAR_ROUND 720

#define Z_OFFSET -1		 // -1+12000	//Z座標を反転するためのオフセット / Offset to flip z coordinate
#define SIZE_ADJ 35000.0 // 画面ザイズに合わせるための調整値 // Adjustment value to fit the screen size

#define BEVEL_ANGLE 0.588f // ヤゲンの角度 // bevel angle
#define BEVEL_SLOPE_LEN 710	   // ヤゲンの斜面の長さ(R) / Length of bevel slope

// #define FRAME_CURVE		3.7f	//フレームカーブ近似値 / Frame curve approximation value

#define SAFETY_BEVEL 300

#define SIMULATOR_X_DISP 1
#define SIMULATOR_Z_DISP 0

#define TOOL_RADIUS 8000

#define DATA_3D LensDataHandler3D::instance()

class LensDataHandler3D
{
    static LensDataHandler3D* m_pInstance3D;
    LensDataHandler3D();
public:
    // Functions
    static LensDataHandler3D* instance();

    static void destroyInstance() {
        if (m_pInstance3D) delete m_pInstance3D;
        m_pInstance3D = nullptr;
    }

    void initParameters();

    void setTraceData(const QPair<QVector<double>, QVector<double>>& points, const QVector<int>& frameZs);

    void findSurfaceThickness();

    void generateEdgesOfBevelLens(int frameR[DATA_LEN], int frame_z[DATA_LEN], int zoffset, double bevelAngle);
    void generateFrontCurvesOfBevelLens(int frameR[DATA_LEN], int frontZ[DATA_LEN]);
    void generateRearCurvesOfBevelLens(int frameR[DATA_LEN], int rearZ[DATA_LEN], int thickness);

    void generateEdgesOfFlatLens(int frameR[DATA_LEN], int frame_z[DATA_LEN], int front_z[DATA_LEN], int rear_z[DATA_LEN], int zoffset);
    void generateFrontCurvesOfFlatLens(int frameR[DATA_LEN], int front_z[DATA_LEN]);
    void generateRearCurvesOfFlatLens(int frameR[DATA_LEN], int rear_z[DATA_LEN], int thickness);

    void modifySurfaceData();

    void generateSurfaceVertices(void);
    void generateSurfaceNormalVecs(void);
    void generateEndFaceColors(void);

    void generateFrontCurveVertices(void);
    void generateFrontCurveColors(void);
    void generateFrontCurveNormalVecs(void);

    void generateRearCurveVertices(void);
    void generateRearCurveColors(void);
    void generateRearCurveNormalVecs(void);

    void calcLensHeight(double curve, int dataLen, int *inR, int *outZ, int zeroOffset);
    void rotateFrame(int frameR[], int frame_z[], AXIS_3D axis, double theta);
    void calcRearHeightWithCyl(double rcurve, double cyl, double ax, int dataLen, int inR[DATA_LEN], int outZ[DATA_LEN]);

    void findBevelTopVerticesEx();
    void findBevelTopVertices();

    void modifyLensData();

    void initCurveData(void);

    void setBevelType(QString);
//    void updateBevel(int ratio, int newBevelPos);
    void updateDataL3D(const QPair<QVector<double>, QVector<double>>& points, const QVector<int>& frame_z);
    void updateBevelType(const QString &bevelType);
    void updateSafetyBevelType(const int type, const QString safetyType);

    QPair<QPair<QVector<double>, QVector<double>>, int> getProfileData(int pointIndex);

    // Variables
    // 3D lens parameters
    double material_diameter = 75.0; //20260105

	int centerThickness;
    EndShape endShape;

#if false
    // bool bevelEdgeCurveBased;
    // bool frontEdgeCurveBased;
    // bool rearEdgeCurveBased;
#else
    //厚みは入力されたカーブに従う=false 、 測定された厚みに従う=true
    bool thicknessBasedByManual_R;
    bool thicknessBasedByManual_L;
    bool thicknessBasedByManual;    //互換の為に残す
#endif

    double frontCurve;  //前カーブ
    double rearCurve;   //後ろカーブ
    double bevelCurve;  //ヤゲンカーブ ★現実マイナスにならない前提、マイナスの場合はbevelZ[]をそのままヤゲン位置にする★
    double bevelPos_Top; //(mm)レンズ前頂点からヤゲン頂点までの距離 ☆彡3D描画でヤゲン高さ位置を決定しているのはここ☆彡 ★int から double に変更した★
    double bevelPosEdge; //(mm)レンズ前エッジからヤゲン頂点までの距離 ★int から double に変更した★
    double bevelTiltX, bevelTiltY;
    double bevelAngle;

    int shapeR[DATA_LEN];
    int frontZ[DATA_LEN];   //レンズ前エッジの高さ（レンズ頂点から）
    int rearZ[DATA_LEN];    //レンズ後エッジの高さ（レンズ頂点から）
    int frameZ[DATA_LEN];   //ヤゲンの高さ(ゼロオフセットされている) 最低値=0
    int bevelZ[DATA_LEN];   //調整後のヤゲンの高さ（レンズ頂点から）ツールパス作成で使う

    // Cylindrical for Astigmatism
    double cylDioptre, cylAxis;
    // Spheric
    double sphericDioptre;

    static QColor lensColor, bevelFrontColor, bevelRearColor;

    BevelType bevelType;
	int frontSafetyBevelType;
    int rearSafetyBevelType;
    double grooveWidth;     //溝幅
    double grooveDepth;     //溝深さ
    double bevelCurveRatio; //ashida
  //double curveRatio;
  //int highestPointIndex;
	double distFromFrontToBevel;
    double distFromRearToBevel;

    // Added by Raphael
    double opticalCenterX, opticalCenterY, opticalCenterZ;
    void calculateOpticalCenter();

    int elemRs[DATA_LEN][ELEM_REAR + 1];
    int elemXs[DATA_LEN][ELEM_REAR + 1];
    int elemYs[DATA_LEN][ELEM_REAR + 1];
    int elemZs[DATA_LEN][ELEM_REAR + 1]; // 5:表ヤゲン侵食センサ,6:裏ヤゲン侵食センサ,7:ヤゲンライン用
    double elemAngles[DATA_LEN];
    double minThickness, maxThickness;      //コバの最小値、最大値
    double minThicknessFZ, maxThicknessFZ;  //コバの最小値、最大値時のレンズ頂点から前エッジまでの距離
    int idxMinThickness, idxMaxThickness;   //上記のポイント
    //int EndFaceProfileFrontToBevel;     //新規追加 2D表示のヤゲン位置

    int frontSurfaceCurveXs[DATA_LEN][FRONT_ROUND / 4];
    int frontSurfaceCurveYs[DATA_LEN][FRONT_ROUND / 4];
    int frontSurfaceCurveZs[DATA_LEN][FRONT_ROUND / 4];
    int rearSurfaceCurveXs[DATA_LEN][REAR_ROUND / 4];
    int rearSurfaceCurveYs[DATA_LEN][REAR_ROUND / 4];
    int rearSurfaceCurveZs[DATA_LEN][REAR_ROUND / 4];

    GLfloat surfaceVertices[ELEM_REAR * 3 * 4 * DATA_LEN]; // 頂点
    GLfloat surfaceNormalVecs[ELEM_REAR * 3 * 4 * DATA_LEN]; // 法線
    GLfloat surfaceColors[ELEM_REAR * 3 * 4 * DATA_LEN];  // 色
    GLuint surfaceIndices[ELEM_REAR * 3 * 4 * DATA_LEN];	  // インデックス

	//------------ 各種材質パラメータ/Various material parameters--------------//
	// 光源(環境光､拡散光､鏡面光､位置)/Light sources (ambient, diffuse, specular, positional)
	static GLfloat lightAmb[];
	static GLfloat lightDiff[];
	static GLfloat lightSpec[];
	static GLfloat lightPos[]; // x=1,y=1,z=1 からの平行光源/Parallel light source from

	// 材質(環境光､拡散光､鏡面光､鏡面指数)/Materials (ambient light, diffuse light, specular light, specular exponent)
	static GLfloat goldAmb[];
	static GLfloat goldDiff[];
	static GLfloat goldSpec[];
    static GLfloat goldShin;

    double surfaceTopR[DATA_LEN];
    double surfaceTopZ[DATA_LEN];
    double surfaceTopX[DATA_LEN];
    double surfaceTopY[DATA_LEN];
    int surfaceTopP[DATA_LEN];

    int frontCurveDataCount;
    GLfloat frontCurveVertices[FRONT_ROUND / 4 * 4 * 3 * DATA_LEN]; // 頂点 front vertices
    GLfloat frontCurveNormalVecs[FRONT_ROUND / 4 * 4 * 3 * DATA_LEN]; // 法線 normal vectors
    GLfloat frontCurveColors[FRONT_ROUND / 4 * 4 * 3 * DATA_LEN];	// 色   colors
    GLuint frontCurveIndices[FRONT_ROUND / 4 * 4 * 3 * DATA_LEN];		// インデックス indices

    int rearCurveDataCount;
    GLfloat rearCurveVertices[REAR_ROUND / 4 * 4 * 3 * DATA_LEN]; // 頂点
    GLfloat rearCurveNormalVecs[REAR_ROUND / 4 * 4 * 3 * DATA_LEN]; // 法線
    GLfloat rearCurveColors[REAR_ROUND / 4 * 4 * 3 * DATA_LEN];	// 色
    GLuint rearCurveIndices[REAR_ROUND / 4 * 4 * 3 * DATA_LEN];		// インデックス

};

#endif
