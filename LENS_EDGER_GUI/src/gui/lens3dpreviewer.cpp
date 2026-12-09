#include <cmath>

#include <GL/freeglut.h>
#include <QMouseEvent>
#include <QDebug>
#include <QPainter>
#include <QFile>

#include "lens3dpreviewer.h"

#include "../utils/lensdatahandler3d.h"
#include "../utils/lensdatahandler.h"
#include "../mecha/mecha.h"

Lens3DPreviewer::Lens3DPreviewer(QWidget *parent) : QOpenGLWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);

    // Enable multisample anti-aliasing by Raphael
    QSurfaceFormat format = QSurfaceFormat::defaultFormat();
    format.setSamples(4); // 4x multisampling
    setFormat(format);
}

Lens3DPreviewer::~Lens3DPreviewer()
{
    if (quadric != NULL) gluDeleteQuadric(quadric);
}

void Lens3DPreviewer::paintEvent(QPaintEvent *event)
{
    QPainter painter(this);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(Qt::red, 1));
    //painter.drawRect(rect());

    QOpenGLWidget::paintEvent(event);
}

void Lens3DPreviewer::paintGL()
{
    initLight();
    static float angle = 0.0;
    int viewW = width();
    int viewH = height();
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();

    // Enable anti-aliasing by Raphael
    glEnable(GL_MULTISAMPLE);

    // Get optical center from LensDataHandler3D
    float ocX = DATA_3D->opticalCenterX / SIZE_ADJ;
    float ocY = DATA_3D->opticalCenterY / SIZE_ADJ;
    float ocZ = DATA_3D->opticalCenterZ / SIZE_ADJ;

#if 0
    gluLookAt(1.0, 1.0, gZoom,  gCenterX, gCenterY, 0.0, 0.0, 1.0, 0.0);
#else
    QString widgetName = this->objectName();
    if (widgetName == "right_side_view") {
        // Right side view - looking from the right side of the lens
        gluLookAt(-5.5, ocY, ocZ, ocX, ocY, ocZ, 0.0, 0.0, 1.0);
        glRotatef(90.0, 1.f, 0.f, 0.f);
        glTranslatef(0.0f, 0.0f, 0.0f);
        // Set light position to match eye position for right side view
        //float rightLightPos[4] = {-1.0, 0.0, 2.0, 0.0};
        //glLightfv(GL_LIGHT0, GL_POSITION, rightLightPos);
    } else if (widgetName == "left_side_view") {
        // Left side view - looking from the left side of the lens
        gluLookAt(5.5, ocY, ocZ, ocX, ocY, ocZ, 0.0, 0.0, 1.0);
        glRotatef(90.0, 1.f, 0.f, 0.f);
        glTranslatef(0.0f, 0.0f, 0.0f);
        // Set light position to match eye position for left side view
        //float leftLightPos[4] = {1.0, 0.0, 2.0, 0.0};
        //glLightfv(GL_LIGHT0, GL_POSITION, leftLightPos);
    } else if (widgetName == "up_side_view") {
        // Up side view - looking from the top of the lens
        gluLookAt(ocX, 5.5, ocZ,  // Eye position (looking from above)
                  ocX, ocY, ocZ,  // Look at point (center of lens)
                  0.0, 0.0, 1.0); // Up vector (Y-axis up)

        // Set light position to match eye position for up side view
        //float upLightPos[4] = {0.0, 4.8, 2.0, 1.0};
        //glLightfv(GL_LIGHT0, GL_POSITION, upLightPos);
    } else if (widgetName == "down_side_view") {
        // Down side view - looking from the bottom of the lens
        gluLookAt(ocX, -5.5, ocZ, // Eye position (looking from below)
                  ocX, ocY, ocZ,  // Look at point (center of lens)
                  0.0, 0.0, 1.0); // Up vector (Y-axis up)
        glRotatef(180.0, 0.f, 1.f, 0.f);
        // Set light position to match eye position for down side view
        //float downLightPos[4] = {0.0, -4.8, 2.0, 1.0};
        //glLightfv(GL_LIGHT0, GL_POSITION, downLightPos);
    } else if (widgetName == "perspective_3d_view") {
        // Changed by Raphael
        // Fix x/y axis and rotate only z axis
        // Up side view - looking from the top of the lens
        gluLookAt(ocX, -5.5, ocZ,  // Eye position (looking from above)
                  ocX, ocY, ocZ,  // Look at point (center of lens)
                  0.0, 0.0, 1.0); // Up vector (Y-axis up)
        glRotatef(180.0, 0.f, 1.f, 0.f);
        glRotatef(angleZ, 0.0, 0.f, 0.1f);

        // Set light position to match eye position for up side view
        float downLightPos[4] = {0.0, -4.8, 2.0, 1.0};
        glLightfv(GL_LIGHT0, GL_POSITION, downLightPos);
    }
#endif
    // 材質設定と描画 // Set material
    glPushMatrix();

    // Translate to optical center, rotate, then translate back
    glTranslatef(ocX, ocY, ocZ);

    // 全体を回す / Rotate whole
    if (DemoMode == 0) {
        //X軸制限 ashida ///
        if(gPitch > 25) gPitch = 25;
        else if(gPitch < -25) gPitch = -25;
#if 0
        glRotated(-gPitch, 1, 0, 0); // X軸
#else
        glRotated( gPitch, 1, 0, 0);  // X軸 方向を逆にした
#endif
        glRotated(gYaw, 0, 0, 1);    // Z軸
      //glRotated(gYyw, 0, 1, 0);    // Y軸
    } else if (DemoMode == 1) {
        // オリジナルはこれ / this is original
        glRotatef(float(angle), 0.f, 1.f, 0.f);
        glRotatef(float(angle + 45), 1.f, 0.f, 0.f);
        angle += 0.5;
        if (angle >= 360.0)
            angle = 0.0;
    }

    glTranslatef(-ocX, -ocY, -ocZ);

#if 0
    if(DemoMode == 2 || DemoMode == 0 )
    {
#if SIMULATOR_X_DISP
        glRotatef(+90.0f, 0.f, 1.f, 0.f);	//y軸を進める
#elif SIMULATOR_Z_DISP
        glRotatef(+90.0f, 1.f, 0.f, 0.f);	//x軸を進める
#endif
        glRotatef(float(angleX) + 90.0, 1.f, 0.f, 0.f);	//X軸
        glRotatef(float(angleZ), 0.f, 0.f, 1.f);		//Z軸
    }
#endif
    // glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, DATA_3D->goldAmb);
    // glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, DATA_3D->goldDiff);
    // glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, DATA_3D->goldSpec);
    //glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, DATA_3D->goldShin);

    draw(); // レンズ描画
    // drawXYZ();     // XYZ軸描画
    //drawAX(LENS_DATA_3D->cylAx); // 乱視軸(AX)描画

#if 0
    myPrintf(-get_ww / 2 + 20, get_wh / 2 - 20, "Bevel Offset:[%d] Bevel angle:[%.1f]", LENS_DATA_3D->yagenPosition, LENS_DATA_3D->yagenAngle);
    myPrintf(-get_ww / 2 + 20, get_wh / 2 - 40, "Frame Curve:[%s][%.1f]", "Frame Heigth", LENS_DATA_3D->yagenCurve);
    myPrintf(-get_ww / 2 + 20, get_wh / 2 - 60, "Frame BiasX:[%.2f] Frame BiasY:[%.2f]", LENS_DATA_3D->yagenBiasX, LENS_DATA_3D->yagenBiasY);
#else
    int xz = -viewW / 2 + 20;
    int yz = viewH / 2 - 0;
    // 中心厚み
    myPrintf(xz, yz -= 20, "Center Thickness : %d ms", DATA_3D->centerThickness);
    // ヤゲンスタイル
    myPrintf(xz, yz -= 20, "Edge Style : %s", DATA_3D->endShape == EndShape::BevelShape? "Bevel" : "Flat");
    // ヤゲンのタイプ / Bevel edge type
    myPrintf(xz, yz -= 20, "Bevel Edge Line : %s", DATA_3D->thicknessBasedByManual ? "Measured Height Base" : "Calculated Curve Base");
    // 前エッジのタイプ / Front edge type
    myPrintf(xz, yz -= 20, "Front Edge Line : %s", DATA_3D->thicknessBasedByManual ? "Measured Height Base" : "Calculated Curve Base");
    // 後ろエッジのタイプ / Rear edge type
    myPrintf(xz, yz -= 20, "Rear Edge Line  : %s", DATA_3D->thicknessBasedByManual ? "Measured Height Base" : "Calculated Curve Base");
    // ヤゲンカーブ
    myPrintf(xz, yz -= 20, "Bevel Curve :  %.1f", DATA_3D->bevelCurve);
    // 前カーブ
    myPrintf(xz, yz -= 20, "Front Curve :  %.1f", DATA_3D->frontCurve);
    // 後ろカーブ
    myPrintf(xz, yz -= 20, "Rear Curve  :  %.1f", DATA_3D->rearCurve);
    // ★度数★ 前カーブと後ろカーブで計算する
    myPrintf(xz, yz -= 20, "Spheric Dioptre  :  %.1f", DATA_3D->frontCurve - DATA_3D->rearCurve);
    // ヤゲン位置
    myPrintf(xz, yz -= 20, "Bevel Positon : %d mm", DATA_3D->bevelPos_Top);
    // ヤゲン位置のX傾き
    myPrintf(xz, yz -= 20, "Bevel Tilt X :  %.3f", DATA_3D->bevelTiltX);
    // ヤゲン位置のY傾き
    myPrintf(xz, yz -= 20, "Bevel Tilt Y :  %.3f", DATA_3D->bevelTiltY);
    // ヤゲン斜面カーブ
    myPrintf(xz, yz -= 20, "Bevel Angle :  %.1f", DATA_3D->bevelAngle);
    // 乱視度数
    myPrintf(xz, yz -= 20, "Cylindrical Dioptre :  %.2f", DATA_3D->cylDioptre);
    // 乱視軸数
    myPrintf(xz, yz -= 20, "Cylindrical Axis  :  %.2f", DATA_3D->cylAxis);
#endif
    glPopMatrix();  //
    glPushMatrix(); // ここからツールの描画///////////////
#if SIMULATOR_X_DISP
    glRotatef(90.0f, 0.f, 1.f, 0.f); // y軸
#elif SIMULATOR_Z_DISP
    glRotatef(+90.0f, 1.f, 0.f, 0.f); // x軸を進める
#endif

#if 0
    //ツールポイントを描画
    if(selectedTool == 0) {
        drawToolPoint(yagenP);//XYZ軸の描画
    } else {
        //円柱の描画///////
        DrawQuadricObj(yagenP);//描画
    }
#endif
    glPopMatrix(); // ここまで…//////////////////////

    // 全体を回す
    //	if(DemoMode==0){
    glPopMatrix();
//	}
#if 0 // これで文字を書けた！ << DrawString >>
    glColor4f(0.0f, 0.0f, 1.0f, 0.2f);
    glPushMatrix();
    glTranslatef(-20000.0 / SIZE_ADJ, 0.f, 0.f);//平行移動
    font->DrawStringW(0, 0, L"こんにちは OpenGLの世界!!"); //
    glPopMatrix();
    glColor3f(1.f, 1.f, 1.f);//色のリセット
#endif

    // glutSwapBuffers();
    // Restore by Raphael
    glDisable(GL_MULTISAMPLE);
}

