#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <QMessageBox>
#include "utils.h"
#include "lensdatahandler3d.h"
#include "mecha_action.h"
#include "../mecha/mecha.h" //ashida
#include "utoolpath.h"

#include <QDebug>

void affine3d(double inp[3], double outp[3], AXIS_3D axis, double theta);
int calculateNormal(float p1[3], float p2[3], float p3[3], float n[3]);
void CalcCurve(int xdata_cc[],int ydata_cc[],int zdata_cc[],int *xg,int *yg,int *zg,int *r);

GLfloat LensDataHandler3D::lightAmb[] = {0.f, 0.f, 0.f, 1.f};
GLfloat LensDataHandler3D::lightDiff[] = {1.f, 1.f, 1.f, 1.f};
GLfloat LensDataHandler3D::lightSpec[] = {1.f, 1.f, 1.f, 1.f};
GLfloat LensDataHandler3D::lightPos[] = {1.f, 1.f, 1.f, 0.f}; // x=1,y=1,z=1 からの平行光源/Parallel light source from

// 材質(環境光､拡散光､鏡面光､鏡面指数)/Materials (ambient light, diffuse light, specular light, specular exponent)
GLfloat LensDataHandler3D::goldAmb[] = {0.24725f, 0.1995f, 0.0745f, 1.f};
GLfloat LensDataHandler3D::goldDiff[] = {0.75164f, 0.60648f, 0.22648f, 1.f};
GLfloat LensDataHandler3D::goldSpec[] = {0.628281f, 0.555802f, 0.366065f, 1.f};
GLfloat LensDataHandler3D::goldShin = 51.2f;

QColor LensDataHandler3D::lensColor = QColor(108, 179, 235);
QColor LensDataHandler3D::bevelFrontColor = QColor(255, 165, 0);
QColor LensDataHandler3D::bevelRearColor = QColor(255, 0, 0);

LensDataHandler3D *LensDataHandler3D::m_pInstance3D = nullptr;
LensDataHandler3D *LensDataHandler3D::instance() {
    if(m_pInstance3D == nullptr) {
        m_pInstance3D = new LensDataHandler3D();
    }
    return m_pInstance3D;
}

///
/// \brief 最初に１回呼ばれるだけ
///
LensDataHandler3D::LensDataHandler3D() {
    initParameters();

    endShape = EndShape::BevelShape;

    thicknessBasedByManual_R = false; //初期値は厚みは入力されたカーブに従う=false
    thicknessBasedByManual_L = false; //初期値は厚みは入力されたカーブに従う=false
    thicknessBasedByManual = false; //互換のため

    bevelCurveRatio = 0.5;
    bevelCurve = 0.0;
    bevelPos_Top = 1.0;  //レンズ前頂点からの距離
    bevelPosEdge = 1.0;  //レンズ前エッジからの距離
    bevelType = BevelType::VBevel;
    //下記は意味がないので削除した 20260226
    //bevelCurve = qRound((frontCurve * bevelCurveRatio + fabs(rearCurve * (1 - bevelCurveRatio))) * 10.0) / 10.0;
    bevelTiltX = bevelTiltY = 0.0;
    bevelAngle = 0.0;
    cylDioptre = 0.0;
    cylAxis = 0.0;
    //highestPointIndex = 0;
    //レンズ、フレームデータをゼロクリア
    memset(shapeR, 0, sizeof(shapeR));
    memset(frameZ, 0, sizeof(frameZ));
    memset(frontZ, 0, sizeof(frontZ));
    memset(rearZ, 0, sizeof(rearZ));
}

void LensDataHandler3D::initParameters()
{
    //bevelCurveRatio = 0.5; 20260729 削除 //value_initial[Global::lensSide == Side::Right ? ValueR_Ratio : ValueL_Ratio] / 100; // 50/100=0.5
    //bevelPos_Top = 1.0; 20260729 削除 //value_initial[Global::lensSide == Side::Right ? ValueR_Position : ValueL_Position]; // Right: 1.0, Left: 0

    frontSafetyBevelType = 0; //select_initial[SelectBevelFront]; // 0 : flat
    rearSafetyBevelType = 0; //select_initial[SelectBevelRear]; // 0 : flat
    grooveDepth = 500; //value_initial[Global::lensSide == Side::Right ? ValueR_GrooveDepth : ValueL_GrooveDepth] * 1000; // 0.5 * 1000 = 500;
    grooveWidth = 600; //value_initial[Global::lensSide == Side::Right ? ValueR_GrooveWidth : ValueL_GrooveWidth] * 1000; // 0.6 * 1000 = 600;
}

///
/// \brief  SettingWidget::updateLensData()
///         LensEditor3D::show4Projection()
///         LensEditor3D::showPerspective() から呼ばれる
/// \param points
/// \param frame_z
///
void LensDataHandler3D::updateDataL3D(const QPair<QVector<double>, QVector<double>>& points, const QVector<int>& frame_z)
{
    qDebug() << "updateDataL3D()";
#if false //削除してみた 20260730
    //initCurveData(); //データの初期化だけ
    //// modifyLensData()を動かすためのカウンタ（これがないとデータに変化がないので3Dの書き換えが行われない）
    //++Global::refreshCounter;
#endif
    //下記の関数は ここと、extractPolarData() でしか使っていない
    setTraceData(points, frame_z);
    modifyLensData();
}

void LensDataHandler3D::updateBevelType(const QString &bevelType)
{
    qDebug() << "LensDataHandler3D::updateBevelType()";

#if false //削除してみた 20260730
    //initCurveData(); //データの初期化だけ
#endif
    setBevelType(bevelType); //フレームがプラかメタルか
    modifyLensData();
}

///
/// \brief 面取りを変更したらここへ来る
/// \param type         1=前エッジ、2=後ろエッジ
/// \param safetyType   0=しない、1=中、2=大
///
void LensDataHandler3D::updateSafetyBevelType(const int type, const QString safetyType)
{
    if (type == 1) {
        // 前エッジ面取りの大きさ
        frontSafetyBevelType = safetyType.toInt();
    } else if (type == 2) {
        // 後ろエッジ面取りの大きさ
        rearSafetyBevelType = safetyType.toInt();
    }
    modifyLensData();
}

void LensDataHandler3D::calculateOpticalCenter()
{
    double sumX = 0.0, sumY = 0.0, sumZ = 0.0;
    int count = 0;
    for (int i = 0; i < DATA_LEN; ++i) {
        //double theta = 2.0 * M_PI * i / DATA_LEN;
        sumX += shapeR[i] * toolPath::mySin(i);
        sumY += shapeR[i] * toolPath::myCos(i);
        sumZ += frameZ[i];
        count++;
    }
    if (count == 0) {
        opticalCenterX = opticalCenterY = opticalCenterZ = 0.0;
        return;
    }
    opticalCenterX = sumX / count;
    opticalCenterY = sumY / count;
    opticalCenterZ = (sumZ / count + centerThickness / 2.0);
}

///
/// \brief 3D描画データの初期化
///
void LensDataHandler3D::initCurveData(void)
{
    // Front surface curve
    memset(frontCurveVertices, 0, sizeof(frontCurveVertices));
    memset(frontCurveNormalVecs, 0, sizeof(frontCurveNormalVecs));
    memset(frontCurveColors, 0, sizeof(frontCurveColors));
    memset(frontCurveIndices, 0, sizeof(frontCurveIndices));
    // Rear surface curve
    memset(rearCurveVertices, 0, sizeof(rearCurveVertices));
    memset(rearCurveNormalVecs, 0, sizeof(rearCurveNormalVecs));
    memset(rearCurveColors, 0, sizeof(rearCurveColors));
    memset(rearCurveIndices, 0, sizeof(rearCurveIndices));
}

///
/// \brief ヤゲン端面データ作成
/// \param frameR   レンズ形状
/// \param frame_z  ヤゲンの高さ（ゼロオフセット）いちばん低い場所=0
/// \param zoffset  frame_zを底上げする距離（＝中心部の厚み）
/// \param angle    角度
///
void LensDataHandler3D::generateEdgesOfBevelLens(int frameR[DATA_LEN], int frame_z[DATA_LEN], int zoffset, double angle)
{
    for (int i = 0; i < DATA_LEN; ++i) {
        // ヤゲン角度を選択
        double theta;
        if (angle == 0) { // 0カーブ
            theta = 0.0;
        } else {
            // 指定カーブ値の仮想半径を求める
            double lensR = 1.0f / angle * 523000.0f;
            theta = asin(frameR[i] / lensR);
        }
        elemAngles[i] = theta; // ヤゲン角度を保存しておく / Save surface's angle

        if (bevelType == VBevel) { // V-bevel
            int x = elemRs[i][ELEM_GROOVE_FRONT_CORNER] = elemRs[i][ELEM_GROOVE_REAR_CORNER] = frameR[i];
            int y = elemZs[i][ELEM_GROOVE_FRONT_CORNER] = elemZs[i][ELEM_GROOVE_REAR_CORNER] = frame_z[i] + zoffset;

            int xd = elemRs[i][ELEM_GROOVE_FRONT_START] = x - BEVEL_SLOPE_LEN * sin(BEVEL_ANGLE + theta);
            int yd = elemZs[i][ELEM_GROOVE_FRONT_START] = y + BEVEL_SLOPE_LEN * cos(BEVEL_ANGLE + theta);

            elemRs[i][ELEM_FRONT] = xd - rearSafetyBevelType * cos(M_PI_4) * SAFETY_BEVEL;
            elemZs[i][ELEM_FRONT] = rearZ[i];

            elemRs[i][ELEM_BEVEL_START] = xd;
            elemZs[i][ELEM_BEVEL_START] = elemZs[i][ELEM_FRONT] - rearSafetyBevelType * cos(M_PI_4) * SAFETY_BEVEL;

            elemRs[i][ELEM_GROOVE_REAR_END] = xd;
            elemZs[i][ELEM_GROOVE_REAR_END] = y - BEVEL_SLOPE_LEN * cos(BEVEL_ANGLE + theta);

            elemRs[i][ELEM_REAR] = xd - frontSafetyBevelType * cos(M_PI_4) * SAFETY_BEVEL;
            elemZs[i][ELEM_REAR] = frontZ[i];

            elemRs[i][ELEM_BEVEL_END] = xd;
            elemZs[i][ELEM_BEVEL_END] = elemZs[i][ELEM_REAR] + frontSafetyBevelType * cos(M_PI_4) * SAFETY_BEVEL;
        } else { // groove
            int x = elemRs[i][ELEM_GROOVE_FRONT_CORNER] = elemRs[i][ELEM_GROOVE_REAR_CORNER] = frameR[i] - grooveDepth;
            int y = elemZs[i][ELEM_GROOVE_REAR_CORNER] = frame_z[i] + zoffset; //ashida
            int yd = elemZs[i][ELEM_GROOVE_FRONT_CORNER] = y + grooveWidth;

            int xdd = elemRs[i][ELEM_GROOVE_FRONT_START] = frameR[i];
            int ydd = elemZs[i][ELEM_GROOVE_FRONT_START] = yd;

            elemRs[i][ELEM_BEVEL_START] = xdd;
            ydd = elemZs[i][ELEM_BEVEL_START] = rearZ[i] - rearSafetyBevelType * cos(M_PI_4) * SAFETY_BEVEL;

            elemRs[i][ELEM_FRONT] = xdd - rearSafetyBevelType * cos(M_PI_4) * SAFETY_BEVEL;
            elemZs[i][ELEM_FRONT] = rearZ[i];

            elemRs[i][ELEM_GROOVE_REAR_END] = frameR[i];
            elemZs[i][ELEM_GROOVE_REAR_END] = elemZs[i][ELEM_GROOVE_REAR_CORNER];

            elemRs[i][ELEM_BEVEL_END] = frameR[i];
            elemZs[i][ELEM_BEVEL_END] = frontZ[i] + frontSafetyBevelType * cos(M_PI_4) * SAFETY_BEVEL;

            elemRs[i][ELEM_REAR] = frameR[i] - frontSafetyBevelType * cos(M_PI_4) * SAFETY_BEVEL;
            elemZs[i][ELEM_REAR] = frontZ[i];
        }
    }
    // Rからx, y　生成 / Generate x/y from R
    for (int n = ELEM_FRONT; n <= ELEM_REAR; ++n) {
        for (int i = 0; i < DATA_LEN; i++) {
            //double theta = 2.0 * M_PI * (double)i / DATA_LEN;
            elemXs[i][n] = ((double)elemRs[i][n] * toolPath::mySin(i));
            elemYs[i][n] = ((double)elemRs[i][n] * toolPath::myCos(i));
        }
    }
}

