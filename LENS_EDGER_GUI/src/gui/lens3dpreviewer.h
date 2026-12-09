//
// copyright 2018 Palestine Polytechnic Univeristy
//
// This software can be used and/or modified for academich use as long as
// this commented part is listed
//
// Last modified by: Zein Salah, on 23.04.2024
//

#pragma once

#include <QOpenGLWidget>
#include "../utils/lensdatahandler3d.h"

class Lens3DPreviewer : public QOpenGLWidget
{
    Q_OBJECT

public:
    enum Edit_Mode
    {
        Edit_SelectMode, // モード選択中…// Selecting mode...
        //	Edit_EndShape,	//端面形状（ヤゲン、平、溝）// End shape (bevel, flat, groove)
        Edit_CenterThickness, // レンズ中心厚み //Lens center thickness
        Edit_BevelPos,
        Edit_BevelCurve,
        Edit_FrontCurve,
        Edit_RearCurve,
        Edit_BevelAngle,
        Edit_BevelTiltX,
        Edit_BevelTiltY,
        Edit_CylDioptre,
        Edit_CylAx,
        Edit_Dioptre,
        Edit_Other
    };

    Lens3DPreviewer(QWidget *parent = 0);
    ~Lens3DPreviewer();

    void updatePreviewData();
    void updateBevelType(const QString &);
    void updateSafetyBevelType(const int, const QString);

    void setFOVY(double fovy = 20);
    void initStatus();

signals:
    void updateZAngle(double angle);

private:
    void draw(void);
    void drawXYZ(void);
    void drawAX(double ax);
    void myPrintf(int x, int y, const char *aFmt, ...);
    void drawToolPoint(int p);
    void DrawQuadricObj(int p);
    void initLight(void);

    void updatePerspective(int width, int height);

protected:
    void resizeGL(int w, int h) override;
    void paintGL() override;
    void paintEvent(QPaintEvent *event) override;

    void keyPressEvent(QKeyEvent *event) override;

    void mouseReleaseEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;    

private:

    // レンズ表示パラメータ / Lens Display Parameters
    Edit_Mode EditMode = Edit_SelectMode;

    int CenterButton = 0; // ボタンの状態
    int DemoMode = 0;     // 0:手動で動かす、1:自動で回る、2: ??? //0: Move manually, 1: Rotate automatically, 2: ???
    int seletectedTool = 0;

    float angleX = 0.0, angleY = 0.0, angleZ = 0.0;

    float gZoom = 4.4f;
    int gYaw = 0, gPitch = 0, gYyw = 0;
    int gMouseX, gMouseY;
    int xxM = 0, yyM = 0;
    float gCenterX = 0.f, gCenterY = 0.f;
    bool notRButtonClicked = true;
    Qt::MouseButton curMouseButton = Qt::MouseButton::NoButton;

    // gluオブジェクト 円柱 / Quadric Object
    GLUquadricObj *quadric = NULL;

    // Perspective angle of viewport in OpenGL
    double fOVY = 20;

    double lastZAngle = 0;
};