void Lens3DPreviewer::setFOVY(double fovy)
{
    fOVY = fovy;
    updatePerspective(width(), height());
}

void Lens3DPreviewer::initStatus()
{
    gYaw = 0;
}

void Lens3DPreviewer::updatePerspective(int width, int height)
{
    glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(fOVY, double(width) / height, 0.1, 200.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

void Lens3DPreviewer::resizeGL(int width, int height)
{
    updatePerspective(width, height);
}

void Lens3DPreviewer::updatePreviewData()
{
    //    if (this->objectName() == "perspective_view") {
    //2Dプロフィール画面をタッチしたら、最小コバ幅のポイントに強制的に３D軸が移動する ashida
    if (this->objectName() == "perspective_3d_view") {
        int len2angle = int(360 * DATA_3D->idxMinThickness / DATA_LEN); //idxMinThicknessは描画座標系
        //  int idx = (((int)(-len2angle - 90) % 360) + 360) % 360;
        int idx = len2angle - 180;
        //        qDebug() << "idxMinThickness:" << DATA_3D->idxMinThickness << "gYaw:" << idx;
        gYaw = idx; //この軸角度が３Dレンズ描画に渡される
    }
    update();
}

void Lens3DPreviewer::keyPressEvent(QKeyEvent *event)
{
    QFile file("thickness.csv");

    QString sKey = event->text();
//    qDebug() << "key is " << sKey;
    if (sKey == "") {
        int key = event->key();
        // ヤゲンカーブを正面に直角で表示する
        switch (key) {
        case GLUT_KEY_UP:
            gYyw += 2.5;
            //	printf("[↑]が押されました@ (%d, %d)\n",x,y);
            break;

        case GLUT_KEY_DOWN:
            gYyw -= 2.5;
            //	printf("[↓]が押されました@ (%d, %d)\n",x,y);
            break;

        case GLUT_KEY_LEFT:
            //		printf("[←]が押されました@ (%d, %d)\n",x,y);
            angleZ += 360.0 / DATA_LEN;
            if (angleZ >= 360.0)
                angleZ = 0.0;
            break;
        case GLUT_KEY_RIGHT:
            //		printf("[→]が押されました@ (%d, %d)\n",x,y);
            angleZ -= 360.0 / DATA_LEN;
            if (angleZ < 0.0)
                angleZ = 360.0 - 360.0 / DATA_LEN;
            break;
        case GLUT_KEY_F2:
            //	printf("[F2]が押されました@ (%d, %d)\n",x,y);
            seletectedTool = 1;
            break;
        case GLUT_KEY_F3:
            //	printf("[F3]が押されました@ (%d, %d)\n", x, y);
            seletectedTool = 2;
            break;
        case GLUT_KEY_F4:
            //	printf("[F4]が押されました@ (%d, %d)\n", x, y);
            seletectedTool = 3;
            break;
        case GLUT_KEY_F5:
            //	printf("[F5]が押されました@ (%d, %d)\n", x, y);
            seletectedTool = 0;
            break;
        }
        int bevelAngleIndex = int(DATA_LEN * angleZ / 360.0);
        double bevelTheta = DATA_3D->elemAngles[bevelAngleIndex];
        angleX = bevelTheta * 180.0 / M_PI;
    } else {
        int key = event->key();
        if (key == Qt::Key_Escape) {//[ESC]キーで終わる//End with [ESC] key
            qDebug() << "Exit...";
            close();
        // #if 0
        //     } else if(key == 0x20) { //[SPACE]キーのとき/
        //         //デモモード1にならないようにした
        //         if(DemoMode==2 ) DemoMode=0;
        //         else if(DemoMode==0) DemoMode=2;
        //     }
        // #endif
        } else if (key == Qt::Key_H) {//[h]キーでHELP
            EditMode = Edit_SelectMode; // モード選択中にする//Select mode
            qDebug() << "Mode setting key";
            qDebug() << " 0: End shape"; //端面形状
            qDebug() << " 1: Center thickness"; //中心厚み
            qDebug() << " 2: Bevel position(distance from the front center of the lens)"; //ヤゲン位置（レンズ前中心からの距離）
            qDebug() << " 3: Bevel curve";
            qDebug() << " 4: Lens front curve"; //レンズ前カーブ/
            qDebug() << " 5: Lens rear curve"; //レンズ後カーブ/
            qDebug() << " 6: Bevel end curve"; //ヤゲン端面カーブ/
            qDebug() << " 7: Bevel tilt X direction"; //ヤゲン傾きX方向/
            qDebug() << " 8: Bevel tilt Y direction"; //ヤゲン傾きY方向/
            qDebug() << " q: Base of bevel position"; //ヤゲン位置のベース/
        //    qDebug() << " w: Base of lens front end position"; //レンズ前端位置のベース/
        //    qDebug() << " e: Base of lens rear end position"; //レンズ後ろ端位置のベース/
            qDebug() << " b: Base of Thickness"; //レンズ端面高さのベース/
            qDebug() << " r: Cyl Dioptre"; //乱視度数
            qDebug() << " t: Cyl Axis"; //乱視軸度
            qDebug() << " g: Make Measured thickness data in its current thickness";
            qDebug() << "ESC: ***End***";
        } else if ((key >= Qt::Key_0 && key <= Qt::Key_8) || key == Qt::Key_Q || key == Qt::Key_W || key == Qt::Key_E ||
                   key == Qt::Key_B || key == Qt::Key_R || key == Qt::Key_T || key == Qt::Key_G) {
            switch (key) {
            case Qt::Key_Q:
                DATA_3D->thicknessBasedByManual = !DATA_3D->thicknessBasedByManual;
                qDebug() << (DATA_3D->thicknessBasedByManual ?
                                 "The position of the bevel is based on the measured value" : "The position of the bevel is based on the curve value");
                break;
#if 0
            case Qt::Key_W:
                DATA_3D->frontEdgeCurveBased = !DATA_3D->frontEdgeCurveBased;
                qDebug() << (DATA_3D->frontEdgeCurveBased ?
                        "The front is CURVE Based" : "The front is MESURED Based");
                break;
            case Qt::Key_E:
                DATA_3D->rearEdgeCurveBased = !DATA_3D->rearEdgeCurveBased;
                qDebug() << (DATA_3D->rearEdgeCurveBased ?
                       "The rear is CURVE Based" : "The rear is MESURED Based");
                break;
#else
            case Qt::Key_B:
                DATA_3D->thicknessBasedByManual = !DATA_3D->thicknessBasedByManual;
                qDebug() << (DATA_3D->thicknessBasedByManual ?
                       "The Thickness is MESURED Based" : "The Thickness is CURVE Based");
                break;
#endif
            case Qt::Key_0:
                DATA_3D->endShape = (EndShape)(1 - DATA_3D->endShape);
                qDebug() << (DATA_3D->endShape == EndShape::FlatShape ? "The end face is flat" : "The end face is bevel");
                break;
            case Qt::Key_1:
                EditMode = Edit_CenterThickness;
                qDebug() << "centerThickness: " << DATA_3D->centerThickness;
                break;
            case Qt::Key_2:
                EditMode = Edit_BevelPos;
                qDebug() << "bevelPos_Top: " << DATA_3D->bevelPos_Top;
                break;
            case Qt::Key_3:
                EditMode = Edit_BevelCurve;
                qDebug() << "bevelCurve: " << DATA_3D->bevelCurve;
                break;
            case Qt::Key_4:
                EditMode = Edit_FrontCurve;
                qDebug() << "frontCurve: " << DATA_3D->frontCurve;
                break;
            case Qt::Key_5:
                EditMode = Edit_RearCurve;
                qDebug() << "rearCurve: " << DATA_3D->rearCurve;
                break;
            case Qt::Key_6:
                EditMode = Edit_BevelAngle;
                qDebug() << "Bevel angle: " << DATA_3D->bevelAngle;
                break;
            case Qt::Key_7:
                EditMode = Edit_BevelTiltX;
                qDebug() << "Bevel X-axis tilt: " << DATA_3D->bevelTiltX;
                break;
            case Qt::Key_8:
                EditMode = Edit_BevelTiltY;
                qDebug() << "Bevel Y-axis tilt: " << DATA_3D->bevelTiltY;
                break;
            case Qt::Key_R:
                EditMode = Edit_CylDioptre;
                qDebug() << "乱視度数/Astigmatism degree: " << DATA_3D->cylDioptre;
                break;
            case Qt::Key_T:
                EditMode = Edit_CylAx;
                qDebug() << "乱視軸度/Astigmatism axis degree: " << DATA_3D->cylAxis;
                break;
#if 1
            case Qt::Key_G:
                qDebug() << "Make Sample Thickness Data in DATA_3D->frontCurve:" << DATA_3D->frontCurve << "DATA_3D->rearCurve:" << DATA_3D->rearCurve; //
                int front[1000];
                int rear[1000];
                /// 前面の高さを作る
                DATA_3D->calcLensHeight(DATA_3D->frontCurve, DATA_LEN, DATA_3D->shapeR, front, false);
                /// 後面の高さを作る
                DATA_3D->calcLensHeight(DATA_3D->rearCurve, DATA_LEN, DATA_3D->shapeR, rear, false);
                //厚みサンプルデータを書く
                // QFile file("thickness.csv");
                if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
                    qDebug() << "Can not Open:" << "thickness.csv";
                    break;
                }
                QTextStream out(&file);
                for(int i = 0; i < 1000; ++i)
                {
                    //後ろ高さは中心厚みを含ませる
                    out << front[i] << "," << rear[i] + DATA_3D->centerThickness << "\n";
                    //  qDebug() << i << thickness_data_rf_height[i] << thickness_data_rr_height[i];
                }
                file.close();
                break;
#endif
            //default:
            //    qDebug() << "Error The value is invalid!!!";
            }
            qDebug() << "The setting value is increased with [d] and decreased with [c]";
            // レンズ描画データ作成
        } else if (key == Qt::Key_D) {
            switch (EditMode) {
            // case Edit_EndShape:
            //	if(endShape == 0 ) endShape = 1;
            //	break;
            case Edit_CenterThickness:
                DATA_3D->centerThickness += 500;
                qDebug() << "iscenterThickness:" << DATA_3D->centerThickness;
                break;
            case Edit_BevelPos:
                DATA_3D->bevelPos_Top += 100;
                qDebug() << "bevelPos_Top:" << DATA_3D->bevelPos_Top;
                break;
            case Edit_BevelCurve:
                DATA_3D->bevelCurve += 0.5;
                qDebug() << "bevelCurve:" << DATA_3D->bevelCurve;
                break;
            case Edit_FrontCurve:
                DATA_3D->frontCurve += 0.5;
                qDebug() << "frontCurve:" << DATA_3D->frontCurve;
                break;
            case Edit_RearCurve:
                DATA_3D->rearCurve += 0.5;
                qDebug() << "rearCurve:" << DATA_3D->rearCurve;
                break;
            case Edit_BevelAngle:
                DATA_3D->bevelAngle += 0.5;
                qDebug() << "bevelAngle:" << DATA_3D->bevelAngle;
                break;
            case Edit_BevelTiltX:
                DATA_3D->bevelTiltX +=  M_PI / 360 ;
                qDebug() << "bevelTiltX:" << DATA_3D->bevelTiltX;
                break;
            case Edit_BevelTiltY:
                DATA_3D->bevelTiltY += M_PI / 360;
                qDebug() << "bevelTiltY:" << DATA_3D->bevelTiltY;
                break;
            case Edit_CylDioptre:
                DATA_3D->cylDioptre += 0.25;
                qDebug() << "cylDioptre:" << DATA_3D->cylDioptre;
                break;
            case Edit_CylAx:
                DATA_3D->cylAxis += 30;
                qDebug() << "cylAxis:" << DATA_3D->cylAxis;
                break;

            default:
                break;
            }
        } else if (key == Qt::Key_C) {
            switch (EditMode) {
            case Edit_CenterThickness:
                DATA_3D->centerThickness -= 500;
                qDebug() << "centerThickness:" << DATA_3D->centerThickness;
                break;
            case Edit_BevelPos:
                DATA_3D->bevelPos_Top -= 100;
                qDebug() << "bevelPos_Top:" << DATA_3D->bevelPos_Top;
                break;
            case Edit_BevelCurve:
                DATA_3D->bevelCurve -= 0.5;
                qDebug() << "bevelCurve:" << DATA_3D->bevelCurve;
                break;
            case Edit_FrontCurve:
                DATA_3D->frontCurve -= 0.5;
                qDebug() << "frontCurve:" << DATA_3D->frontCurve;
                break;
            case Edit_RearCurve:
                DATA_3D->rearCurve -= 0.5;
                qDebug() << "rearCurve:" << DATA_3D->rearCurve;
                break;
            case Edit_BevelAngle:
                DATA_3D->bevelAngle -= 0.5;
                qDebug() << "bevelAngle:" << DATA_3D->bevelAngle;
                break;
            case Edit_BevelTiltX:
                DATA_3D->bevelTiltX -= 2 * M_PI / 360 * 0.5;
                qDebug() << "bevelTiltX:" << DATA_3D->bevelTiltX;
                break;
            case Edit_BevelTiltY:
                DATA_3D->bevelTiltY -= 2 * M_PI / 360 * 0.5;
                qDebug() << "bevelTiltY:" << DATA_3D->bevelTiltY;
                break;
            case Edit_CylDioptre:
                DATA_3D->cylDioptre -= 0.25;
                qDebug() << "cylDioptre:" << DATA_3D->cylDioptre;
                break;
            case Edit_CylAx:
                DATA_3D->cylAxis -= 30;
                qDebug() << "cylAxis:" << DATA_3D->cylAxis;
                break;
            default:
                break;
            }
        }
    }

    DATA_3D->modifyLensData();
    update();
}

void Lens3DPreviewer::mouseReleaseEvent(QMouseEvent *event)
{
    Q_UNUSED(event)
}

void Lens3DPreviewer::mousePressEvent(QMouseEvent *event)
{
    curMouseButton = event->button();
    int ex = event->x();
    int ey = event->y();

    if (curMouseButton == Qt::MouseButton::RightButton) {
        if (notRButtonClicked) {
            xxM = (640 / 2);
            yyM = (480 / 2);
            notRButtonClicked = false;
        }
        gMouseX = ex - xxM;
        gMouseY = ey - yyM;
    } else if (curMouseButton == Qt::MouseButton::LeftButton) {
#if 0
        gMouseX = ex - gYaw;
#else
        gMouseX = ex + gYaw;
#endif
        gMouseY = -ey - gPitch;
    }
}

void Lens3DPreviewer::mouseMoveEvent(QMouseEvent *event)
{
    static int beforY = 0;
    int ex = event->x();
    int ey = event->y();

    if (this->objectName() == "perspective_3d_view") {
        if (curMouseButton == Qt::MouseButton::RightButton) {
            xxM = ex - gMouseX;
            yyM = ey - gMouseY;
            gCenterX = +((float)(xxM) - 640 / 2.f) / (640 / 2.f);
            gCenterY = -((float)(-yyM) + 480 - 480 / 2.f) / (480 / 2.f);
        } else if (curMouseButton == Qt::MouseButton::LeftButton) {
            int newGYaw = ex - gMouseX;
            if (newGYaw != gYaw) {
#if 0
                gYaw = newGYaw;
#else
                gYaw = -newGYaw;
#endif
                emit updateZAngle(gYaw);
            }
            gPitch = -ey - gMouseY;
        } else if (curMouseButton == Qt::MouseButton::MiddleButton) {
            if (ey > beforY) {
                beforY = ey;
                gZoom = gZoom - gZoom * 0.02f;
            } else if (ey < beforY) {
                beforY = ey;
                gZoom = gZoom + gZoom * 0.02f;
            }
        }
    }
    update();
}

void Lens3DPreviewer::draw(void)
{
    // 端面
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);

    glVertexPointer(3, GL_FLOAT, 0, DATA_3D->surfaceVertices);
    glNormalPointer(GL_FLOAT, 0, DATA_3D->surfaceNormalVecs);
    glColorPointer(3, GL_FLOAT, 0, DATA_3D->surfaceColors);

    glDrawElements(GL_QUADS, ELEM_REAR * 4 * DATA_LEN, GL_UNSIGNED_INT, DATA_3D->surfaceIndices);

    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);

    // 前面カーブ
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);

    glVertexPointer(3, GL_FLOAT, 0, DATA_3D->frontCurveVertices);
    glNormalPointer(GL_FLOAT, 0, DATA_3D->frontCurveNormalVecs);
    glColorPointer(3, GL_FLOAT, 0, DATA_3D->frontCurveColors);

    glDrawElements(GL_QUADS, DATA_3D->frontCurveDataCount / 3, GL_UNSIGNED_INT, DATA_3D->frontCurveIndices);

    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);

    // 後面カーブ
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);

    glVertexPointer(3, GL_FLOAT, 0, DATA_3D->rearCurveVertices);
    glNormalPointer(GL_FLOAT, 0, DATA_3D->rearCurveNormalVecs);
    glColorPointer(3, GL_FLOAT, 0, DATA_3D->rearCurveColors);

    glDrawElements(GL_QUADS, DATA_3D->rearCurveDataCount / 3, GL_UNSIGNED_INT, DATA_3D->rearCurveIndices);

    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
}