// <summary>
// 平レンズ端面データ作成
// </summary>
// <param name="frameR"></param>
// <param name="frame_z">未使用</param>
// <param name="frontZ"></param>
// <param name="rearZ"></param>
// <param name="zoffset"></param>
void LensDataHandler3D::generateEdgesOfFlatLens(int frameR[DATA_LEN], int frame_z[DATA_LEN], int frontZ[DATA_LEN], int rearZ[DATA_LEN], int zoffset)
{
    for (int i = 0; i < DATA_LEN; ++i)  {
        elemRs[i][ELEM_BEVEL_START] = frameR[i];
        elemZs[i][ELEM_BEVEL_START] = rearZ[i] - rearSafetyBevelType * cos(M_PI_4) * SAFETY_BEVEL;

        elemRs[i][ELEM_FRONT] = frameR[i] - rearSafetyBevelType * sin(M_PI_4) * SAFETY_BEVEL;
        elemZs[i][ELEM_FRONT] = rearZ[i];

        for (int j = ELEM_GROOVE_FRONT_START; j <= ELEM_GROOVE_REAR_END; j++) {
            elemRs[i][j] = frameR[i];
            elemZs[i][j] = (rearZ[i] + frontZ[i]) / 2;
        }

        elemRs[i][ELEM_REAR] = frameR[i] - frontSafetyBevelType * sin(M_PI_4) * SAFETY_BEVEL;
        elemZs[i][ELEM_REAR] = frontZ[i];

        elemRs[i][ELEM_BEVEL_END] = frameR[i];
        elemZs[i][ELEM_BEVEL_END] = frontZ[i] + frontSafetyBevelType * cos(M_PI_4) * SAFETY_BEVEL;
    }
    //	Rからx, y生成 / Generte x/y from R
    for (int n = 0; n <= ELEM_REAR; ++n) {
        for (int i = 0; i < DATA_LEN; i++) {
            //double theta = 2.0 * M_PI * (double)i / DATA_LEN;
            elemXs[i][n] = (int)((double)elemRs[i][n] * toolPath::mySin(i));
            elemYs[i][n] = (int)((double)elemRs[i][n] * toolPath::myCos(i));
        }
    }
}

//
// 端面の色データ　4面☓4頂点☓3要素☓48面 / Color data of surfaces
//
void LensDataHandler3D::generateEndFaceColors(void)
{
    int NUM_FACES = ELEM_REAR - ELEM_FRONT;
    // 1周48
    for (int i = 0; i < DATA_LEN; i++) {
        // 4面
        for (int m = ELEM_FRONT; m < ELEM_REAR; ++m) {
            // 4頂点
            for (int t = 0; t < 4; ++t) {
                // RGB の3要素
                surfaceColors[(((i * NUM_FACES) + (m - ELEM_FRONT)) * 4 + t) * 3] = lensColor.red() / 255.0;
                surfaceColors[(((i * NUM_FACES) + (m - ELEM_FRONT)) * 4 + t) * 3 + 1] = lensColor.green() / 255.0;
                surfaceColors[(((i * NUM_FACES) + (m - ELEM_FRONT)) * 4 + t) * 3 + 2] = lensColor.blue() / 255.0;
            }
        }

        for (int m = ELEM_GROOVE_FRONT_START; m < ELEM_GROOVE_REAR_CORNER; m++) {
            for (int t = 0; t < 4; ++t) {
                // RGB の3要素
                surfaceColors[(((i * NUM_FACES) + (m - ELEM_FRONT)) * 4 + t) * 3] = bevelFrontColor.red() / 255.0;
                surfaceColors[(((i * NUM_FACES) + (m - ELEM_FRONT)) * 4 + t) * 3 + 1] = bevelFrontColor.green() / 255.0;
                surfaceColors[(((i * NUM_FACES) + (m - ELEM_FRONT)) * 4 + t) * 3 + 2] = bevelFrontColor.blue() / 255.0;
            }
        }

        for (int m = ELEM_GROOVE_REAR_CORNER; m < ELEM_GROOVE_REAR_END; m++) {
            for (int t = 0; t < 4; ++t) {
                // RGB の3要素
                surfaceColors[(((i * NUM_FACES) + (m - ELEM_FRONT)) * 4 + t) * 3] = bevelRearColor.red() / 255.0;
                surfaceColors[(((i * NUM_FACES) + (m - ELEM_FRONT)) * 4 + t) * 3 + 1] = bevelRearColor.green() / 255.0;
                surfaceColors[(((i * NUM_FACES) + (m - ELEM_FRONT)) * 4 + t) * 3 + 2] = bevelRearColor.blue() / 255.0;
            }
        }
    }
}

//
// 端面の頂点位置データ　4角形☓3要素☓4面☓ 1周96
//
void LensDataHandler3D::generateSurfaceVertices(void)
{
    for (int i = 0; i < ELEM_REAR * 3 * 4 * DATA_LEN; ++i) {
        surfaceIndices[i] = i;
    }

    int p = 0;
    // 1周
    for (int i = 0; i < DATA_LEN; ++i) {
        // 4面
        for (int m = ELEM_FRONT; m < ELEM_REAR; ++m) {
            // 角の頂点
            int ii = (i + 1 == DATA_LEN) ? 0 : i + 1;
            // (1)手前
            surfaceVertices[p++] = (float)(elemXs[i][m + 1]) / SIZE_ADJ;
            surfaceVertices[p++] = (float)(elemYs[i][m + 1]) / SIZE_ADJ;
            surfaceVertices[p++] = (float)(elemZs[i][m + 1] * Z_OFFSET) / SIZE_ADJ;
            // (2)手前の隣
            surfaceVertices[p++] = (float)(elemXs[ii][m + 1]) / SIZE_ADJ;
            surfaceVertices[p++] = (float)(elemYs[ii][m + 1]) / SIZE_ADJ;
            surfaceVertices[p++] = (float)(elemZs[ii][m + 1] * Z_OFFSET) / SIZE_ADJ;
            // (3)奥の隣
            surfaceVertices[p++] = (float)(elemXs[ii][m]) / SIZE_ADJ;
            surfaceVertices[p++] = (float)(elemYs[ii][m]) / SIZE_ADJ;
            surfaceVertices[p++] = (float)(elemZs[ii][m] * Z_OFFSET) / SIZE_ADJ;
            // (4)奥
            surfaceVertices[p++] = (float)(elemXs[i][m]) / SIZE_ADJ;
            surfaceVertices[p++] = (float)(elemYs[i][m]) / SIZE_ADJ;
            surfaceVertices[p++] = (float)(elemZs[i][m] * Z_OFFSET) / SIZE_ADJ;
        }
    }
    findBevelTopVerticesEx(); // ヤゲン頂点データ作成
}

//
// 端面の法線データ　10角形☓3要素☓48面
//
void LensDataHandler3D::generateSurfaceNormalVecs(void)
{
    float p1[3], p2[3], p3[3], p4[3], norVec[3];
    size_t dataSize = ELEM_REAR * DATA_LEN;
    std::vector<float> normXs(dataSize), normYs(dataSize), normZs(dataSize);

    int p = 0, h = 0;
    // 1周
    for (int i = 0; i < DATA_LEN; ++i) {
        for (int m = ELEM_FRONT; m < ELEM_REAR; ++m) {
            p1[0] = surfaceVertices[p++]; // X
            p1[1] = surfaceVertices[p++]; // Y
            p1[2] = surfaceVertices[p++]; // Z
            // printf("%6.3f,%6.3f,%6.3f\n",p1[0],p1[1],p1[2]);
            p2[0] = surfaceVertices[p++]; // X
            p2[1] = surfaceVertices[p++]; // Y
            p2[2] = surfaceVertices[p++]; // Z
            // printf("%6.3f,%6.3f,%6.3f\n",p2[0],p2[1],p2[2]);
            p3[0] = surfaceVertices[p++]; // X
            p3[1] = surfaceVertices[p++]; // Y
            p3[2] = surfaceVertices[p++]; // Z
            // printf("%6.3f,%6.3f,%6.3f\n",p3[0],p3[1],p3[2]);
            p4[0] = surfaceVertices[p++]; // X
            p4[1] = surfaceVertices[p++]; // Y
            p4[2] = surfaceVertices[p++]; // Z
            // printf("%6.3f,%6.3f,%6.3f\n",p4[0],p4[1],p4[2]);
#if 1 // これを消して、端面のGL_COLOR_ARRAYを有効にしたら、端面に色がつく 20240508
            if (calculateNormal(p1, p2, p3, norVec) == 0) {
                if (m == 0) {
                    // printf("tanmen法線計算エラー、ヤゲンが後面にはみ出した。 i=%d,m=%d\n", i, m);
                } else if (m == 3) {
                    // printf("tanmen 法線計算エラー、ヤゲンが前面にはみ出した。 i=%d,m=%d\n", i, m);
                } else {
                    // printf("tanmen 法線計算エラー、想定外 i=%d,m=%d\n", i, m);
                }
            }
#endif
            normXs[h] = norVec[0];
            normYs[h] = norVec[1];
            normZs[h] = norVec[2];
            ++h;
        }
    }
    // 法線データに反映
    p = 0; h = 0;
    for (int i = 0; i < DATA_LEN; ++i) {
        // 4面
        for (int m = ELEM_FRONT; m < ELEM_REAR; ++m) {
            // 頂点は4個
            for (int t = 0; t < 4; ++t) {
                surfaceNormalVecs[p++] = normXs[h];
                surfaceNormalVecs[p++] = normYs[h];
                surfaceNormalVecs[p++] = normZs[h];
            }
            ++h;
        }
    }
}

//
// ヤゲンレンズ前面の稜線データ作成 / Generate curves on bevel lens's front surface
//
void LensDataHandler3D::generateFrontCurvesOfBevelLens(int frameR[DATA_LEN], int frontZ[DATA_LEN])
{
    for (int i = 0; i < DATA_LEN; ++i) {
        for (int j = 0; j < FRONT_ROUND / 4; ++j) {
            frontSurfaceCurveZs[i][j] = -999;
        }
    }

    char lens = 0;
#if false
    if (frontZ[0] == 0)
        lens = 0;
    else if (frontZ[0] > 0)
        lens = 'p';
    else
        lens = 'm';
#else   //20261030
    if(frontCurve > 0.0)
        lens = 'p';
    else if(frontCurve < 0.0)
        lens = 'm';
    else
        lens = 0;
#endif
    double rdata, ddata;
    for (int i = 0; i < DATA_LEN; ++i) {
        if (lens == 'p'){
            if(frontZ[i] <= 0) frontZ[i] = 1; //ゼロ割り算対策 20260729
            rdata = (frameR[i] * frameR[i] / frontZ[i] + frontZ[i]) / 2;
        }
        else if (lens == 'm'){
            if(frontZ[i] >= 0) frontZ[i] = -1; //ゼロ割り算対策 20260729
            rdata = (frameR[i] * frameR[i] / -frontZ[i] - frontZ[i]) / 2;
        }
        else {// flat
            rdata = 9999999;
        }
        for (int j = 0; j < FRONT_ROUND / 4; ++j) {
           //double theta1 = 2.0 * M_PI * (double)j / FRONT_ROUND;
            double xdata = rdata * toolPath::mySin(j);
            if (lens != 'm')
                ddata = rdata - (rdata * toolPath::myCos(j));
            else
                ddata = -(rdata - (rdata * toolPath::myCos(j)));

            if ((int)xdata >= elemRs[i][ELEM_REAR]) {
                double thetaX = asin((double)elemRs[i][ELEM_REAR] / rdata);
                xdata = elemRs[i][ELEM_REAR];
                if (lens != 'm')
                    ddata = rdata - (rdata * cos(thetaX));
                else
                    ddata = -(rdata - (rdata * cos(thetaX)));
                //double theta = 2.0 * M_PI * (double)i / DATA_LEN;
                frontSurfaceCurveXs[i][j] = (int)(xdata * toolPath::mySin(i));
                frontSurfaceCurveYs[i][j] = (int)(xdata * toolPath::myCos(i));
                frontSurfaceCurveZs[i][j] = (int)ddata;

                elemZs[i][ELEM_REAR] = frontSurfaceCurveZs[i][j];
                elemXs[i][ELEM_REAR] = frontSurfaceCurveXs[i][j];
                elemYs[i][ELEM_REAR] = frontSurfaceCurveYs[i][j];
                break;
            } else {
                //double theta = 2.0 * M_PI * (double)i / DATA_LEN;
                frontSurfaceCurveXs[i][j] = (int)(xdata * toolPath::mySin(i));
                frontSurfaceCurveYs[i][j] = (int)(xdata * toolPath::myCos(i));
                frontSurfaceCurveZs[i][j] = (int)ddata;
            }
        }
    }
}

