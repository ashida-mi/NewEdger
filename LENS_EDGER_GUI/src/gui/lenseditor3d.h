#ifndef LENSEDITOR3D_H
#define LENSEDITOR3D_H

#include <QWidget>

#include "../global.h"

#include "numpadpopup.h"
#include "customlabel.h"
#include "../utils/utoolpath.h"

namespace Ui
{
    class Lens3DEditor;
}

class Lens3DPreviewer;

class LensEditor3D : public QWidget, public INumpadContext
{
    Q_OBJECT
public:
    explicit LensEditor3D(QWidget *parent = nullptr);

    void initStatus();
    void updateParamUI();
    void updateData();
    void update3DView();
    void changeSide(Side side);
//  void updateBevel();
    void updateBevel(double val);
    void updateBevelType(const QString &);
    void updateSafetyBevelType(int index, QString type);
    void updateOperationType();
    void changeSectionIndex();
    void updateEndFaceProfile();
    void showPerspective();
    void show4Projection();
    void showShapeEdit();
    void showShapeCompare();
    void showNumpadPopup();
    void highlightInputElement(QWidget*) override;
    void removeHighlight(QWidget *) override;
    void updateAdjustSize(double value) override;
    void onCheckThickBased(int state); //ashida テストのチェックボックス
    void checkBoxThickBasedHelp(bool); //テストのチェックボックスを他クラスからチェックするお助け関数

signals:
    void safetyBevelTypeChanged(const int, const QString&);
    void backBtnPressed();
    void frameEditBtnPressed();

private:
    void drawEndFaceProfile(int sectionIdx);
    bool eventFilter(QObject *obj, QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;	//ashida
    void wheelEvent(QWheelEvent  *event) override;		//ashida
    QSettings *lensSetting; //アプリの設定値を保存

//private slots:
    void onPathDataMakeTest(toolPath *obj);

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    Ui::Lens3DEditor *ui;

    QVector<Lens3DPreviewer*> openGlElements;
     NumpadPopup *numpadPopup;

    bool isGroove = false;
    bool isFlat = false;

    int curSectionIdx;
    QPair<QVector<double>, QVector<double>> points;

    QString selObjectName;    
};

#endif // LENSEDITOR3D_H