void Lens3DPreviewer::drawXYZ(void)
{
    glBegin(GL_LINES);
    glColor3f(1.f, 0.f, 0.f); // X軸:赤
    glVertex3f(0.f, 0.f, 0.f);
    glVertex3f(1.f, 0.f, 0.f);

    glColor3f(0.f, 1.f, 0.f); // Y軸:緑
    glVertex3f(0.f, 0.f, 0.f);
    glVertex3f(0.f, 1.f, 0.f);

    glColor3f(0.f, 0.f, 1.f); // Z軸:青
    glVertex3f(0.f, 0.f, -1.f);
    glVertex3f(0.f, 0.f, 1.f);
    glEnd();
    //"X軸"、"Y軸"を書く
    glColor4f(1.f, 0.f, 0.f, 0.2f); // 赤
    // font->DrawStringW(new RenderWidget(), 1, 0, "X-axis");
    glColor4f(0.f, 1.f, 0.f, 0.2f); // 緑
    // font->DrawStringW(new RenderWidget(), 0, 1, "Y-axis");

    //"表面"、"裏面"を書く
    glColor4f(0.f, 0.f, 0.f, 0.2f); // 黒
    glPushMatrix();
    glTranslatef(0.f, 0.f, +2000.0 / SIZE_ADJ); // 上に2mm移動
    // font->DrawStringW(new RenderWidget(), 0, 0, "surface");
    glTranslatef(0.f, 0.f, -20000.0 / SIZE_ADJ); // 下に20mm移動
    // font->DrawStringW(new RenderWidget(), 0, 0, "back");
    glPopMatrix();

    glColor3f(1.f, 1.f, 1.f); // 色のリセット
}