// <summary>
// ヤゲンレンズ後面の稜線データ作成 / Generate curves on bevel lens's rear surface
// </summary>
// <param name="frameR">ShapeR</param>
// <param name="rearZ">後エッジ高さ</param>
// <param name="thickness">中心厚み</param>
void LensDataHandler3D::generateRearCurvesOfBevelLens(int frameR[DATA_LEN], int rearZ[DATA_LEN], int thickness)
{
    char lens = 0;
    double r, y;

    //初期化しとく
    for (int i = 0; i < DATA_LEN; ++i) {
        for (int j = 0; j < REAR_ROUND / 4; ++j) {
            rearSurfaceCurveZs[i][j] = -999;
        }
    }

    // 1周の処理
    for (int i = 0; i < DATA_LEN; ++i) {
        // 0割り算対策
#if false
        if (rearZ[i] == thickness) {
            lens = 0;
            r = 9999999; // 擬似的にめちゃでかい半径
        } else if (rearZ[i] > thickness) {
            lens = 'p';
            r = ((frameR[i] * frameR[i]) + ((rearZ[i] - thickness) * (rearZ[i] - thickness))) / (2.0 * (rearZ[i] - thickness));
        } else {// if (rearZ[i] < thickness)
            lens = 'm';
            r = ((frameR[i] * frameR[i]) + ((-rearZ[i] + thickness) * (-rearZ[i] + thickness))) / (2.0 * (-rearZ[i] + thickness));
        }
#else   //20261030
        //プラスマイナス判定
        if(rearCurve > 0.0){
            lens = 'p';
            if(rearZ[i] <= 0) rearZ[i] = 1; //ゼロ割り算対策 20261102
            r = ((frameR[i] * frameR[i]) + ((rearZ[i] - thickness) * (rearZ[i] - thickness))) / (2.0 * (rearZ[i] - thickness));
        }
        else if(rearCurve < 0.0){
            lens = 'm';
            if(rearZ[i] >= 0) rearZ[i] = -1; //ゼロ割り算対策 20261102
            r = ((frameR[i] * frameR[i]) + ((-rearZ[i] + thickness) * (-rearZ[i] + thickness))) / (2.0 * (-rearZ[i] + thickness));
        }
        else{
            lens = 0;
        }
#endif
        for (int j = 0; j < REAR_ROUND / 4; ++j) {
            //double theta1 = 2.0 * M_PI * (double)j / REAR_ROUND;
            double x = r * toolPath::mySin(j);
            if (lens != 'm')
                y = r - (r * toolPath::myCos(j));
            else
                y = -(r - (r * toolPath::myCos(j)));
            if ((int)x >= elemRs[i][ELEM_FRONT]) {
                double thetaX = asin((double)elemRs[i][ELEM_FRONT] / r);
                x = elemRs[i][ELEM_FRONT];
                if (lens != 'm')
                    y = r - (r * cos(thetaX));
                else
                    y = -(r - (r * cos(thetaX)));
                //double theta = 2.0 * M_PI * (double)i / DATA_LEN;
                rearSurfaceCurveXs[i][j] = (int)(x * toolPath::mySin(i));
                rearSurfaceCurveYs[i][j] = (int)(x * toolPath::myCos(i));
                rearSurfaceCurveZs[i][j] = (int)y + thickness;
                // Update the front edge
                elemZs[i][ELEM_FRONT] = rearSurfaceCurveZs[i][j];
                elemXs[i][ELEM_FRONT] = rearSurfaceCurveXs[i][j];
                elemYs[i][ELEM_FRONT] = rearSurfaceCurveYs[i][j];
                break;
            } else {
                //double theta = 2.0 * M_PI * (double)i / DATA_LEN;
                rearSurfaceCurveXs[i][j] = (int)(x * toolPath::mySin(i));
                rearSurfaceCurveYs[i][j] = (int)(x * toolPath::myCos(i));
                rearSurfaceCurveZs[i][j] = (int)y + thickness;
            }
        }
    }
}


void LensDataHandler3D::modifySurfaceData() {
    for(int i = 0; i < DATA_LEN; i ++) {
        if(BevelType::VBevel == bevelType){
            if(elemZs[i][ELEM_GROOVE_REAR_END] <= elemZs[i][ELEM_REAR]) {
                elemZs[i][ELEM_GROOVE_REAR_END] = elemZs[i][ELEM_REAR];
            }

            if(elemZs[i][ELEM_GROOVE_REAR_END] <= elemZs[i][ELEM_BEVEL_END]) {
                elemZs[i][ELEM_BEVEL_END] = elemZs[i][ELEM_GROOVE_REAR_END];
            }

            if(elemZs[i][ELEM_GROOVE_FRONT_START] >= elemZs[i][ELEM_FRONT]) {
                elemZs[i][ELEM_GROOVE_FRONT_START] = elemZs[i][ELEM_FRONT];
            }

            if(elemZs[i][ELEM_GROOVE_FRONT_START] >= elemZs[i][ELEM_BEVEL_START]) {
                elemZs[i][ELEM_BEVEL_START] = elemZs[i][ELEM_GROOVE_FRONT_START];
            }
        } else {
            if(elemZs[i][ELEM_GROOVE_REAR_CORNER] <= elemZs[i][ELEM_REAR]) {
                elemZs[i][ELEM_GROOVE_REAR_END] = elemZs[i][ELEM_REAR];
                elemZs[i][ELEM_GROOVE_REAR_CORNER] = elemZs[i][ELEM_REAR];
                elemRs[i][ELEM_GROOVE_REAR_END] = elemRs[i][ELEM_GROOVE_REAR_CORNER];
                elemRs[i][ELEM_REAR] = elemRs[i][ELEM_GROOVE_REAR_CORNER];
                elemRs[i][ELEM_BEVEL_END] = elemRs[i][ELEM_GROOVE_REAR_CORNER];
            }

            if(elemZs[i][ELEM_GROOVE_REAR_CORNER] <= elemZs[i][ELEM_BEVEL_END]) {
                elemZs[i][ELEM_BEVEL_END] = elemZs[i][ELEM_GROOVE_REAR_CORNER];
            }

            if(elemZs[i][ELEM_GROOVE_FRONT_CORNER] >= elemZs[i][ELEM_FRONT]) {
                elemZs[i][ELEM_GROOVE_FRONT_START] = elemZs[i][ELEM_FRONT];
                elemZs[i][ELEM_GROOVE_FRONT_CORNER] = elemZs[i][ELEM_FRONT];
                elemRs[i][ELEM_GROOVE_FRONT_START] = elemRs[i][ELEM_GROOVE_FRONT_CORNER];
                elemRs[i][ELEM_FRONT] = elemRs[i][ELEM_GROOVE_FRONT_CORNER];
                elemRs[i][ELEM_BEVEL_START] = elemRs[i][ELEM_GROOVE_FRONT_CORNER];
            }

            if(elemZs[i][ELEM_GROOVE_FRONT_CORNER] >= elemZs[i][ELEM_BEVEL_START]) {
                elemZs[i][ELEM_BEVEL_START] = elemZs[i][ELEM_GROOVE_FRONT_CORNER];
            }
        }
    }
}

#pragma region 平レンズ
// <summary>
// ヒラレンズ前面の稜線データ作成 / Generate curves on front surface of Flat lens
// </summary>
void LensDataHandler3D::generateFrontCurvesOfFlatLens(int frameR[DATA_LEN], int front_z[DATA_LEN])
{
    for (int i = 0; i < DATA_LEN; ++i) {
        for (int j = 0; j < FRONT_ROUND / 4; ++j) {
            frontSurfaceCurveZs[i][j] = -999; //bug fix ashida
        }
    }

    // プラス or マイナスレンズ判定
    char lens = 0;
#if false
    if (front_z[0] == 0) {
        lens = 0;
    } else if (front_z[0] > 0) {
        lens = 'p';
    } else {
        lens = 'm';
    }
#else   //20261030
    if(frontCurve > 0.0)
        lens = 'p';
    else if(frontCurve < 0.0)
        lens = 'm';
    else
        lens = 0;
#endif
    double x, y, r;
    for (int i = 0; i < DATA_LEN; ++i) {
        // その稜線のRを求める
        if (lens == 'p'){
            if(front_z[i] <= 0) front_z[i] = 1; //ゼロ割り算対策 20261102
            r = (frameR[i] * frameR[i] / front_z[i] + front_z[i]) / 2; // これなんか計算おかしくない？/Isn't this a weird calculation?
        }
        else if (lens == 'm'){
            if(front_z[i] >= 0) front_z[i] = -1; //ゼロ割り算対策 20261102
            r = (frameR[i] * frameR[i] / - front_z[i] - front_z[i]) / 2; // これなんか計算おかしくない？
        }
        else                                                              // if(lens == 0)
            r = 9999999;

        /* デバッグ */
        // 1°ずつのポイントの座標を求める
        for (int j = 0; j < FRONT_ROUND / 4; ++j) {
            //double theta1 = 2.0 * M_PI * (double)j / FRONT_ROUND;
            x = r * toolPath::mySin(j);
            // 前面マイナスカーブ以外のとき…（通常）
            if (lens != 'm') {
                y = r - (r * toolPath::myCos(j));
            } else { // マイナスレンズのとき
                y = -(r - (r * toolPath::myCos(j))); // yはマイナスにする
            }
            // デバッグ
            // if(i == 0) printf(j.ToString("000") +"," + rdata.ToString("0") + "," + ((int)xdata).ToString("00000") + "," + ((int)ydata).ToString("00000"));

            // 端面を超えたら端面を書いて
            if ((int)x >= elemRs[i][ELEM_REAR]) {
                // 端面場所のθを求める
                double thetaX = asin((double)elemRs[i][ELEM_REAR] / r);
                // そのθでxdata,ydataを求める
                x = r * sin(thetaX);
                // 前面マイナスカーブ以外のとき…（通常）
                if (lens != 'm') {
                    y = r - (r * cos(thetaX));
                } else { // 前面マイナスカーブのとき
                    y = -(r - (r * cos(thetaX))); // yはマイナスにする
                }
                // 下の処理と同じ
                //double theta = 2.0 * M_PI * (double)i / DATA_LEN;
                frontSurfaceCurveXs[i][j] = (int)(x * toolPath::mySin(i));
                frontSurfaceCurveYs[i][j] = (int)(x * toolPath::myCos(i));
                frontSurfaceCurveZs[i][j] = (int)y;
                // ヤゲンがはみ出してないかチェック
                //	if(glFrontCurveZ[i][j]>tanmenDataZ[i][3]){
                //		printf("point[%d]で前面よりヤゲンが[%d]はみ出しています\n",i,FcurveDataZ[i][j]-tanmenDataZ[i][3]);
                //		return false;
                //	}
                elemZs[i][ELEM_REAR] = frontSurfaceCurveZs[i][j]; // ★端面Zを書き換える★
                elemXs[i][ELEM_REAR] = frontSurfaceCurveXs[i][j]; // 念のためXも書き換える
                elemYs[i][ELEM_REAR] = frontSurfaceCurveYs[i][j]; // 念のためYも書き換える
                // printf("端面を超えた");
                break;
                // return true;リターンしてはダメ
            } else {
                //double theta = 2.0 * M_PI * (double)i / DATA_LEN;
                frontSurfaceCurveXs[i][j] = (int)(x * toolPath::mySin(i));
                frontSurfaceCurveYs[i][j] = (int)(x * toolPath::myCos(i));
                frontSurfaceCurveZs[i][j] = (int)y;
            }
        }
    }
}

// <summary>
// ヒラレンズ後面の稜線データ作成 / Generate curves on rear surface of Flat lens
// </summary>
// <param name="frameR">ShapeR</param>
// <param name="rear_z">後エッジ高さ</param>
// <param name="thickness">中心厚み</param>
// <returns>true/false</returns>
void LensDataHandler3D::generateRearCurvesOfFlatLens(int frameR[DATA_LEN], int rearZ[DATA_LEN], int thickness)
{
    double x, y, r;
    char lens = 0;

    for (int i = 0; i < DATA_LEN; ++i) {
        for (int j = 0; j < REAR_ROUND / 4; ++j) {
            rearSurfaceCurveZs[i][j] = -999;    //bug fix ashida
        }
    }

    // 1周の処理 //
    for (int i = 0; i < DATA_LEN; ++i) { // その稜線のRを求める
        // 0割り算対策
#if false
        if (rearZ[i] == thickness) {
            //	printf("0割り算対策 rearZ[i]=%d,中心厚み=%d\n", rearZ[i], thickness);
            lens = 0;
            r = 9999999; // 擬似的にめちゃでかい半径
        } else if (rearZ[i] > thickness) {
            lens = 'p';
            r = ((frameR[i] * frameR[i]) + ((rearZ[i] - thickness) * (rearZ[i] - thickness))) / (2.0 * (rearZ[i] - thickness));
        } else {// if (rearZ[i] < thickness)
            lens = 'm';
            r = ((frameR[i] * frameR[i]) + ((-rearZ[i] + thickness) * (-rearZ[i] + thickness))) / (2.0 * (-rearZ[i] + thickness));
        }
#else   //20261030
        //プラスマイナス判定
        if(rearCurve > 0.0){
            lens = 'p';
            if(rearZ[i] <= 0) rearZ[i] = 1; //ゼロ割り算対策 20261102
            r = ((frameR[i] * frameR[i]) + ((rearZ[i] - thickness) * (rearZ[i] - thickness))) / (2.0 * (rearZ[i] - thickness));
        }
        else if(rearCurve < 0.0){
            lens = 'm';
            if(rearZ[i] >= 0) rearZ[i] = -1; //ゼロ割り算対策 20261102
            r = ((frameR[i] * frameR[i]) + ((-rearZ[i] + thickness) * (-rearZ[i] + thickness))) / (2.0 * (-rearZ[i] + thickness));
        }
        else{
            lens = 0;
        }
#endif
        // 1°ずつのポイントの座標を求める
        for (int j = 0; j < FRONT_ROUND / 4; ++j) {
            //double theta1 = 2.0 * M_PI * (double)j / FRONT_ROUND;
            x = r * toolPath::mySin(j);
            // マイナスレンズ以外のとき…
            if (lens != 'm') {
                y = r - (r * toolPath::myCos(j));
            } else { // マイナスレンズのとき
                y = -(r - (r * toolPath::myCos(j)));
            }
            // 端面を超えたら端面を書いて
            if ((int)x >= elemRs[i][ELEM_FRONT]) {
                // 端面場所のθを求める
                double thetaX = asin((double)elemRs[i][ELEM_FRONT] / r);
                // そのθでxdata,ydataを求める
                x = r * sin(thetaX);
                // マイナスレンズ以外のとき…
                if (lens != 'm') {
                    y = r - (r * cos(thetaX));
                } else { // マイナスレンズのとき
                    y = -(r - (r * cos(thetaX))); // yはマイナスにする
                }
                // 下の処理と同じ
                //double theta = 2.0 * M_PI * (double)i / DATA_LEN;
                rearSurfaceCurveXs[i][j] = (int)(x * toolPath::mySin(i));
                rearSurfaceCurveYs[i][j] = (int)(x * toolPath::myCos(i));
                rearSurfaceCurveZs[i][j] = (int)y + thickness;
                elemZs[i][ELEM_FRONT] = rearSurfaceCurveZs[i][j]; // ★端面Zを書き換える★
                elemXs[i][ELEM_FRONT] = rearSurfaceCurveXs[i][j]; // 念のためXも書き換える
                elemYs[i][ELEM_FRONT] = rearSurfaceCurveYs[i][j]; // 念のためYも書き換える
                break;
            } else {
                //double theta = 2.0 * M_PI * (double)i / DATA_LEN;
                rearSurfaceCurveXs[i][j] = (int)(x * toolPath::mySin(i));
                rearSurfaceCurveYs[i][j] = (int)(x * toolPath::myCos(i));
                rearSurfaceCurveZs[i][j] = (int)y + thickness;
            }
        }
    }
}

#pragma endregion // 平レンズ

//
// 前面カーブ各の頂点位置データ　4角 ☓ 3要素(XYZ) ☓ n面☓ 1周48
//
void LensDataHandler3D::generateFrontCurveVertices(void)
{
    for (int i = 0; i < FRONT_ROUND / 4 * 4 * 3 * DATA_LEN; ++i) {
        frontCurveIndices[i] = i;
    }

    float p1[3], p2[3], p3[3], p4[3];
    int p = 0, f = 0;
    for (int i = 0; i < DATA_LEN; ++i) {
        // n面
        for (int m = 0;; ++m) {
            if (m >= FRONT_ROUND / 4 - 1) {
                return;
            }
            // 角の頂点
            int ii = i + 1 == DATA_LEN ? 0 : i + 1;
            int endf1 = 0, endf2 = 0;
            if (frontSurfaceCurveXs[ii][m + 1] == elemXs[ii][ELEM_REAR] &&
                frontSurfaceCurveYs[ii][m + 1] == elemYs[ii][ELEM_REAR] && frontSurfaceCurveZs[ii][m + 1] == elemZs[ii][ELEM_REAR]) { // 終端なら
                endf1 = 1;
            }
            if (frontSurfaceCurveXs[i][m + 1] == elemXs[i][ELEM_REAR] &&
                frontSurfaceCurveYs[i][m + 1] == elemYs[i][ELEM_REAR] && frontSurfaceCurveZs[i][m + 1] == elemZs[i][ELEM_REAR]) { // 終端なら
                endf2 = 1;
            }
            // 両方終端もしくは、どっちも終端でない
            if ((endf1 == 1 && endf2 == 1) || (endf1 == 0 && endf2 == 0))  {
                // (0)最初の稜線のポイント
                p1[0] = frontCurveVertices[p++] = (float)(frontSurfaceCurveXs[ii][m]) / SIZE_ADJ;
                p1[1] = frontCurveVertices[p++] = (float)(frontSurfaceCurveYs[ii][m]) / SIZE_ADJ;
                p1[2] = frontCurveVertices[p++] = (float)(frontSurfaceCurveZs[ii][m] * Z_OFFSET) / SIZE_ADJ;
                // (1)最初の稜線の次のポイント
                p2[0] = frontCurveVertices[p++] = (float)(frontSurfaceCurveXs[ii][m + 1]) / SIZE_ADJ;
                p2[1] = frontCurveVertices[p++] = (float)(frontSurfaceCurveYs[ii][m + 1]) / SIZE_ADJ;
                p2[2] = frontCurveVertices[p++] = (float)(frontSurfaceCurveZs[ii][m + 1] * Z_OFFSET) / SIZE_ADJ;
                // (2)次の稜線の次のポイント
                p3[0] = frontCurveVertices[p++] = (float)(frontSurfaceCurveXs[i][m + 1]) / SIZE_ADJ;
                p3[1] = frontCurveVertices[p++] = (float)(frontSurfaceCurveYs[i][m + 1]) / SIZE_ADJ;
                p3[2] = frontCurveVertices[p++] = (float)(frontSurfaceCurveZs[i][m + 1] * Z_OFFSET) / SIZE_ADJ;
                // (3)次の稜線のポイント
                p4[0] = frontCurveVertices[p++] = (float)(frontSurfaceCurveXs[i][m]) / SIZE_ADJ;
                p4[1] = frontCurveVertices[p++] = (float)(frontSurfaceCurveYs[i][m]) / SIZE_ADJ;
                p4[2] = frontCurveVertices[p++] = (float)(frontSurfaceCurveZs[i][m] * Z_OFFSET) / SIZE_ADJ;
                // 両方終端の時は終わる
                if (endf1 == 1 && endf2 == 1) {
                    ++f; break;
                }
            } else if (endf1 == 1 || endf2 == 1) { // かたっぽだけ終端
                p1[0] = frontCurveVertices[p++] = (float)(frontSurfaceCurveXs[ii][m]) / SIZE_ADJ;
                p1[1] = frontCurveVertices[p++] = (float)(frontSurfaceCurveYs[ii][m]) / SIZE_ADJ;
                p1[2] = frontCurveVertices[p++] = (float)(frontSurfaceCurveZs[ii][m] * Z_OFFSET) / SIZE_ADJ;
                // 終端
                p2[0] = frontCurveVertices[p++] = (float)(elemXs[ii][ELEM_REAR]) / SIZE_ADJ;
                p2[1] = frontCurveVertices[p++] = (float)(elemYs[ii][ELEM_REAR]) / SIZE_ADJ;
                p2[2] = frontCurveVertices[p++] = (float)(elemZs[ii][ELEM_REAR] * Z_OFFSET) / SIZE_ADJ;
                // 強制的に③も終端にして
                p3[0] = frontCurveVertices[p++] = (float)(elemXs[i][ELEM_REAR]) / SIZE_ADJ;
                p3[1] = frontCurveVertices[p++] = (float)(elemYs[i][ELEM_REAR]) / SIZE_ADJ;
                p3[2] = frontCurveVertices[p++] = (float)(elemZs[i][ELEM_REAR] * Z_OFFSET) / SIZE_ADJ;
                // ④も決まる
                p4[0] = frontCurveVertices[p++] = (float)(frontSurfaceCurveXs[i][m]) / SIZE_ADJ;
                p4[1] = frontCurveVertices[p++] = (float)(frontSurfaceCurveYs[i][m]) / SIZE_ADJ;
                p4[2] = frontCurveVertices[p++] = (float)(frontSurfaceCurveZs[i][m] * Z_OFFSET) / SIZE_ADJ;
                ++f;
                break;
            }
        }
    }
    frontCurveDataCount = p;
}

//
// 後面カーブ各の頂点位置データ　4角 ☓ 3要素(XYZ) ☓ 180面☓ 1周96
//
void LensDataHandler3D::generateRearCurveVertices(void)
{
    float p1[3], p2[3], p3[3], p4[3];
    // 初期化しておく
    for (int i = 0; i < REAR_ROUND / 4 * 4 * 3 * DATA_LEN; ++i) {
        rearCurveIndices[i] = i;
    }

    int p = 0, f = 0;
    // 一周
    for (int i = 0; i < DATA_LEN; ++i) {
        // n面
        for (int m = 0;; ++m) {
            // バッファオーバー（多分ヤゲン頂点がエッジからはみ出した）
            if (m >= REAR_ROUND / 4 - 1) {
                return;
            }
            // 角の頂点
            int ii = i + 1 == DATA_LEN ? 0 : i + 1;
            int endf1 = 0, endf2 = 0;
            if (rearSurfaceCurveXs[i][m + 1] == elemXs[i][ELEM_FRONT] &&
                rearSurfaceCurveYs[i][m + 1] == elemYs[i][ELEM_FRONT] && rearSurfaceCurveZs[i][m + 1] == elemZs[i][ELEM_FRONT]) { // 終端なら
                endf1 = 1;
            }
            if (rearSurfaceCurveXs[ii][m + 1] == elemXs[ii][ELEM_FRONT] &&
                rearSurfaceCurveYs[ii][m + 1] == elemYs[ii][ELEM_FRONT] && rearSurfaceCurveZs[ii][m + 1] == elemZs[ii][ELEM_FRONT]) { // 終端なら
                endf2 = 1;
            }

            // デバッグ
            // 両方終端もしくは、どっちも終端でない
            if ((endf1 == 1 && endf2 == 1) || (endf1 == 0 && endf2 == 0)) {
                // (0)最初の稜線のポイント
                p1[0] = rearCurveVertices[p++] = (float)(rearSurfaceCurveXs[i][m]) / SIZE_ADJ;
                p1[1] = rearCurveVertices[p++] = (float)(rearSurfaceCurveYs[i][m]) / SIZE_ADJ;
                p1[2] = rearCurveVertices[p++] = (float)(rearSurfaceCurveZs[i][m] * Z_OFFSET) / SIZE_ADJ; // ここでエラー@@@
                // (1)最初の稜線の次のポイント
                p2[0] = rearCurveVertices[p++] = (float)(rearSurfaceCurveXs[i][m + 1]) / SIZE_ADJ;
                p2[1] = rearCurveVertices[p++] = (float)(rearSurfaceCurveYs[i][m + 1]) / SIZE_ADJ;
                p2[2] = rearCurveVertices[p++] = (float)(rearSurfaceCurveZs[i][m + 1] * Z_OFFSET) / SIZE_ADJ;
                // (2)次の稜線の次のポイント
                p3[0] = rearCurveVertices[p++] = (float)(rearSurfaceCurveXs[ii][m + 1]) / SIZE_ADJ;
                p3[1] = rearCurveVertices[p++] = (float)(rearSurfaceCurveYs[ii][m + 1]) / SIZE_ADJ;
                p3[2] = rearCurveVertices[p++] = (float)(rearSurfaceCurveZs[ii][m + 1] * Z_OFFSET) / SIZE_ADJ;
                // (3)次の稜線のポイント
                p4[0] = rearCurveVertices[p++] = (float)(rearSurfaceCurveXs[ii][m]) / SIZE_ADJ;
                p4[1] = rearCurveVertices[p++] = (float)(rearSurfaceCurveYs[ii][m]) / SIZE_ADJ;
                p4[2] = rearCurveVertices[p++] = (float)(rearSurfaceCurveZs[ii][m] * Z_OFFSET) / SIZE_ADJ;
                // 両方終端の時は終わる
                if (endf1 == 1 && endf2 == 1) {
                    ++f; break;
                }
            } else if (endf1 == 1 || endf2 == 1) { // かたっぽだけ終端
                p1[0] = rearCurveVertices[p++] = (float)(rearSurfaceCurveXs[i][m]) / SIZE_ADJ;
                p1[1] = rearCurveVertices[p++] = (float)(rearSurfaceCurveYs[i][m]) / SIZE_ADJ;
                p1[2] = rearCurveVertices[p++] = (float)(rearSurfaceCurveZs[i][m] * Z_OFFSET) / SIZE_ADJ;
                // 終端
                p2[0] = rearCurveVertices[p++] = (float)(elemXs[i][ELEM_FRONT]) / SIZE_ADJ;
                p2[1] = rearCurveVertices[p++] = (float)(elemYs[i][ELEM_FRONT]) / SIZE_ADJ;
                p2[2] = rearCurveVertices[p++] = (float)(elemZs[i][ELEM_FRONT] * Z_OFFSET) / SIZE_ADJ;
                // 強制的に③も終端にして
                p3[0] = rearCurveVertices[p++] = (float)(elemXs[ii][ELEM_FRONT]) / SIZE_ADJ;
                p3[1] = rearCurveVertices[p++] = (float)(elemYs[ii][ELEM_FRONT]) / SIZE_ADJ;
                p3[2] = rearCurveVertices[p++] = (float)(elemZs[ii][ELEM_FRONT] * Z_OFFSET) / SIZE_ADJ;
                // ④も決まる
                p4[0] = rearCurveVertices[p++] = (float)(rearSurfaceCurveXs[ii][m]) / SIZE_ADJ;
                p4[1] = rearCurveVertices[p++] = (float)(rearSurfaceCurveYs[ii][m]) / SIZE_ADJ;
                p4[2] = rearCurveVertices[p++] = (float)(rearSurfaceCurveZs[ii][m] * Z_OFFSET) / SIZE_ADJ;
                ++f; break;
            }
        }
    }
    rearCurveDataCount = p;
}

//
// 前面カーブ各の色データ
//
void LensDataHandler3D::generateFrontCurveColors(void)
{
    // RGB の3要素
    GLfloat r = lensColor.red() / 255.0;
    GLfloat g = lensColor.green() / 255.0;
    GLfloat b = lensColor.blue() / 255.0;
    int p = 0;
    // カウント数回す
    for (int i = 0; i < frontCurveDataCount; i += 3) {
        frontCurveColors[p++] = r;
        frontCurveColors[p++] = g;
        frontCurveColors[p++] = b;
    }
}