void Lens3DPreviewer::drawAX(double ax)
{
    glPushMatrix(); // プッシュ
    // Z軸をAX回す
    glRotatef(ax, 0.f, 0.f, 1.f); // Z軸回す
                                  // AX軸描画
    glBegin(GL_LINES);
    glColor3f(1.f, 0.f, 0.f);                                    // 色 赤
    glVertex3f(-1.2f, 0.f, -(double)DATA_3D->centerThickness / SIZE_ADJ); // 裏面にAX軸を描画
    glVertex3f(+1.2f, 0.f, -(double)DATA_3D->centerThickness / SIZE_ADJ); // 裏面にAX軸を描画
    glEnd();
    // 文字を書く
    glColor4f(1.f, 0.f, 0.f, 0.2f); // 赤
    glPushMatrix();
    glTranslatef(1.2f, 0.f, -(double)DATA_3D->centerThickness / SIZE_ADJ); // 平行移動

    glPopMatrix();

    glColor3f(1.f, 1.f, 1.f); // 色のリセット
    glPopMatrix();            // ポップ
}

void Lens3DPreviewer::myPrintf(int x, int y, const char *aFmt, ...)
{
    char buf[1024];
    va_list ap; // defined in <stdarg.h>
    glPushAttrib(GL_ENABLE_BIT);
    glDisable(GL_LIGHTING);
    glPushMatrix();
    glLoadIdentity();
    va_start(ap, aFmt);      // defined in <stdarg.h>
    vsprintf(buf, aFmt, ap); // ditto
    glColor3f(0.0f, 0.0f, 0.0f);
    glRasterPos3d(0, 0, -2);
    glBitmap(0, 0, 0, 0, (int)x, (int)y, NULL); /* adjust position */
    // for (int i = 0; i < strlen(buf); i++) {
    //     glutBitmapCharacter(GLUT_BITMAP_9_BY_15, buf[i]);
    // }
    va_end(ap);
    glPopMatrix();
    glPopAttrib();
    glColor3f(1.f, 1.f, 1.f); // 色のリセット
}