//
// 後面カーブ各の色データ
//
void LensDataHandler3D::generateRearCurveColors(void)
{
    // RGB の3要素
    GLfloat r = lensColor.red() / 255.0;
    GLfloat g = lensColor.green() / 255.0;
    GLfloat b = lensColor.blue() / 255.0;
    int p = 0;
    // カウント数回す
    for (int i = 0; i < rearCurveDataCount; i += 3)  {
        rearCurveColors[p++] = r;
        rearCurveColors[p++] = g;
        rearCurveColors[p++] = b;
    }
}

//
// 前面カーブの法線データ
//
void LensDataHandler3D::generateFrontCurveNormalVecs(void)
{
    float p1[3], p2[3], p3[3], p4[3], normVec[3];
    size_t dataSize = FRONT_ROUND / 4 * 3 * DATA_LEN;
    std::vector<float> normXs(dataSize), normYs(dataSize), normZs(dataSize); //三角なので3

    int p = 0, h = 0, err = 0;
    // カウント数回す
    for (int i = 0; i < frontCurveDataCount; i += (4 * 3)) {
        p1[0] = frontCurveVertices[p++]; // X
        p1[1] = frontCurveVertices[p++]; // Y
        p1[2] = frontCurveVertices[p++]; // Z
        p2[0] = frontCurveVertices[p++]; // X
        p2[1] = frontCurveVertices[p++]; // Y
        p2[2] = frontCurveVertices[p++]; // Z
        p3[0] = frontCurveVertices[p++]; // X
        p3[1] = frontCurveVertices[p++]; // Y
        p3[2] = frontCurveVertices[p++]; // Z
        p4[0] = frontCurveVertices[p++]; // X
        p4[1] = frontCurveVertices[p++]; // Y
        p4[2] = frontCurveVertices[p++]; // Z
        // 法線を計算
        if (calculateNormal(p1, p2, p3, normVec) == 0) {
            printf("Fカーブ法線計算エラー err=%d,i=%6d,p=%6d,%6.3f,%6.3f,%6.3f\n", ++err, i, p, normVec[0], normVec[1], normVec[2]);
        }
        normXs[h] = normVec[0];
        normYs[h] = normVec[1];
        normZs[h] = normVec[2];
        ++h;
    }
    p = h = 0;
    // 法線データに反映
    for (int i = 0; i < frontCurveDataCount; i += 4 * 3) {
        // 頂点は4個
        for (int t = 0; t < 4; ++t) {
            frontCurveNormalVecs[p++] = normXs[h];
            frontCurveNormalVecs[p++] = normYs[h];
            frontCurveNormalVecs[p++] = normZs[h];
        }
        ++h;
    }
}

//
// 後面カーブの法線データ
//
void LensDataHandler3D::generateRearCurveNormalVecs(void)
{
    float p1[3], p2[3], p3[3], p4[3], normVec[3];
    size_t dataSize = FRONT_ROUND / 4 * 3 * DATA_LEN;
    std::vector<float> normXs(dataSize), normYs(dataSize), normZs(dataSize); // 三角なので3
    bool error = false;
    int p = 0, h = 0, err = 0;
    // カウント数回す
    for (int i = 0; i < rearCurveDataCount; i += (4 * 3)) {
        p1[0] = rearCurveVertices[p++]; // X
        p1[1] = rearCurveVertices[p++]; // Y
        p1[2] = rearCurveVertices[p++]; // Z
        p2[0] = rearCurveVertices[p++]; // X
        p2[1] = rearCurveVertices[p++]; // Y
        p2[2] = rearCurveVertices[p++]; // Z
        p3[0] = rearCurveVertices[p++]; // X
        p3[1] = rearCurveVertices[p++]; // Y
        p3[2] = rearCurveVertices[p++]; // Z
        p4[0] = rearCurveVertices[p++]; // X
        p4[1] = rearCurveVertices[p++]; // Y
        p4[2] = rearCurveVertices[p++]; // Z
        // p1とp2が同じポイントでないかチェック⇒同じならp4をp1データにする
        // 法線を計算
        if (calculateNormal(p1, p2, p3, normVec) == 0) {
            error = true;
            //printf("R-curve normal calculation error err=%d,i=%6d,p=%6d,%6.3f,%6.3f,%6.3f\n", ++err, i, p, normVec[0], normVec[1], normVec[2]);
            //return; ハングするのでリターンしてはいけない
        }
        normXs[h] = normVec[0];
        normYs[h] = normVec[1];
        normZs[h] = normVec[2];
        ++h;
    }
    p = h = 0;
    // 法線データに反映
    for (int i = 0; i < rearCurveDataCount; i += 4 * 3) {
        // 頂点は4個
        for (int t = 0; t < 4; ++t) {
            rearCurveNormalVecs[p++] = normXs[h];
            rearCurveNormalVecs[p++] = normYs[h];
            rearCurveNormalVecs[p++] = normZs[h];
        }
        ++h;
    }
    if(error){
        qDebug() << "R-curve normal calculation error !";
    }
}

//
// フレーム（レンズじゃない）データを傾きに合わせて回転させる
//
void LensDataHandler3D::rotateFrame(int frameR[], int frame_z[], AXIS_3D axis, double theta)
{
    double pts[DATA_LEN][3], convertedPts[DATA_LEN][3];
    // ｘ，ｙに変換する / Convert to x,y
    for (int i = 0; i < DATA_LEN; i++) {
        //double theta = 2.0 * M_PI * (double)i / DATA_LEN;
        pts[i][0] = (double)(frameR[i] * toolPath::mySin(i));
        pts[i][1] = (double)(frameR[i] * toolPath::myCos(i));
        pts[i][2] = (double)frame_z[i];
    }
    // 3D回転 / 3D rotation
    for (int i = 0; i < DATA_LEN; i++) {
        affine3d(pts[i], convertedPts[i], axis, theta);
    }
    // frameR[]frame_z[]を新しい値で書き換える / Rewrite frameR[] and frame_z[] with new values
    for (int i = 0; i < DATA_LEN; i++) {
        double rr = hypot(convertedPts[i][0], convertedPts[i][1]);
        frameR[i] = (int)rr;
        frame_z[i] = (int)convertedPts[i][2];
    }
}

// <summary>
// カーブ値から端面高さ（Z）を求める
// </summary>
// <param name="curve">球面カーブ</param>
// <param name="dataLen">データ長</param>
// <param name="inR">入力Rデータ</param>
// <param name="outZ">結果Zデータ</param>
// <param name="zeroOffset">ゼロオフセット  1番浅い場所を0にする(true)／しない(false)</param>
void LensDataHandler3D::calcLensHeight(double curve, int dataLen, int *inR, int *outZ, int zeroOffset)
{
    double theta, tmpC;
    int lensR, lowestz;

    // カーブ0ゼロ割り算対策/Zero division prevention
    if (curve == 0) { // カーブが0のときは厚みは全部ゼロ/When the curve is 0, the thickness is all zero
        for (int i = 0; i < dataLen; ++i) {
            outZ[i] = 0;
        }
        return;
    }
    // カーブが0以外のときはカーブ値から半径へ変換する /Convert from curve value to radius when curve is non-zero
    lensR = (int)(1.0 / fabs(curve) * 523000.0); // 単位:um/Unit: um

    // 極座標Xから各稜線のθを求めてZを求める /Calculate Z by finding θ of each ridge line from polar coordinate X
    for (int i = 0; i < dataLen; ++i) {
        theta = asin((double)inR[i] / lensR);
        tmpC = lensR * cos(theta);
        if (curve > 0) { // プラスカーブのとき/When the curve is positive
            outZ[i] = (int)(lensR - tmpC);
        } else { // マイナスカーブのとき/When the curve is negative
            outZ[i] = -(int)(lensR - tmpC);
        }
    }

    // ゼロオフセットする場合…// // // /If you want to zero offset ...
    if (zeroOffset != 0) {
        if (curve > 0) { // プラスカーブ（上に凸）のとき /When the curve is positive (convex upward)
            lowestz = 100000;
            for (int i = 0; i < dataLen; ++i) { // 一番小さい値を探す/Find the smallest value
                if (lowestz > outZ[i]) {
                    lowestz = outZ[i];
                }
            }
            // 一番小さい値が0になるように全体をオフセットする/Offset the entire so that the smallest value becomes 0
            for (int i = 0; i < dataLen; ++i) {
                outZ[i] = outZ[i] - lowestz;
            }
        } else { // マイナスカーブ（下に凸）のとき/When the curve is negative (concave downward)
            lowestz = 0;
            for (int i = 0; i < dataLen; ++i) { // 一番大きい値を探す/Find the largest value
                if (lowestz < outZ[i]) {
                    lowestz = outZ[i];
                }
            }
            // 一番大きい値が0になるように全体をオフセットする/Offset the entire area so that the largest value is 0
            for (int i = 0; i < dataLen; ++i) {
                outZ[i] = outZ[i] - lowestz;
            }
        }
    } else {// ゼロオフセットしない場合、なにもしない// /If you do not zero offset, do nothing
    }
}

// <summary>
// カーブ値、CYL、AXから端面高さ（Z）を求める ★レンズ後面のみ対応★/Calculate the end face height (Z) from the curve value, CYL, and AX ★ Only applicable to the rear surface of the lens ★
// </summary>
// <param name="rCurve">後カーブ（通常はマイナス）</param>
// <param name="cyl">C度数</param>
// <param name="axisAngle">C軸度</param>
// <param name="dataLen">データ長</param>
// <param name="inR"> 入力：形状データ</param>
// <param name="outZ">出力：後エッジの高さデータ</param>
void LensDataHandler3D::calcRearHeightWithCyl(double rCurve, double cyl, double axisAngle, int dataLen, int inR[DATA_LEN], int outZ[DATA_LEN])
{
    double thetaD, tmpZ;
    double radian;
    int lensR;
    double c_diopter;                             // 角度毎の乱視度数/ Astigmatism degree for each angle
    double radianBase = (axisAngle + 90.0) * M_PI / 180.0; // AXをラジアン変換（極座標の0度がAX表記の90度になるので＋90度する）/Convert AX to radians (since 0 degrees of polar coordinates becomes 90 degrees of AX notation, add 90 degrees)
    double rc_diopter;                            // 後カーブと乱視の合成度数/ Composite diopter of rear curve and astigmatism

    //printf("radianBase %0.3f", radianBase);

    // 極座標Xから各稜線のθを求めてZを求める
    for (int i = 0; i < dataLen; ++i) {
        // その極座標系の位置のC度数を計算する
        radian = 2.0 * M_PI * (double)i / DATA_LEN; // 平面方向のθ
        radian = radian + radianBase;            // AXと当該角度の合成ラジアン
        c_diopter = cyl * sin(radian) * sin(radian);
        rc_diopter = rCurve + c_diopter; // 前後合成度数と乱視度数を合成した総合性度数
        if (rc_diopter == 0) { // カーブ0ゼロ割り算対策
            outZ[i] = 0;
            continue;
        }
        lensR = (int)(1.0 / fabs(rc_diopter) * 523000.0); // カーブ値から半径へ変換する(um)
        thetaD = asin((double)inR[i] / lensR);            // 断面方向のθ
        tmpZ = lensR * cos(thetaD);
        if (rc_diopter > 0) { // プラスカーブのとき
            //	outZ[i] = (int)(lensR - tmpZ);
            outZ[i] = -(int)(lensR - tmpZ);
        } else  { // マイナスカーブのとき
            //	outZ[i] = -(int)(lensR - tmpZ);
            outZ[i] = (int)(lensR - tmpZ);
        }
    }
}

/// \brief Shapeデータ(orgPolarCoords) を (shapeR)にコピー
/// \param points
/// \param frameZs
///
void LensDataHandler3D::setTraceData(const QPair<QVector<double>, QVector<double>>& points, const QVector<int>& frameZs)
{
#if true
    //同じJOBを何回も実行しないように @@@@ 20260729
    static QString jobStr = "";
    static Side lside = DEFAULT_LENS_SIDE;
    if(jobStr != Global::defaultJobNumber || lside != Global::lensSide) {
        jobStr = Global::defaultJobNumber;
        lside = Global::lensSide;
    }
    else{
        return;
    }
#endif
    /// 上記をやったらShapeが変化しない（JOBの最後のヤツが採用される）
    /// その理由は、、、
    /// DBボタンでJOB一覧を表示させるとすべてのJOBを読み出す。
    /// 最後のJOBのShaepが orgPolarCoords に残る
    /// ここでJOBを選択したらこの関数に飛ぶが、まだorgPolarCoordsは前のままshapeRにコピーされる
    /// なので、最後のJOBが常にデフォルトになってしまう
    /// ★bevelSettingDefault()の場所を変更したらOKになった★

    qDebug() << "///// setTraceData() JOB:"
             << Global::defaultJobNumber << "SIDE:" << lside << "//////";

    try { //まれに、例外が発生するので・・・( ﾉД`)ｼｸｼｸ…
        int ptCount = points.first.size();
        int mabiki = ptCount / DATA_LEN;
        // flip and rotate 90 degrees
        int flip_rotate_factor = ptCount / 4 * 5;
        /* shapeR[]にorgPolarCoords[]を格納 */
        for (int i = 0, j = 0; i < DATA_LEN * mabiki; ++i) {
            int max = points.second[0];
            if (i % mabiki == 0) {
                int idx = (flip_rotate_factor - i) % ptCount;
                this->shapeR[j] = (int)hypot(points.first[idx], points.second[idx]) * 10;
                if(max < points.second[idx]) {
                    max = points.second[idx];
                    //highestPointIndex = j;
                }
                // this->frameZ[j] = useDefaultValue ? 500 : frameZs[idx] * 10; 不要と思ったので削除
                // this->frontZ[j] = 0; 不要と思ったので削除
                // this->rearZ[j] = 0; 不要と思ったので削除
                ++j;
            }
        }
        calculateOpticalCenter();
    }catch (const std::exception &e) {
      // 例外のキャッチ
      qDebug() << "Exceptione !!!! On setTraceData()" << e.what();
  }
}