void Lens3DPreviewer::drawToolPoint(int p)
{
    glDisable(GL_LIGHTING); // 光の効果を無効にする
    glBegin(GL_LINES);
    glColor3f(1.f, 0.f, 0.f); // X軸:赤
    glVertex3f(-0.1f, -DATA_3D->surfaceTopZ[p], DATA_3D->surfaceTopY[p]);
    glVertex3f(0.1f, -DATA_3D->surfaceTopZ[p], DATA_3D->surfaceTopY[p]);

    glColor3f(0.f, 1.f, 0.f); // Y軸:緑
    glVertex3f(0.f, -0.3 - DATA_3D->surfaceTopZ[p], DATA_3D->surfaceTopY[p]);
    glVertex3f(0.f, +0.3 - DATA_3D->surfaceTopZ[p], DATA_3D->surfaceTopY[p]);

    glColor3f(0.f, 0.f, 1.f); // Z軸:青
    glVertex3f(0.f, -DATA_3D->surfaceTopZ[p], -0.1 + DATA_3D->surfaceTopY[p]);
    glVertex3f(0.f, -DATA_3D->surfaceTopZ[p], +0.1 + DATA_3D->surfaceTopY[p]);
    glEnd();
    glColor3f(1.f, 1.f, 1.f); // 色のリセット
    glEnable(GL_LIGHTING);
}