///
/// \brief フレームがプラかメタルか
/// \param sBevel
///
void LensDataHandler3D::setBevelType(QString sBevel)
{
    if (sBevel == "Bevel-PLA" || sBevel == "Bevel-Metal") {
        endShape = EndShape::BevelShape;
        bevelType = BevelType::VBevel;
    } else if (sBevel == "Groove") {
        bevelType = BevelType::Groove;
        endShape = EndShape::BevelShape;
    } else if (sBevel == "Flat") {
        bevelType = BevelType::Flat;
        endShape = EndShape::FlatShape;
    }
}

int CalcCuttingPoint(int toolr, int *inR, int *inX, int *inY, int *outR, int *outdP);

//
// ヤゲン頂点の座標を求める / Find the coordinates of bevel vertices
//
void LensDataHandler3D::findBevelTopVertices()
{
    double pt1[3], pt2[3];
    for (int i = 0; i < DATA_LEN; ++i) {
        // ポイント0点で固定して図形を回転していく
        pt1[0] = 0.0;
        pt1[1] = (double)(elemRs[i][2]) / SIZE_ADJ;
        pt1[2] = (double)(elemZs[i][2] * Z_OFFSET) / SIZE_ADJ;
        affine3d(pt1, pt2, X_AXIS, elemAngles[i]);
        surfaceTopY[i] = pt2[1];
        surfaceTopZ[i] = pt2[2];
        printf("%5.3f,%5.3f,%5.3f\n", pt1[0], pt1[1], pt1[2]);
    }
}

// ヤゲン頂点の座標を求める（ツール径を考慮したアルゴリズム）
// Find the coordinates of bevel vertices (take into account Tool diameter
void LensDataHandler3D::findBevelTopVerticesEx() {
    double pts1[3], pts2[3], pts3[DATA_LEN];
    int dataR[DATA_LEN], dataX[DATA_LEN], dataY[DATA_LEN], dataZ[DATA_LEN], outR[DATA_LEN];

    // ヤゲン角度を0にしたときのヤゲン頂点Rを求める
    for (int i = 0; i < DATA_LEN; ++i) {
        // 図形を回転していく
        pts1[0] = 0.0;
        pts1[1] = (double)(elemRs[i][2]);
        pts1[2] = (double)(elemZs[i][2] * Z_OFFSET);
        affine3d(pts1, pts2, X_AXIS, elemAngles[i]);
        dataR[i] = pts2[1];
        dataZ[i] = pts2[2]; // あとで、ポイント差分すること
    }
    // 上記RのX，Yを求める
    for (int i = 0; i < DATA_LEN; ++i) {
        //double theta = 2 * M_PI * (i) / DATA_LEN;
        dataX[i] = (int)(dataR[i] * toolPath::mySin(i));
        dataY[i] = (int)(dataR[i] * toolPath::myCos(i));
    }
    // ツール軌跡計算 @@@@@
    CalcCuttingPoint(TOOL_RADIUS, dataR, dataX, dataY, outR, surfaceTopP);

    // Z,ヤゲン角度を削点に合わせて調整
    for (int i = 0; i < DATA_LEN; ++i) {
        int j = i + surfaceTopP[i];
        //		j=i+0;
        if (j >= DATA_LEN) {
            j = j - DATA_LEN;
        } else if (j < 0) {
            j = j + DATA_LEN;
        }
        surfaceTopZ[i] = dataZ[j];
        pts3[i] = elemAngles[j];
    }

    // 加工方向と削点方向の差を考慮してヤゲン角度を補正する（エクセル「削点ヤゲン角度」参照）
    for (int i = 0; i < DATA_LEN; ++i) {
        double r2 = outR[i];
        double z2 = r2 * tan(pts3[i]);
        double theta = 2 * M_PI * surfaceTopP[i] / DATA_LEN;
        double x2 = r2 * cos(theta);
        pts3[i] = atan(z2 / x2);
    }

    // スケール調整 / Adjust scale
    for (int i = 0; i < DATA_LEN; ++i) {
        surfaceTopY[i] = (double)outR[i] / SIZE_ADJ;
        surfaceTopZ[i] = surfaceTopZ[i] / SIZE_ADJ;
        elemAngles[i] = pts3[i]; // テーブルを戻す
    }
}

#define VALID_INDEX(i) ((i % DATA_LEN) + DATA_LEN) % DATA_LEN

//
// 切削ツールの軌跡（削点）を求める
//
//	toolr:	ツールの半径um
//	inR:	レンズ形状R配列（各θでの中心からの距離um）
//	inX:	レンズ形状X配列（各θでX座標um）
//	inY:	レンズ形状Y配列（各θでX座標um）
//	outR:	レンズ形状Rの結果配列
//	outdP:	各θの時の削点ポイント差分配列（今のポイントから＋－いくつの場所が削点になっているか）
//
#define PITCH 1
#define MODE_PITCH 0
#define MODE_CENTER 1
int CalcCuttingPoint(int toolr, int *inR, int *inX, int *inY, int *outR, int *outdP)
{
    int rn, ln, rcnt, lcnt, rout, lout, n, nMax = 0;
    int mode, judge; // モード、判定フラグ
    double theta, tmpR;
    double toolcenter[2]; // 工具円の中心 x,y
    int ptc, center; // ピッチ数とセンター差分

    ptc = center = 0; // ピッチと左右センター差分をリセット
    // 全周で・・・
    for (int i = 0; i < DATA_LEN; ++i) {
        judge = false;
        mode = MODE_PITCH;
        theta = 2 * M_PI * i / DATA_LEN;
        // 最初から外れているのを防ぐ処理 //中心からの距離を縮めていく
        for (;; --ptc)
        {
            // 工具円の中心を求める
            toolcenter[0] = (double)((inR[i] + ptc * PITCH + toolr) * sin(theta));
            toolcenter[1] = (double)((inR[i] + ptc * PITCH + toolr) * cos(theta));
            // 当該ポイントのx,yを計算
            int ii = VALID_INDEX(i + center);

            // 工具円の内部かどうか？
            tmpR = hypot((toolcenter[0] - inX[ii]), (toolcenter[1] - inY[ii]));
            // 内部なら抜ける
            if (tmpR <= (double)(toolr))
            {
                break;
            }
        }
        // 中心からの距離を離していく
        for (int j = 0;; ++j, ++ptc) {
            // 工具円の中心を求める(thetaは変わらない)
            toolcenter[0] = (double)((inR[i] + ptc * PITCH + toolr) * sin(theta));
            toolcenter[1] = (double)((inR[i] + ptc * PITCH + toolr) * cos(theta));

            rcnt = lcnt = 0;     // 獲得カウントをリセット
            rout = lout = false; // 外側フラグをOFF
            // 左右に振る
            for (n = 0;; ++n) {
                if(n > DATA_LEN){
                    // QMessageBox::critical(nullptr, "Error","CalcCuttingPoint()の計算がおかしいよ", QMessageBox::Ok);
                    qDebug() << "Calculation failed at CalcCuttingPoint() !!!";
                   return false;
                }
                // 右用のカウント
                rn = VALID_INDEX(i + n + center);

                // 左用のカウント
                ln = VALID_INDEX(i - n + center);

                // 右をチェック
                // 工具円の内部かどうか？
                tmpR = hypot((toolcenter[0] - inX[rn]), (toolcenter[1] - inY[rn]));
                if (tmpR <= (double)toolr) {
                    ++rcnt; // 内部から右獲得数を＋＋
                } else {
                    rout = true;
                }
                // 左をチェック
                // 工具円の内部かどうか？
                tmpR = hypot((toolcenter[0] - inX[ln]), (toolcenter[1] - inY[ln]));
                if (tmpR <= (double)toolr) {
                    ++lcnt; // 内部から左獲得数を＋＋
                } else {
                    lout = true;
                }
                // 両方ハズれたら、カウントを評価する
                if (rout && lout) {
                    // 最初にどっちもかすっていないならエラー（最初は必ず両方1個はあるはず）
                    if (j == 0 && rcnt == 0 && lcnt == 0) {
                        printf("Error1 i=%d\n", i);
                        return false;
                    }
                    // ptcを増やした結果、どっちもかすってないならptcを2戻して、center調整モードへ
                    if (j != 0 && rcnt == 0 && lcnt == 0) {
                        mode = MODE_CENTER;
                        --ptc;
                        --ptc;
                        break;
                    } else if (mode == MODE_CENTER && (rcnt > 0 || lcnt > 0)) {
                        // MODE_CENTERで左右1個でもかすったらあたり
                        judge = true;
                        break;
                    }
                    // 右の方が多いなら右に進めて抜ける
                    if (rcnt > lcnt) {
                        ++center;
                        break;
                    } else if (rcnt < lcnt) {
                        // 左の方が多いなら左に進めて抜ける
                        --center;
                        break;
                    } else {
                        // 左右同数ならそのまま抜ける
                        break;
                    }
                }
            }
            // 左右振りループ
            //if(nMax < n ) nMax = n; //Debbug
            // 決定処理
            if (judge) {
                outR[i] = inR[i] + ptc * PITCH;
                outdP[i] = center;
                break;
            }
        }
        // ピッチ増加ループ
    }
    // 全周ループ
   // qDebug() << "nMax:" << nMax;
    return true;
}

///
/// コバの最小値と最大値、そのインデックスを探す ★この関数は正しく動作している 20260303★
///
void LensDataHandler3D::findSurfaceThickness(){
    minThickness = maxThickness = elemZs[0][ELEM_FRONT] - elemZs[0][ELEM_REAR];
    for(int i = 0; i < DATA_LEN; i++) {
        double thickness = elemZs[i][ELEM_FRONT] - elemZs[i][ELEM_REAR];
        if(thickness < minThickness) {
            minThickness = thickness;
            idxMinThickness = i;   //描画座標系
        }

        if(thickness > maxThickness) {
            maxThickness = thickness;
            idxMaxThickness = i;   //描画座標系
        }
    }
    //なぜか、リアがフロント？？？？？
    minThicknessFZ = elemZs[idxMinThickness][ELEM_REAR]; //コバの最小時のレンズ頂点から前エッジまでの距離
    maxThicknessFZ = elemZs[idxMaxThickness][ELEM_REAR]; //コバの最大時のレンズ頂点から前エッジまでの距離
    // qDebug() << "minThickness:" << QString::number(minThickness, 'f', 0)
    //          <<"Idx:" << idxMinThickness
    //          << "maxThickness:" << QString::number(maxThickness, 'f', 0)
    //          <<"Idx:" << idxMaxThickness;
}

///
/// \brief 3D描画用の端面、稜線を作成
/// ヤゲン形状は frameZ[] , ヤゲン高さを決めているのは bevelPos_Top だ！
/// この関数で初めて厚み実測データ(thickness_data_??_height)を(frontZ,rearZに)取り込んでいる
/// なので厚み実測データをセットし、厚み実測フラグを変更したら先にこの関数実行しなければならない
void LensDataHandler3D::modifyLensData()
{
    #if true //動きが怪しいのでやめる ->問題ないみたい
    static QString job = "";    // Global::defaultJobNumber
    static Side side = None;    //Global::lensSide
    static double fCrve = 0.0;  //frontCurve
    static double rCrve = 0.0;  //rearCurve
    static EndShape eShape = BevelShape;   //endShape
    static BevelType bType = VBevel;       //bevelType
    static int fSafety = 0;     //frontSafetyBevelType
    static int rSafety = 0;     //rearSafetyBevelType
    static double gWidth = 0.0; //grooveWidth
    static double gDepth = 0.0; //grooveDepth
    static bool tbaseR = false; //thicknessBasedByManual_R
    static bool tbaseL = false; //thicknessBasedByManual_L
    static double diopt = 0.0;  //cylDioptre
    static double ax = 0.0 ;    //cylAxis
    static int cThi = 0 ;       //centerThickness
    static double bvEdge = 0.0;   //bevelPosEdge
    static double bvCurve = 0.0;  //bevelCurve
    static double bvRatio = 0.0;  //bevelCurveRatio
    static double bvAngle = 0.0;  //bevelAngle
    static int refreshC = 0;    //Global::refreshCounter
    static bool firstRun = true;
    bool measuredMode = (thicknessBasedByManual_R && Global::lensSide == Side::Right) ||
                        (thicknessBasedByManual_L && Global::lensSide == Side::Left);
    if(!firstRun && !measuredMode &&
        job == Global::defaultJobNumber &&
        side == Global::lensSide &&
        fCrve == frontCurve &&
        rCrve == rearCurve &&
        eShape == endShape &&
        bType == bevelType &&
        fSafety == frontSafetyBevelType &&
        rSafety == rearSafetyBevelType &&
        gWidth == grooveWidth &&
        gDepth == grooveDepth &&
        tbaseR == thicknessBasedByManual_R &&
        tbaseL == thicknessBasedByManual_L &&
        diopt == cylDioptre &&
        ax == cylAxis &&
        cThi == centerThickness &&
        bvEdge == bevelPosEdge &&
        bvCurve == bevelCurve &&
        bvRatio == bevelCurveRatio &&
        bvAngle == bevelAngle &&
        refreshC == Global::refreshCounter  )
    {
        //パラメータ全部、変化なければ何もしない
        qDebug() << "Do not execute modifyLensData()";
        return;
    }
    else{
        //変化があれば記録して実行
        firstRun = false;
        if(job != Global::defaultJobNumber) qDebug() << "Chenged job";
        job = Global::defaultJobNumber;
        if(side != Global::lensSide)  qDebug() << "Chenged side";
        side = Global::lensSide;
        if(fCrve != frontCurve)  qDebug() << "Chenged fCrve";
        fCrve = frontCurve;
        if(rCrve != rearCurve) qDebug() << "Chenged rCrve";
        rCrve = rearCurve;
        if(eShape != endShape) qDebug() << "Chenged endShape";
        eShape = endShape;
        if(bType != bevelType) qDebug() << "Chenged bevelType";
        bType = bevelType;
        if(fSafety != frontSafetyBevelType) qDebug() << "Chenged frontSafetyBevelType";
        fSafety = frontSafetyBevelType;
        if(rSafety != rearSafetyBevelType) qDebug() << "Chenged rearSafetyBevelType";
        rSafety = rearSafetyBevelType;
        if(gWidth != grooveWidth) qDebug() << "Chenged grooveWidth";
        gWidth = grooveWidth;
        if(gDepth != grooveDepth) qDebug() << "Chenged grooveDepth";
        gDepth = grooveDepth;
        if(tbaseR != thicknessBasedByManual_R) qDebug() << "Chenged tbaseR";
        tbaseR = thicknessBasedByManual_R;
        if(tbaseL != thicknessBasedByManual_L) qDebug() << "Chenged tbaseL";
        tbaseL = thicknessBasedByManual_L;
        if(diopt != cylDioptre) qDebug() << "Chenged diopt";
        diopt = cylDioptre;
        if(ax != cylAxis) qDebug() << "Chenged ax";
        ax = cylAxis;
        if(cThi != centerThickness) qDebug() << "Chenged cThi";
        cThi = centerThickness;
        if(refreshC != Global::refreshCounter) qDebug() << "Chenged refreshC";
        refreshC = Global::refreshCounter;
        if(bvEdge != bevelPosEdge) qDebug() << "Chenged bvEdge";
        bvEdge = bevelPosEdge;
        if(bvCurve != bevelCurve) qDebug() << "Chenged bvCurve";
        bvCurve = bevelCurve;
        if(bvRatio != bevelCurveRatio) qDebug() << "Chenged bvRatio";
        bvRatio = bevelCurveRatio;
        if(bvAngle != bevelAngle) qDebug() << "Chenged bvAngle";
        bvAngle = bevelAngle;
    }
    #endif

    qDebug() << "LensDataHandler3D::modifyLensData()";
    //カーブ計算用テンポラリ変数
    int* xdata_c = new int[DATA_LEN];
    int* ydata_c = new int[DATA_LEN];
    int* zdata_c = new int[DATA_LEN];
    int xg,yg,zg,r;

    { //この処理は bevelSettingDefault()で実行されている前提とする
    // // 計算準拠にする場合（ヤゲン位置）
    // if (thicknessBasedByManual) {
    //     // ヤゲン高さを求める（ゼロオフセットあり=いちばん低い場所を０にする
    //     calcLensHeight( bevelCurve, DATA_LEN, shapeR, frameZ, true);
    // }
    // //実測準拠（ヤゲン位置）
    // else{
    //     // frameZ[]がそのまま使われる
    // }
    }

    {   //とりあえず傾き調整しない
    //     // フレーム傾き(バイアス)[X]または[Y]が0以外なら回転させる //Rotate if the frame inclination (bias) [X] or [Y] is not 0 / Frame tilt (bias) Rotate if [X] or [Y] is non-zero
    //     if (bevelTiltX != 0.0) {
    //         rotateFrame(shapeR, frameZ, X_AXIS, bevelTiltX);
    //     }
    //     if (bevelTiltY != 0.0) {
    //         rotateFrame(shapeR, frameZ, X_AXIS, bevelTiltY);
    //     }
    }

    //★実測準拠 前/後★
    if((thicknessBasedByManual_R && Global::lensSide == Side::Right) ||
        (thicknessBasedByManual_L && Global::lensSide == Side::Left ))
    {   //描画用Zに代入する
        for(int i = 0; i < DATA_LEN; ++i)
        {
            if(Global::lensSide == Side::Right){
                frontZ[i] =  (int)thickness_data_rf_height[i];
                rearZ[i] =  (int)thickness_data_rr_height[i];
            }
            else{
                frontZ[i] =  (int)thickness_data_lf_height[i];
                rearZ[i] =  (int)thickness_data_lr_height[i];
            }
        }
        //****厚み実測から前カーブを求める*****★これは thickDataReceiveSequence() でもやっているので、後でまとめること★
        for ( int i = 0; i < DATA_LEN ;i++ ) {
            //float theta = 2 * Pi * i / DATA_LEN;
            //	x0, y0, z0 : 入力の値
            float x0 = (float)shapeR[i] * toolPath::mySin( i );
            float y0 = (float)shapeR[i] * toolPath::myCos( i );
            float z0 = (float)frontZ[i];
            xdata_c[i]=x0;
            ydata_c[i]=y0;
            zdata_c[i]=z0;
        }
        CalcCurve(xdata_c, ydata_c, zdata_c, &xg, &yg, &zg, &r); //前カーブを求める
        double frontC =(1.523-1) * 1000000 / (double)r;
        qDebug() << "Front Curve(with thickness trace):" << QString::number(frontC, 'f', 2);
        frontCurve = frontC;

        //****厚み実測から後ろカーブを求める***** ★これは thickDataReceiveSequence() でもやっているので、後でまとめること★
        for ( int i = 0; i < DATA_LEN ;i++ ) {
            //float theta = 2 * Pi * i / DATA_LEN;
            //	x0, y0, z0 : 入力の値
            float x0 = (float)shapeR[i] * toolPath::mySin( i );
            float y0 = (float)shapeR[i] * toolPath::myCos( i );
            float z0 = (float)rearZ[i] - centerThickness; //中心厚みは０にして計算すること
            xdata_c[i]=x0;
            ydata_c[i]=y0;
            zdata_c[i]=z0;
        }
        CalcCurve(xdata_c,ydata_c,zdata_c,&xg,&yg,&zg,&r); //後ろカーブを求める
        double rearC =(1.523-1) * 1000000 / (double)r;
        qDebug() << "Rear Curve(with thickness trace):" << QString::number(rearC, 'f', 2);
        rearCurve = rearC;
    }
    //★計算準拠 前/後★
    else
    {
        // "前面"高さを求める（ゼロオフセットなし）
        calcLensHeight(frontCurve, DATA_LEN, shapeR, frontZ, false);

        // "後ろ"高さ求める
        if (cylDioptre == 0.0) {
            // レンズ後面高さを求める（ゼロオフセットなし） // Calculate the lens rear height (without zero offset)
            calcLensHeight(rearCurve, DATA_LEN, shapeR, rearZ, false);
        } else {
            // C度数付きのレンズ後面高さ計算 //Calculate the lens rear height with C dioptre
            // 度数 ＝ 前カーブ - 後カーブ / Dioptre = Front curve - Rear curve
            calcRearHeightWithCyl(-rearCurve, cylDioptre, cylAxis, DATA_LEN, shapeR, rearZ); //ashida RCはマイナスにすること
        }
        // "後面"高さに中心厚みをプラスする //Add center thickness to the lens rear height
        for (int i = 0; i < DATA_LEN; ++i) {
            rearZ[i] = rearZ[i] + centerThickness;
        }
    }

    { //旧実装
    // //★実測準拠★（後ろエッジ）
    // if ((thicknessBasedByManual_R && Global::lensSide == Side::Right) ||
    //     (thicknessBasedByManual_L && Global::lensSide == Side::Left ))
    // {
    //     //描画用Zに代入する
    //     for(int i = 0; i < DATA_LEN; ++i)
    //     {
    //         if(Global::lensSide == Side::Right){
    //             rearZ[i] =  (int)thickness_data_rr_height[i];
    //         }
    //         else{
    //             rearZ[i] =  (int)thickness_data_lr_height[i];
    //         }
    //     }
    //     //****厚み実測から後ろカーブを求める***** ★これは thickDataReceiveSequence() でもやっているので、後でまとめること★
    //     for ( int i = 0; i < DATA_LEN ;i++ ) {
    //         //float theta = 2 * Pi * i / DATA_LEN;
    //         //	x0, y0, z0 : 入力の値
    //         float x0 = (float)shapeR[i] * toolPath::mySin( i );
    //         float y0 = (float)shapeR[i] * toolPath::myCos( i );
    //         float z0 = (float)rearZ[i] - centerThickness; //中心厚みは０にして計算すること
    //         xdata_c[i]=x0;
    //         ydata_c[i]=y0;
    //         zdata_c[i]=z0;
    //     }
    //     CalcCurve(xdata_c,ydata_c,zdata_c,&xg,&yg,&zg,&r); //後ろカーブを求める
    //     double rearC =(1.523-1) * 1000000 / (double)r;
    //     qDebug() << "Rear Curve(with thickness trace):" << QString::number(rearC, 'f', 2);
    //     rearCurve = rearC;
    // }
    //★計算準拠★（後ろエッジ）
    // else
    // {
    //     if (cylDioptre == 0.0) {
    //         // レンズ後面高さを求める（ゼロオフセットなし） // Calculate the lens rear height (without zero offset)
    //         calcLensHeight(rearCurve, DATA_LEN, shapeR, rearZ, false);
    //     } else {
    //         // C度数付きのレンズ後面高さ計算 //Calculate the lens rear height with C dioptre
    //         // 度数 ＝ 前カーブ - 後カーブ / Dioptre = Front curve - Rear curve
    //         calcRearHeightWithCyl(-rearCurve, cylDioptre, cylAxis, DATA_LEN, shapeR, rearZ); //ashida RCはマイナスにすること
    //     }
    //     // レンズ後面高さに中心厚みをプラスする //Add center thickness to the lens rear height
    //     for (int i = 0; i < DATA_LEN; ++i) {
    //         rearZ[i] = rearZ[i] + centerThickness;
    //     }
    // }
    }

    //テンポラリメモリを開放
    delete[] xdata_c;
    delete[] ydata_c;
    delete[] zdata_c;
    sphericDioptre = frontCurve - rearCurve; //ここで度数が決まる

    // ヤゲンの計算
    {
        if (bevelCurve >= 0.0) {
            calcLensHeight(bevelCurve, DATA_LEN, shapeR, frameZ, true);
        }
        else {
            for (int i = 0; i < DATA_LEN; ++i) {
                frameZ[i] = (frontZ[i] + rearZ[i]) / 2;
                bevelZ[i] = frameZ[i];
            }
        }

        if (bevelCurve < 0.0) {
            // 中心
            bevelPos_Top = 0.0;
        }
        else {
            bool minusLens = frontCurve < rearCurve;
            int idxRef = 0;
            int refThi = rearZ[0] - frontZ[0];
            for (int i = 1; i < DATA_LEN; ++i) {
                int thi = rearZ[i] - frontZ[i];
                if (minusLens ? (thi < refThi) : (thi > refThi)) {
                    refThi = thi;
                    idxRef = i;
                }
            }
            bevelPos_Top = bevelPosEdge + (double)frontZ[idxRef] / 1000.0;
        }
    }
    initCurveData(); //3D描画データの初期化 ここだけでOK

    // ヤゲンの時
    if (endShape == BevelShape) {
        //frameZ[] でヤゲン形状（ゼロオフセット）を、 bevelPos_Top でヤゲンの高さ（全体の底上げ）を決める
        //★コバが小さいときは、コバ中心にヤゲンを立てるため、frameZは全周にわたってコバの中心にして、レンズ前頂点からの距離を渡す、その時 bevelPos_Top はゼロにしている
        //★その処理は LensEditor3D::updateBevel()でやっている
        generateEdgesOfBevelLens(shapeR, frameZ, (int)(bevelPos_Top * 1000.0), bevelAngle);
        // ヤゲン時、前面の稜線データ作成 / Bevel front edge data creation
        generateFrontCurvesOfBevelLens(shapeR, frontZ);
        // ヤゲン時、後面の稜線データ作成 / Bevel rear edge data creation
        generateRearCurvesOfBevelLens(shapeR, rearZ, centerThickness);

        modifySurfaceData();
    }
    // 平レンズの時
    else if (endShape == FlatShape) {
        // 平の時、端面データ作成 ★☆★☆★☆これも改造すること★☆★☆★☆
        generateEdgesOfFlatLens(shapeR, frameZ, frontZ, rearZ, (int)(bevelPos_Top * 1000.0));
        // 平の時、前稜線データ作成 / Flat front edge data creation
        generateFrontCurvesOfFlatLens(shapeR, frontZ);
        // 平の時、後ろ稜線データ作成 / Flat rear edge data creation
        generateRearCurvesOfFlatLens(shapeR, rearZ, centerThickness); // 後エッジ高さ＞中心厚 ならプラスレンズとする
    }

    findSurfaceThickness();
    // 端面の頂点データ作成 / Generate data of front surpace's vertices
    generateSurfaceVertices();
    generateSurfaceNormalVecs();
    generateEndFaceColors();
    // 前面稜線の頂点データ作成
    generateFrontCurveVertices();
    generateFrontCurveColors();
    generateFrontCurveNormalVecs();
    // 後面稜線の頂点データ作成
    generateRearCurveVertices();
    generateRearCurveColors();
    generateRearCurveNormalVecs();
}