void Lens3DPreviewer::DrawQuadricObj(int p)
{
    double rr = TOOL_RADIUS, len = 5000; // um
    double teihen = 1000, takasa = 1500;

    glPushMatrix();
    glRotatef(90.0, 1.f, 0.f, 0.f);                                                    // X軸を90°傾ける
    glTranslatef(0.f, DATA_3D->surfaceTopY[p] + rr / SIZE_ADJ, DATA_3D->surfaceTopZ[p]); // 平行移動

    // ヤゲンだけ
    if (seletectedTool == 2) {
        // ヤゲン上側
        glPushMatrix();
        glTranslatef(0.f, 0.f, -takasa / SIZE_ADJ); // 平行移動
        gluQuadricOrientation(quadric, GLU_OUTSIDE);
        gluCylinder(quadric, (rr + teihen) / SIZE_ADJ, rr / SIZE_ADJ, takasa / SIZE_ADJ, 30, 5); // 変数、底面半径、上面半径、高さ、経の分割数、高さの分割数
        glPopMatrix();
        // ヤゲン下側
        glPushMatrix();
        gluQuadricOrientation(quadric, GLU_OUTSIDE);
        gluCylinder(quadric, rr / SIZE_ADJ, (rr + teihen) / SIZE_ADJ, takasa / SIZE_ADJ, 30, 5); // 変数、底面半径、上面半径、高さ、経の分割数、高さの分割数
        glPopMatrix();
        // 下フタ
        glPushMatrix();
        glTranslatef(0.f, 0.f, takasa / SIZE_ADJ);                     // 高さ分平行移動
        gluDisk(quadric, 0, (rr + teihen) / SIZE_ADJ, 30, 5); // 変数、内径半径、外形半径、円周分割数、半径分割数
        glPopMatrix();
        // 上フタ(法線の向きを逆にする)
        glTranslatef(0.f, 0.f, -takasa / SIZE_ADJ); // 高さ分平行移動
        gluQuadricOrientation(quadric, GLU_INSIDE);
        gluDisk(quadric, 0, (rr + teihen) / SIZE_ADJ, 30, 5); // 変数、内径半径、外形半径、円周分割数、半径分割数
    } else if (seletectedTool == 3) { // ヤゲン頂点だけの円盤
        glDisable(GL_LIGHTING);   // 光の効果を無効にする
        glColor3f(0.f, 1.f, 0.f); // blue
        // 下フタ
        glPushMatrix();
        gluQuadricOrientation(quadric, GLU_INSIDE);
        gluDisk(quadric, 0, rr / SIZE_ADJ, 30, 5); // 変数、内径半径、外形半径、円周分割数、半径分割数
        glPopMatrix();
        // 上フタ(法線の向きを逆にする)
        gluQuadricOrientation(quadric, GLU_OUTSIDE);
        gluDisk(quadric, 0, rr / SIZE_ADJ, 30, 5); // 変数、内径半径、外形半径、円周分割数、半径分割数
        glEnable(GL_LIGHTING);
    } else if (seletectedTool == 1) { // // 実際のツール
        // ヤゲン上側
        glPushMatrix();
        glTranslatef(0.f, 0.f, -takasa / SIZE_ADJ); // 平行移動
        gluQuadricOrientation(quadric, GLU_OUTSIDE);
        gluCylinder(quadric, (rr + teihen) / SIZE_ADJ, rr / SIZE_ADJ, takasa / SIZE_ADJ, 30, 5); // 変数、底面半径、上面半径、高さ、経の分割数、高さの分割数
        // 上部円筒
        glTranslatef(0.f, 0.f, -len / SIZE_ADJ); // 平行移動
        gluQuadricOrientation(quadric, GLU_OUTSIDE);
        gluCylinder(quadric, (rr + teihen) / SIZE_ADJ, (rr + teihen) / SIZE_ADJ, len / SIZE_ADJ, 30, 5); // 変数、底面半径、上面半径、高さ、経の分割数、高さの分割数
        glPopMatrix();

        // ヤゲン下側
        glPushMatrix();
        gluQuadricOrientation(quadric, GLU_OUTSIDE);
        gluCylinder(quadric, rr / SIZE_ADJ, (rr + teihen) / SIZE_ADJ, takasa / SIZE_ADJ, 30, 5); // 変数、底面半径、上面半径、高さ、経の分割数、高さの分割数
        // 下部円筒
        glTranslatef(0.f, 0.f, takasa / SIZE_ADJ); // 平行移動
        gluQuadricOrientation(quadric, GLU_OUTSIDE);
        gluCylinder(quadric, (rr + teihen) / SIZE_ADJ, (rr + teihen) / SIZE_ADJ, len / SIZE_ADJ, 30, 5); // 変数、底面半径、上面半径、高さ、経の分割数、高さの分割数
        glPopMatrix();

        // 下（レンズ表側）フタ
        glPushMatrix();
        glTranslatef(0.f, 0.f, (takasa + len) / SIZE_ADJ);             // 高さ分平行移動
        gluDisk(quadric, 0, (rr + teihen) / SIZE_ADJ, 30, 5); // 変数、内径半径、外形半径、円周分割数、半径分割数
        glPopMatrix();
        // 上（レンズ裏側）フタ(法線の向きを逆にする)
        glPushMatrix();
        glTranslatef(0.f, 0.f, -(takasa + len) / SIZE_ADJ); // 高さ分平行移動
        gluQuadricOrientation(quadric, GLU_INSIDE);
        gluDisk(quadric, 0, (rr + teihen) / SIZE_ADJ, 30, 5); // 変数、内径半径、外形半径、円周分割数、半径分割数
        glPopMatrix();
    }
    // 中心線
    glBegin(GL_LINES);
    glColor3f(1.f, 0.f, 0.f); // Z軸:赤
    glVertex3f(0.f, 0.f, -1.0f);
    glVertex3f(0.f, 0.f, +1.0f);
    glEnd();
    glColor3f(1.f, 1.f, 1.f); // 色のリセット

    glPopMatrix();
}

void Lens3DPreviewer::initLight(void)
{
    glClearColor(1.f, 1.f, 1.f, 1.f); // 真っ白
    // glClearColor(0.9f, 0.9f, 0.9f, 0.9f); // 少しグレー//A little gray
    glClearDepth(1.f);
    glEnable(GL_DEPTH_TEST);

    // 光源設定
    glLightfv(GL_LIGHT0, GL_AMBIENT, DATA_3D->lightAmb);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, DATA_3D->lightDiff);
    glLightfv(GL_LIGHT0, GL_SPECULAR, DATA_3D->lightSpec);
    // 光源とライティング有効化
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHTING);
    glEnable(GL_NORMALIZE); // 法線ベクトルの正規化

    // GLUquadric円柱オブジェクトの設定
    if (quadric != NULL) gluDeleteQuadric(quadric);

    quadric = gluNewQuadric();              // オブジェクト生成
    gluQuadricDrawStyle(quadric, GLU_FILL); // ポリゴン描画
    //	gluQuadricDrawStyle(quadric, GLU_LINE); //ワイヤー描画

    gluQuadricNormals(quadric, GLU_SMOOTH); // シェーディング

    // カリングする ashida
    glEnable(GL_CULL_FACE); //
    glCullFace(GL_BACK);    //

    // カラーマテリアル設定 ★これをコメントアウトすると金色になる★
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_COLOR_MATERIAL);
}

float getZRotationAngle() {
    // Get the current modelview matrix
    GLfloat modelview[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, modelview);

    // Extract the Z rotation angle (in radians) from the matrix
    float angle = atan2f(modelview[4], modelview[0]);

    // Convert to degrees if needed
    return angle * (180.0f / M_PI);
}