// /// \brief このファンクションはapplyBevelParamToPreview()で使っていたが不要と思ったので削除した
// /// \param ratio
// /// \param newBevelPos レンズ前エッジからの距離
// ///
// void LensDataHandler3D::updateBevel(int ratio, int newBevelPos)
// {
//     //★★★bevelPosに代入するときはレンズ頂点からの距離にすること★★★
//     bevelPos_Top += newBevelPos;    //差分を調整
//     //UIで設定されたカーブをそのまま使う ui->edit_manual_input->setText(STR(DATA_3D->bevelCurve));
//     //bevelCurve = bevelCurve; //これは意味がない
//     // qDebug() << "*****Yagen Curve:" << QString::number(bevelCurve, 'f', 2)
//     //          << "bevelPos_Top:" << bevelPos_Top <<"frontZ:" << DATA_3D->frontZ[DATA_3D->idxMinThickness];
//     modifyLensData();
// }

///
/// \brief 2Dプロフィール画面用のデータを作成
/// \param idx
/// \return
///
QPair<QPair<QVector<double>, QVector<double>>, int> LensDataHandler3D::getProfileData(int idx)
{
    QPair<QVector<double>, QVector<double>> profileData; // first: z values, second: radius values
    int cntRear = 0;
    //  int idxD = idx;
    // VCA座標ポイントを描画座標系ポイントに変換している ashida
    idx = (DATA_LEN / 4 * 5 - idx) % DATA_LEN;

    // //////////ashida//////
    // int rt = rearZ[idx];
    // int ft = frontZ[idx];
    // int yt = frameZ[idx] + centerThickness + bevelPos_Top;
    // int kobaT = rt - ft;
    // int yagenT = yt - ft;
    // qDebug() << "V_P:" << idxD << "D_P:" << idx << "K_T:" << kobaT << "Y_T:" << yagenT;
    // //////////////////////

    int nearCnt = 10;

    for (int i = 0; i < FRONT_ROUND / 4; i++) {
        if (rearSurfaceCurveZs[idx][i] == -999)
            break;
        cntRear++;
    }
    if(cntRear < nearCnt){
        nearCnt = cntRear;
    }
    //Rの変化が4mmより大きかったら nearCnt を1にする
    int rMin = 99000;
    int rMax = 0;
    for (int i = cntRear - nearCnt; i < cntRear; i++) {
        int r = (int)(hypot(rearSurfaceCurveXs[idx][i], rearSurfaceCurveYs[idx][i]));
        if(r < rMin) rMin = r;
        if(r > rMax) rMax = r;
    }
    if(rMax - rMin > 600 * nearCnt){
        nearCnt = 1;
        //    qDebug() << "3mm over:" << rMax - rMin;
    }
    ///ここまで
    int i1 = 0;
    int i2 = 0;
    int i3 = 0;
    // Add 5 points nearest from rear edge.
    // 裏面の座標をアペンド
    for (int i = cntRear - nearCnt; i < cntRear; i++) {
        int z = 0, r = 0;
        int _z = rearSurfaceCurveZs[idx][i];
        int _r = (int)(hypot(rearSurfaceCurveXs[idx][i], rearSurfaceCurveYs[idx][i]));
        if (_z == -999){
            // continue;  必ず nearCnt だけ回す
        }
        else{
            z = _z;
            r = _r;
        }
        profileData.first.append(r);
        profileData.second.append(z);
        ++i1;
    }
    //nearCnt = 1ときは、裏面が表示されないので、R=-3mmまで表示する
    if(nearCnt == 1){
        profileData.first[0] = profileData.first[0] - 3000;
    }

    // Add profile elements' points at this section
    // 端面の座標をアペンド 8固定
    for (int i = ELEM_FRONT; i <= ELEM_REAR; i++) {
        profileData.first.append(elemRs[idx][i]);
        profileData.second.append(elemZs[idx][i]);
        ++i2;
    }

    // Add proper count of points nearest from front edge.
    // 表面の座標をアペンド
    int minRearRadius = profileData.first[0];
    for (int i = FRONT_ROUND / 4 - 1; i >= 0; i--) {
        int z = frontSurfaceCurveZs[idx][i];
        if (z == -999){
            continue;
        }
        int r = (int)(hypot(frontSurfaceCurveXs[idx][i], frontSurfaceCurveYs[idx][i]));
        if (r <= minRearRadius) break;
        profileData.first.append(r);
        profileData.second.append(z);
        ++i3;
        if(nearCnt == 1) break; //裏面が１個のときは表面も１個にする @@@
    }
    //  qDebug()  << "Rear:" << i1<< "Edge:" << i2 << "Front:" << i3 << "Total:" << i1+i2+i3;

    profileData.first[profileData.first.size() - 1] = minRearRadius;

    return {profileData, nearCnt};
}



// 3D アフィン変換　（平行移動には対応していない）
// http://www.geocities.co.jp/SiliconValley-Bay/4543/Rubic/Mathematics/Mathematics-3.html
void affine3d(double inp[3], double outp[3], AXIS_3D axis, double theta)
{
    double a, b, c, d, e, f, g, h, i;

    if (axis == X_AXIS) {
        a = 1;
        b = 0;
        c = 0;
        d = 0;
        e = cos(theta);
        f = sin(theta);
        g = 0;
        h = -sin(theta);
        i = cos(theta);
    } else if (axis == Y_AXIS) {
        a = cos(theta);
        b = 0;
        c = -sin(theta);
        d = 0;
        e = 1;
        f = 0;
        g = sin(theta);
        h = 0;
        i = cos(theta);
    } else if (axis == Z_AXIS) {
        a = cos(theta);
        b = sin(theta);
        c = 0;
        d = -sin(theta);
        e = cos(theta);
        f = 0;
        g = 0;
        h = 0;
        i = 1;
    } else {
       // printf("affine3d Error!!");
    }
    outp[0] = a * inp[0] + d * inp[1] + g * inp[2];
    outp[1] = b * inp[0] + e * inp[1] + h * inp[2];
    outp[2] = c * inp[0] + f * inp[1] + i * inp[2];
}

// 法線を計算する
int calculateNormal(float p1[3], float p2[3], float p3[3], float n[3])
{
    float v1[3], v2[3], cross[3];
    float length;

    //Z_OFFSETが正ならZを反転する　※効果なし
    // if(Z_OFFSET > 0){
    //	 p1[2]= p1[2]*-1.0;
    //	 p2[2]= p2[2]*-1.0;
    //	 p3[2]= p3[2]*-1.0;
    // }

    /* v1 = p1 - p2を求める */
    for (int i = 0; i < 3; i++) {
        v1[i] = p1[i] - p2[i];
    }

    /* v2 = p3 - p2を求める */
    for (int i = 0; i < 3; i++) {
        v2[i] = p3[i] - p2[i];
    }

    /* 外積v2×v1（= cross）を求める */
    for (int i = 0; i < 3; i++) {
        cross[i] = v2[(i + 1) % 3] * v1[(i + 2) % 3] - v2[(i + 2) % 3] * v1[(i + 1) % 3];
    }

    /* 外積v2×v1の長さ|v2×v1|（= length）を求める */
    length = sqrtf(cross[0] * cross[0] + cross[1] * cross[1] + cross[2] * cross[2]);

    /* 長さ|v2×v1|が0のときは法線ベクトルは求められない */
    if (length == 0.0f) {
        return 0;
    }

    /* 外積v2×v1を長さ|v2×v1|で割って法線ベクトルnを求める */
    for (int i = 0; i < 3; i++) {
        n[i] = cross[i] / length;
    }
    return 1;
}

#if true
//
//逆行列を求める 4 X 4
//
void minverse4_4(double a[4][4],double inv_a[4][4])
{
    double buf; //一時的なデータを蓄える
    int i,j,k; //カウンタ
    int n=4;  //配列の次数

    //単位行列を作る
    for(i=0;i<n;i++){
        for(j=0;j<n;j++){
            inv_a[i][j]=(i==j)?1.0:0.0;
        }
    }
    //掃き出し法
    for(i=0;i<n;i++){
        buf=1/a[i][i];
        for(j=0;j<n;j++){
            a[i][j]*=buf;
            inv_a[i][j]*=buf;
        }
        for(j=0;j<n;j++){
            if(i!=j){
                buf=a[j][i];
                for(k=0;k<n;k++){
                    a[j][k]-=a[i][k]*buf;
                    inv_a[j][k]-=inv_a[i][k]*buf;
                }
            }
        }
    }
}

//
// 球面の点(1000)から球の原点と半径を求める
//	xdata_c[],ydada[],zdata_c[]	:極座標
//	xg,yg,zg,r				:仮想球の原点と半径
void CalcCurve(int xdata_cc[],int ydata_cc[],int zdata_cc[],int *xg,int *yg,int *zg,int *r)
{
    int	i,j,k;
    int	d;
    long long e1=0,e2=0,e3=0,e4=0;
    long long f1=0,f2=0,f3=0,f4=0;
    long long g1=0,g2=0,g3=0,g4=0;
    long long i1=0,i2=0,i3=0,i4=0;
    double matrix_i[4];
    double matrix_j[4];
    double tbla[4][4];
    double tblb[4][4];
    double	xx,yy,zz,rr_tmp,rr;
    static long long	sumsq[1000];

    for(i=0;i<1000;++i){
        // 計算D
        sumsq[i]=xdata_cc[i]*xdata_cc[i]+ydata_cc[i]*ydata_cc[i]+zdata_cc[i]*zdata_cc[i];
        // E1列の計算
        e1 += xdata_cc[i]*xdata_cc[i];
        // E2列の計算
        e2 += ydata_cc[i]*xdata_cc[i];
        // E3列の計算
        e3 += zdata_cc[i]*xdata_cc[i];
        // E4列の計算
        e4 += xdata_cc[i];
        // F1列の計算
        f1 += xdata_cc[i]*ydata_cc[i];
        // F2列の計算
        f2 += ydata_cc[i]*ydata_cc[i];
        // F3列の計算
        f3 += zdata_cc[i]*ydata_cc[i];
        // F4列の計算
        f4 += ydata_cc[i];
        // G1列の計算
        g1 += xdata_cc[i]*zdata_cc[i];
        // G2列の計算
        g2 += ydata_cc[i]*zdata_cc[i];
        // G3列の計算
        g3 += zdata_cc[i]*zdata_cc[i];
        // G4列の計算
        g4 += zdata_cc[i];
        // I1列の計算
        i1 -= xdata_cc[i]*sumsq[i];
        // I2列の計算
        i2 -= ydata_cc[i]*sumsq[i];
        // I3列の計算
        i3 -= zdata_cc[i]*sumsq[i];
        // I4列の計算
        i4 -= sumsq[i];
    }
    matrix_i[0]=i1;
    matrix_i[1]=i2;
    matrix_i[2]=i3;
    matrix_i[3]=i4;
    // E
    tbla[0][0]=(double)e1;
    tbla[1][0]=(double)e2;
    tbla[2][0]=(double)e3;
    tbla[3][0]=(double)e4;
    // F
    tbla[0][1]=(double)f1;
    tbla[1][1]=(double)f2;
    tbla[2][1]=(double)f3;
    tbla[3][1]=(double)f4;
    // G
    tbla[0][2]=(double)g1;
    tbla[1][2]=(double)g2;
    tbla[2][2]=(double)g3;
    tbla[3][2]=(double)g4;
    // H
    tbla[0][3]=(double)e4;
    tbla[1][3]=(double)f4;
    tbla[2][3]=(double)g4;
    tbla[3][3]=(double)3200;
    //逆行列を作る
    minverse4_4(tbla,tblb);
    //行列の積を求める
    for (i = 0; i < 4; i++) {
        matrix_j[i] = 0;
        for (j = 0; j < 4; j++) {
            matrix_j[i] += tblb[i][j] * matrix_i[j];
        }
    }
    xx = -matrix_j[0]/2;
    yy = -matrix_j[1]/2;
    zz = -matrix_j[2]/2;
    rr_tmp=((matrix_j[0]*matrix_j[0] +
               matrix_j[1]*matrix_j[1] +
               matrix_j[2]*matrix_j[2] ) / 4 - matrix_j[3]);
    rr=pow(rr_tmp,0.5);
    //	cov=(1.523-1)*1000000/rr;
    // 戻り値作成
    *xg=(int)xx;
    *yg=(int)yy;
    *zg=(int)zz;
    if(zz < 0) rr *= -1;    //マイナスカーブに対応
    *r= (int)rr;
}
#endif
