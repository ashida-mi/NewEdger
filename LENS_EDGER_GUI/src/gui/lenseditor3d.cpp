#include "lenseditor3d.h"
#include "ui_lens_3d_editor.h"
#include "../gui/mainwindow.h"
#include "../utils/utils.h"
#include "../utils/lensdatahandler.h"
#include "../utils/lensdatahandler3d.h"
#include "../utils/mecha_action.h"
#include "../utils/utoolpath.h"   //20260105
#include "../utils/settingdb.h"
#include "toastwidget.h"

extern MainWindow* g_mainWindow;

///
/// \brief 3Dのコンストラクタ 最初に１回だけ実行される
/// \param parent
///
LensEditor3D::LensEditor3D(QWidget *parent)
    : QWidget{parent}
{
    ui = new Ui::Lens3DEditor();
    ui->setupUi(this);

    numpadPopup = new NumpadPopup(this, this);

    openGlElements = {
        ui->perspective_3d_view,
        ui->up_side_view,
        ui->down_side_view,
        ui->left_side_view,
        ui->right_side_view,
    };

    connect(this, &LensEditor3D::safetyBevelTypeChanged, this, &LensEditor3D::updateSafetyBevelType);
    connect(ui->go_next_index, &CustomLabel::mousePressed, this, &LensEditor3D::changeSectionIndex);
    connect(ui->go_prev_index, &CustomLabel::mousePressed, this, &LensEditor3D::changeSectionIndex);
    connect(ui->btn_frame_edit, &CustomLabel::mousePressed, this, &LensEditor3D::frameEditBtnPressed);
    connect(ui->btn_perspective, &CustomLabel::mousePressed, this, &LensEditor3D::showPerspective);     //レンズ断面を3Dで見られる画面
    connect(ui->btn_4_projection, &CustomLabel::mousePressed, this, &LensEditor3D::show4Projection);    //4箇所のレンズ断面を3Dで見られる画面
    connect(ui->btn_shape_edit, &CustomLabel::mousePressed, this, &LensEditor3D::showShapeEdit);        //サイズを調整する画面
    connect(ui->btn_shape_compare, &CustomLabel::mousePressed, this, &LensEditor3D::showShapeCompare);  //度数、カーブ、DIA、中心厚を入力する画面
    connect(ui->btn_right_side, &CustomLabel::mousePressed, this, [=]() { changeSide(Side::Right); sendLensSide(); }); //複数の処理を記述することができる
    connect(ui->btn_left_side, &CustomLabel::mousePressed, this, [=]() { changeSide(Side::Left); sendLensSide(); });
    connect(ui->edit_bevel_curve_ratio, &CustomLabel::mousePressed, this, &LensEditor3D::showNumpadPopup);
    connect(ui->edit_bevel_position, &CustomLabel::mousePressed, this, &LensEditor3D::showNumpadPopup);
    connect(ui->edit_bevel_pos_from_rear, &CustomLabel::mousePressed, this, &LensEditor3D::showNumpadPopup);
    ui->edit_bevel_pos_from_rear->setEnabled(false); //変更無効にする ashid
    connect(ui->edit_bevel_pos_from_front, &CustomLabel::mousePressed, this, &LensEditor3D::showNumpadPopup);
    ui->edit_bevel_pos_from_front->setEnabled(false); //変更無効にする ashida
    connect(ui->edit_bevel_curve, &CustomLabel::mousePressed, this, &LensEditor3D::showNumpadPopup);
    connect(ui->edit_groove_depth, &CustomLabel::mousePressed, this, &LensEditor3D::showNumpadPopup);
    connect(ui->edit_groove_width, &CustomLabel::mousePressed, this, &LensEditor3D::showNumpadPopup);
    connect(ui->edit_spheric_dioptre, &CustomLabel::mousePressed, this, &LensEditor3D::showNumpadPopup);
    connect(ui->edit_cyl_dioptre, &CustomLabel::mousePressed, this, &LensEditor3D::showNumpadPopup);
    connect(ui->edit_cyl_axis, &CustomLabel::mousePressed, this, &LensEditor3D::showNumpadPopup);
    connect(ui->edit_front_curve, &CustomLabel::mousePressed, this, &LensEditor3D::showNumpadPopup);
    connect(ui->edit_rear_curve, &CustomLabel::mousePressed, this, &LensEditor3D::showNumpadPopup);
    connect(ui->edit_center_thickness, &CustomLabel::mousePressed, this, &LensEditor3D::showNumpadPopup);
    connect(ui->edit_material_diameter, &CustomLabel::mousePressed, this, &LensEditor3D::showNumpadPopup);  //マテリアル径

    toolPath* toolPathInstance3d = new toolPath();
#ifdef CALC_TPATH_BUTTO_GENERAL
    //ツールパス計算ボタンが押されたとき汎用ツール計算する
    connect(ui->pushButton_CalcToolPath_CutAmount, &QPushButton::clicked, toolPathInstance3d, &toolPath::CalcToolPathGeneral);
#elif defined(CALC_TPATH_BUTTO_GLOOVE)
    //ツールパス計算ボタンが押されたとき溝ツール計算する
    connect(ui->pushButton_CalcToolPath_CutAmount, &QPushButton::clicked, toolPathInstance3d, &toolPath::CalcToolPathGloove);
#elif defined(CALC_TPATH_BUTTO_FAFETY_F)
    //ツールパス計算ボタンが押されたときFront面取りを計算する
    connect(ui->pushButton_CalcToolPath_CutAmount, &QPushButton::clicked, toolPathInstance3d, &toolPath::CalcToolPathSafetyBevelFront);
#elif defined(CALC_TPATH_BUTTO_FAFETY_R)
    //ツールパス計算ボタンが押されたときRear面取りを計算する
    connect(ui->pushButton_CalcToolPath_CutAmount, &QPushButton::clicked, toolPathInstance3d, &toolPath::CalcToolPathSafetyBevelRear);
#else
    //ツールパス計算ボタンが押されたとき粗削りツール計算する
//  connect(ui->pushButton_CalcToolPath_CutAmount, &QPushButton::clicked, toolPathInstance3d, &toolPath::CalcToolPathAndCutAmount);
    connect(ui->pushButton_CalcToolPath_CutAmount, &QPushButton::clicked, this,  [=]() { onPathDataMakeTest(toolPathInstance3d); }); //内部関数にした
#endif

    //アプリの変数を（前回保存した）システム変数(Fujipixi,LensEdger)から読み出す//////////
    lensSetting = new QSettings("Fujipixi", "LensEdger");
    //マテリアルサイズ
    DATA_3D->material_diameter = lensSetting->value("MaterialDiameter", 75.0).toDouble();
    //中心厚み
    DATA_3D->centerThickness = lensSetting->value("CenterThickness", 1500).toInt();
    //前カーブ
    DATA_3D->frontCurve = lensSetting->value("FrontCurve", 2.0).toDouble();;
    //後カーブ
    DATA_3D->rearCurve =lensSetting->value("RearCurve", 5.0).toDouble();
    //デバッグ出力
    qDebug() << "<<<<SYSTEM SETTING>>>>>>\n"
             << "materialSize:" << DATA_3D->material_diameter << "\n"
            << "centerThickness:" << DATA_3D->centerThickness << "\n"
            << "frontCurve:" << DATA_3D->frontCurve << "\n"
            << "rearCurve:" << DATA_3D->rearCurve << "\n"
            << "<<<<<<<<<<<<>>>>>>>>>>>>>\n" ;
#if false
    //**** ヤゲンのデフォルト設定 ***** 20260722
    //パラメータ名のリスト
    QList<QList<QList<QString>>> autoBevelSettingList = {
        {//プラ
            {"pl_plus_0_cmb", "pl_plus_0_bevelPosition", "pl_plus_0_maxPosition", "pl_plus_0_centerBevel", ""},     //度数が 0 ～ 5
            {"pl_plus_5_cmb", "pl_plus_5_bevelPosition", "pl_plus_5_maxPosition", "pl_plus_5_centerBevel", ""},     //度数が 5以上
            {"pl_minus_0_cmb", "pl_minus_0_bevelPosition", "pl_minus_0_maxPosition", "pl_minus_0_centerBevel", ""}, //度数が 0 ～ -5
            {"pl_minus_5_cmb", "pl_minus_5_bevelPosition", "pl_minus_5_maxPosition", "pl_minus_5_centerBevel", ""}  //度数が -5未満
        },
        { //メタル
            {"m_plus_0_cmb", "m_plus_0_bevelPosition", "m_plus_0_maxPosition", "m_plus_0_centerBevel", ""},
            {"m_plus_5_cmb", "m_plus_5_bevelPosition", "m_plus_5_maxPosition", "m_plus_5_centerBevel", ""},
            {"m_minus_0_cmb", "m_minus_0_bevelPosition", "m_minus_0_maxPosition", "m_minus_0_centerBevel", ""},
            {"m_minus_5_cmb", "m_minus_5_bevelPosition", "m_minus_5_maxPosition", "m_minus_5_centerBevel", ""}
        },
        {//溝
            {"groove_plus_0_cmb", "groove_plus_0_bevelPosition", "groove_plus_0_maxPosition", "groove_plus_0_centerBevelThinest", "groove_plus_0_centerGrooveAll"},
            {"groove_plus_5_cmb", "groove_plus_5_bevelPosition", "groove_plus_5_maxPosition", "groove_plus_5_centerBevelThinest", "groove_plus_5_centerGrooveAll"},
            {"groove_minus_0_cmb", "groove_minus_0_bevelPosition", "groove_minus_0_maxPosition", "groove_minus_0_centerBevelThinest", "groove_minus_0_centerGrooveAll"},
            {"groove_minus_5_cmb", "groove_minus_0_bevelPosition", "groove_minus_0_maxPosition", "groove_minus_5_centerBevelThinest", "groove_minus_5_centerGrooveAll"},
        }
    };
    //オペレーションタイプによって処理が変わる  "Auto"と"Semi"
    //オートの時ヤゲンカーブはデフォルト設定に従う
    double dioptre = DATA_3D->sphericDioptre; //度数
    QStringList ratioList;
    double ratioF = 0;  //F比率
    double ratioR = 0;  //R比率
    double bevelP = 0;  //コバが一番薄い場所の前エッジからの距離
    double maxP = 0;    //コバが一番厚い場所の前エッジからの距離の最大値
    double centerB = 0; //一番薄いコバの厚さがこの値以下になったらヤゲンはコバの中心に形成すること
    double centerG = 0; //コバ厚の全体平均がこの値以下ならば、溝はコバの中心に形成すること
    bool ok = false;
    int frameT = -1;
    int dioptreG = -1;
    qDebug() << "=====================================================";
    qDebug() << "operationType" << Global::operationType << "frameType" << Global::frameType << "dioptre" << dioptre;

    //オートの時
    if(Global::operationType == "Auto") {
        //プラの時
        if (Global::frameType == "Bevel-PLA") {
            frameT = 0;
        }
        //メタルの時
        else if (Global::frameType == "Bevel-Metal") {
            frameT = 1;
        }
        //溝の時
        else if (Global::frameType == "Groove") {
            frameT = 2;
        }
        //平の時
        else if (Global::frameType == "Flat") {
            frameT = -1; //対象外
        }

        //度数が 0 ～ 5
        if(dioptre >= 0.0  && dioptre <= 5.0){
            dioptreG = 0;
        }
        //度数が 5
        else if(dioptre > 5.0){
            dioptreG = 1;
        }
        //度数が 0 ～ -5
        else if(dioptre < 0.0  && dioptre >= -5.0){
            dioptreG = 2;
        }
        //度数が -5
        else if(dioptre < -5.0){
            dioptreG = 3;
        }
        //***上記の条件でヤゲンパラメータを取得する
        if(frameT >= 0 && dioptreG >= 0){
            //比率
            ratioList = SETTING_DB->get(autoBevelSettingList[frameT][dioptreG][0]).split(":");
            ratioF = ratioList.at(0).toDouble(&ok);
            ratioR = ratioList.at(1).toDouble(&ok);
            //最薄時の位置
            bevelP = SETTING_DB->get(autoBevelSettingList[frameT][dioptreG][1]).toDouble(&ok);
            //最厚時の最大値
            maxP = SETTING_DB->get(autoBevelSettingList[frameT][dioptreG][2]).toDouble(&ok);
            //最薄時の最小値
            centerB = SETTING_DB->get(autoBevelSettingList[frameT][dioptreG][3]).toDouble(&ok);
            //溝のときだけあるやつ
            if(frameT == 2){
                centerG = SETTING_DB->get(autoBevelSettingList[frameT][dioptreG][4]).toDouble(&ok);
            }
        }
        qDebug() << "ratioF" << ratioF << "ratioR" << ratioR << "bevelP" << bevelP << "maxP" << maxP << "centerB" << centerB << "centerG" << centerG;
        qDebug() << "=====================================================";
    }
    //セミオートの時
    else if(Global::operationType == "Semi") {
        //作成中…
    }
    //★"Manual"は実際はありません
    else if(Global::operationType == "Manual") {
        //ヤゲンカーブの初期値は、前カーブと同じにする 20260226
        DATA_3D->bevelCurve = DATA_3D->frontCurve;
        ui->edit_bevel_curve->setText(STRF1(DATA_3D->bevelCurve));
    }
#endif

    //テストのチェックボックスのイベント登録
    connect(ui->checkBox_ThickBase, &QCheckBox::stateChanged, this, &LensEditor3D::onCheckThickBased);

    //////このとき（2Dプロファイル）はいつもインデックス=750   不要かと思って消した ashida
	//    connect(ui->projection_2d_view, &Lens2DViewer::edgePositionSelected, this, [=](int sectionIdx) {
    //    drawEndFaceProfile(sectionIdx == -1 ? curSectionIdx : sectionIdx);
    //});

    //このとき（3Dレンズを回したとき）はそんときの角度で２Dを描く
    connect(ui->perspective_3d_view, &Lens3DPreviewer::updateZAngle, this, [=](double angle) {
#if 0   //下記はバグ
        int refinedAngle = (((int)(angle - 90) % 360) + 360) % 360;
        int sectionIdx = int(DATA_LEN * refinedAngle / 360.0);
#endif
        // int refinedAngle = (((int)(-angle - 90) % 360) + 360) % 360;
        int sectionIdx = int(DATA_LEN * ((((int)(-angle - 90) % 360) + 360) % 360) / 360.0);
        //   qDebug() << "gYaw" << angle << "sectionIdx" <<sectionIdx;
        // int len2angle = int(360 * sectionIdx / DATA_LEN);
        // int idx = (((int)(-len2angle - 90) % 360) + 360) % 360;
        // qDebug() << "idx" << idx;

        ui->perspective_2d_view->setSectionIndex(sectionIdx);   //sectionIdxはVCA座標系
        drawEndFaceProfile(sectionIdx);
    });

    //ヤゲン上下ボタンの背景透過＋枠線消去
    ui->toolButton_BevelDown->setStyleSheet("background-color: transparent; border: 1px solid gray; border-radius: 3px; padding: 1px;");
//    ui->toolButton_BevelDown->setIcon(QIcon(":/assets/images/edit_mode_arrow_down.png")); // リソースパスを使用
    ui->toolButton_BevelUp->setStyleSheet("background-color: transparent;   border: 1px solid gray; border-radius: 3px; padding: 1px;");
//    ui->toolButton_BevelUp->setIcon(QIcon(":/assets/images/edit_mode_arrow_up.png")); // リソースパスを使用
    //ヤゲン上下ボタンでヤゲンを動かす
    connect(ui->toolButton_BevelDown, &QToolButton::clicked, this, [=]() { updateBevel(-0.1); });
    connect(ui->toolButton_BevelUp,   &QToolButton::clicked, this, [=]() { updateBevel(+0.1); });

    ui->frame_4->setMinimumSize(200, 200);
    ui->frame_4->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    ui->frame_4->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    ui->horizontalLayout_9->setStretch(2, 1); 
    ui->horizontalLayout_9->setContentsMargins(0, 0, 0, 0);
    ui->verticalLayout_6->setStretch(1, 1);
    ui->end_face_profile->setMinimumSize(0, 0);
    ui->end_face_profile->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    ui->end_face_profile->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    QVBoxLayout *profileLayout = new QVBoxLayout(ui->frame_4);
    profileLayout->setContentsMargins(0, 0, 0, 0);
    profileLayout->addWidget(ui->end_face_profile);
    ui->end_face_profile->setStyleSheet("background-color: white; border: none; border-radius: 0px;");
    ui->end_face_profile->installEventFilter(this);

    initStatus();
}

///
/// \brief ボタンクリックでツールパスを作成、メカに送信するテスト
///
void LensEditor3D::onPathDataMakeTest(toolPath *instans)
{
    //「パス計算」は粗砥石の確認用: 前の加工の砥石が残っていても、必ず粗砥石で計算する（Yoshi 2026-12-08）
    //  ガラス = Glass Roughing、それ以外 = Plastic Roughing（global.cpp の砥石順序と同じ）
    Global::WheelSelect = (Global::materialType == "GL") ? WheelGlassRough : WheelPlaRough;
    qDebug() << "Path calc button: wheel" << Global::WheelSelect << "material" << Global::materialType;
    instans->CalcToolPathAndCutAmount(false); //粗削りToolPath作成
    g_mainWindow->toolPathSend();   //メカに送信
}

void LensEditor3D::initStatus()
{
    curSectionIdx = DATA_LEN * 3 / 4;    //とりあえず、750で初期化
    ui->perspective_3d_view->initStatus();
    ui->perspective_2d_view->initStatus(2);

    ui->shape_edit_view->initStatus();
    ui->projection_2d_view->initStatus();
}

void LensEditor3D::update3DView()
{
    updateData(); // 20260803 消した 復活

    updateParamUI();
    updateEndFaceProfile();
}

///
/// \brief レンズR/L選択ボタンが押されたとき AND 3D表示ボタンが押されたとき
/// \param side
///
void LensEditor3D::changeSide(Side side)
{
    qDebug() << "changeSide(" << side << ")";

    initStatus();
    DATA_2D->saveCurrentModifiedData(side);
//  updateData(); // updateEndFaceProfile()でやってるけど消せない
    updateParamUI();
#if false //削除
    //メカにShapeデータを無駄に送信しないような対策
    if(Global::lensSide != side) {
        //前回と違うsideの場合に実行する
        Global::lensSide = side;
        ShapeDataSend(); //メカにShapeデータを送信する やめる
    }
#endif
    updateEndFaceProfile();

    ui->perspective_2d_view->setDisplayMode(ShowMode::SectionMode, side);
    ui->projection_2d_view->setDisplayMode(ShowMode::SectionMode, side);
    ui->shape_edit_view->setDisplayMode(ShowMode::ShapeEditMode, side);
    ui->shape_comapre_2d_view->setDisplayMode(ShowMode::ShapeCompareMode, side);

    ui->btn_right_side->setStyleSheet(side == Side::Right ? "background: #FF4E4E; border-radius: 5px;" : "");
    ui->btn_left_side->setStyleSheet(side != Side::Right ? "background: #0096FF; border-radius: 5px;" : "");

    //周長を表示する 20251020 ashida
    if(side == Side::Right) {
        ui->circumference->setText(STRF1(DATA_2D->CIRC_R));
        ui->base_curve->setText(STRF1(DATA_2D->FCRV_R));
        ui->form_angle->setText(STRF1(DATA_2D->ZTILT_R));
    }
    else{
        ui->circumference->setText(STRF1(DATA_2D->CIRC_L));
        ui->base_curve->setText(STRF1(DATA_2D->FCRV_L));
        ui->form_angle->setText(STRF1(DATA_2D->ZTILT_L));
    }

    // bevelSettingDefault()の前にこれをやっておかないとshapeRが変化しない
    DATA_3D->setTraceData(DATA_2D->getModifiedPoints(Global::lensSide), DATA_2D->lensFrameZ);
    //ヤゲン位置のデフォルト設定
    g_mainWindow->bevelSettingDefault();

    //厚み基準のチェックボックスを変化させる
    if((DATA_3D->thicknessBasedByManual_R && Global::lensSide == Side::Right) ||
       (DATA_3D->thicknessBasedByManual_L && Global::lensSide == Side::Left)) {
      ui->checkBox_ThickBase->setChecked(Qt::Checked);
    }
    else{
        ui->checkBox_ThickBase->setChecked(Qt::Unchecked);
    }
}

/// ashida 芦田スペシャル
/// \brief マウスボタン：mousePressEvent
///
void LensEditor3D::mousePressEvent(QMouseEvent *event)
{
//    qDebug() << "LensEditor3D::mousePressEvent";

    // Qt::MouseButton curMouseButton = event->button();
    // if (curMouseButton == Qt::MouseButton::RightButton)
    // {
    //     updateBevel(-0.1);
    // } else if (curMouseButton == Qt::MouseButton::LeftButton)
    // {
    //     updateBevel(+0.1);
    // }
}

///
/// マウスホイールが使えました ashida
///
void LensEditor3D::wheelEvent(QWheelEvent  *event) //wheelEvent
{
    {
    //qDebug() << "wheelEvent";
    //     double pos = ui->edit_bevel_position->text().toDouble();
    //     int numDegrees = event->angleDelta().y() / 8 / 15;
    // //  qDebug() << "numDegrees:" << numDegrees;
    //     //上に移動したとき、、、コバ厚以上にならないこと
    //     if(numDegrees > 0 && pos >= DATA_3D->minThickness / 1000 - 0.1)
    //         return;
    //     //下に移動したとき、、、0以下にならないこと
    //     if(numDegrees < 0 && pos <= 0.01)
    //         return;
    //     pos += numDegrees * 0.1;
    //     ui->edit_bevel_position->setText(STR(pos));
    //     updateBevel();
    }
}

///
/// \brief ヤゲン位置のアップロード ☆★☆★ "bevelPos_Top" をセットしているのはここだけ ☆★☆★
/// \param val
///
void LensEditor3D::updateBevel(double val)
{
     qDebug() << "updateBevel(" << val << ")";
    //ヤゲン位置の変化がないときは、 bevelPosEdge をベースに bevelPos_Top を変更する
    if(val == 0.0)
    {
        //マイナスレンズの場合
        if(DATA_3D->frontCurve < DATA_3D->rearCurve){
            //ヤゲン位置（最薄時のレンズ前頂点からの距離）を初期化する ★[ヤゲン位置]=[ヤゲン前エッジ位置]+[前エッジの最小値]
            DATA_3D->bevelPos_Top =  DATA_3D->bevelPosEdge + (double)(DATA_3D->frontZ[DATA_3D->idxMinThickness] / 1000.0);
            //qDebug() << "///MINUS LNES///";
            // qDebug() << "bevelPos_Top=" << DATA_3D->bevelPos_Top
            //          << "bevelPosEdge+" << DATA_3D->bevelPosEdge
            //          << "front Min Z1:" << DATA_3D->frontZ[DATA_3D->idxMinThickness]
            //          << "front Min Z2:" << DATA_3D->minThicknessFZ
            //          << "(front Max Z)" << DATA_3D->frontZ[DATA_3D->idxMaxThickness];
        }
        //プラスレンズの場合
        else{
            //ヤゲン位置（レンズ前頂点からの距離）を初期化する ★[ヤゲン位置]=[ヤゲン前エッジ位置]+[前エッジの最大値]
            DATA_3D->bevelPos_Top =  DATA_3D->bevelPosEdge + (double)(DATA_3D->frontZ[DATA_3D->idxMaxThickness] / 1000.0);
            //qDebug() << "///PULS LNES///";
            // qDebug() << "bevelPos_Top=" << DATA_3D->bevelPos_Top
            //          << "bevelPosEdge+" << DATA_3D->bevelPosEdge
            //          << "front Max Z1:" << DATA_3D->frontZ[DATA_3D->idxMaxThickness]
            //          << "front Max Z2:" << DATA_3D->maxThicknessFZ
            //          << "(front Min Z)" << DATA_3D->frontZ[DATA_3D->idxMinThickness];
        }
        //★☆★☆bevelCurve が<0 ならframeZ[]は中心部高さを含んでいるので、、、★☆★☆
        if(DATA_3D->bevelCurve < 0.0){
            DATA_3D->bevelPos_Top = 0; //、、、 modifyLensData() に渡す bevelPos_Top はゼロにする
            ++Global::refreshCounter; //modifyLensData()がスルーされないように書き換えフラグを更新する
            qDebug() << " The center of the edge";
        }
    }
    //ヤゲン位置の変化があるときは、bevelPos_Top をベースに bevelPosEdge を変更する
    else{
        DATA_3D->bevelPosEdge += val;
        //★★★bevelPosに代入するときはレンズ頂点からの距離にすること★★★
        DATA_3D->bevelPos_Top += val;    //差分を調整
        if (false){
            //マイナスレンズの場合
            if(DATA_3D->frontCurve < DATA_3D->rearCurve){
                //qDebug() << "===MINUS LNES===";
                // qDebug() << "bevelPosEdge=" << DATA_3D->bevelPosEdge
                //          << "bevelPos_Top-" << DATA_3D->bevelPos_Top
                //          << "front Min Z1:" << DATA_3D->frontZ[DATA_3D->idxMinThickness]
                //          << "front Min Z2:" << DATA_3D->minThicknessFZ
                //          << "(front Max Z)" << DATA_3D->frontZ[DATA_3D->idxMaxThickness];
            }
            //プラスレンズの場合
            else{
                //qDebug() << "===PULS LNES===";
                // qDebug() << "bevelPosEdge=" << DATA_3D->bevelPosEdge
                //          << "bevelPos_Top-" << DATA_3D->bevelPos_Top
                //          << "front Max Z1:" << DATA_3D->frontZ[DATA_3D->idxMaxThickness]
                //          << "front Max Z2:" << DATA_3D->maxThicknessFZ
                //          << "(front Min Z)" << DATA_3D->frontZ[DATA_3D->idxMinThickness];
            }
        }
    }

    // // 3D描画用の端面、稜線を作成 消してみた  20260730
    DATA_3D->modifyLensData(); //ヤゲン形状は frameZ[],ヤゲン高さを決めているのは bevelPos_Top

    //LensEditor3D::updateAdjustSize(double value) で bevelCurve が変更する
    ui->edit_bevel_curve->setText(STRF1(DATA_3D->bevelCurve));

    //これ何してる？
    for(Lens3DPreviewer* targetPreviewer: this->openGlElements) {
        targetPreviewer->update();
    }
    updateEndFaceProfile();

    //削除20260723
    //ここで bevelPosEdge （メカに渡すヤゲン位置）を変更 ★ここに移動★
    // //2Dプロファイルのヤゲン位置の表示を数値にして bevelPosEdge に設定する
    // DATA_3D->bevelPosEdge = (int)(ui->edit_bevel_pos_from_front->text().toDouble() * 1000.0);
    // //ヤゲン位置表示を書き換える
    //ui->edit_bevel_position->setText(ui->edit_bevel_pos_from_front->text());

    //ヤゲン最薄位置表示を書き換える
    ui->edit_bevel_position->setText(STRF1(DATA_3D->bevelPosEdge));
}

///
/// \brief キャンバスのリサイズによって描き直す
///
bool LensEditor3D::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == ui->end_face_profile && event->type() == QEvent::Resize) {
        drawEndFaceProfile(curSectionIdx);
    }
    return QWidget::eventFilter(obj, event);
}

///
/// \brief オート、セミ、マニュアルを切り替えるとここが実行される
/// MainWindow::onOptionSelected() -> Global::operationType = "Auto"/"Semi"/"Manual"
///
void LensEditor3D::updateOperationType() {
    ui->perspective_2d_view->drawView();
    ui->projection_2d_view->drawView();
#if true // 20260831
    //Auto時はヤゲン調整できないように関連テキストボックスを無効にする
    if(Global::operationType == "Auto") {
        ui->edit_bevel_curve_ratio->setEnabled(false);
        ui->edit_bevel_curve->setEnabled(false);
        ui->edit_bevel_position->setEnabled(false);
        ui->toolButton_BevelDown->setEnabled(false);
        ui->toolButton_BevelUp->setEnabled(false);
    }
    //Semi時は有効にする
    else if(Global::operationType == "Semi") {
        ui->edit_bevel_curve_ratio->setEnabled(true);
        ui->edit_bevel_curve->setEnabled(true);
        ui->edit_bevel_position->setEnabled(true);
        ui->toolButton_BevelDown->setEnabled(true);
        ui->toolButton_BevelUp->setEnabled(true);
    }
#endif
}

///
/// \brief 2D描画から3D描画に切り替えたときにここへ来る
///
void LensEditor3D::updateParamUI()
{
    qDebug() << "updateParamUI()";
#if false
    //********パラメータ配列からヤゲン位置を読み出す******メカに渡すヤゲン位置はレンズ前エッジからの距離！
    Side side = Global::lensSide;
    double bevelposD = value_parameter[side == Side::Right ? ValueR_Position : ValueL_Position];
#else
    //Debug 決め打ち
    double bevelposD = 1.0; //1mm
#endif
    // //ヤゲン位置が０より小さい、または後面よりはみ出した場合は強制的に１mmにする
    // qDebug() << "bevelposD" << bevelposD << "rearZ:" << DATA_3D->rearZ[DATA_3D->idxMinThickness] << "frontZ:" << DATA_3D->frontZ[DATA_3D->idxMinThickness];
    // if( (int)(bevelposD * 1000) >= DATA_3D->rearZ[DATA_3D->idxMinThickness] - DATA_3D->frontZ[DATA_3D->idxMinThickness]){
    //     bevelposD = 1.0;
    // }

    // //表示を書き換える前に内部変数を(bevelPosEdge)書き換えること
    // DATA_3D->bevelPosEdge = (int)(bevelposD * 1000.0);
    // ui->edit_bevel_position->setText(STRF1(bevelposD));  // レンズ前エッジからの距離

    //マイナスレンズの場合
    if(DATA_3D->frontCurve < DATA_3D->rearCurve){
        //qDebug() << "--MINUS LNES--\n";
        //ヤゲン位置が０より小さい、または後面よりはみ出した場合は強制的に１mmにする
        //qDebug() << "bevelposD" << bevelposD << "rearZ:" << DATA_3D->rearZ[DATA_3D->idxMinThickness] << "frontZ:" << DATA_3D->frontZ[DATA_3D->idxMinThickness];
        if( (int)(bevelposD * 1000) >= DATA_3D->rearZ[DATA_3D->idxMinThickness] - DATA_3D->frontZ[DATA_3D->idxMinThickness]){
            bevelposD = 1.0;
        }
        //ヤゲン位置（レンズ前頂点からの距離）を初期化する ★[ヤゲン位置]=[ヤゲン前エッジ位置]+[前エッジの最小値]
        DATA_3D->bevelPos_Top = DATA_3D->bevelPosEdge + (double)DATA_3D->frontZ[DATA_3D->idxMinThickness] / 1000.0;
        // qDebug() << "bevelPos_Top:" << DATA_3D->bevelPos_Top << "bevelPosEdge:" << DATA_3D->bevelPosEdge
        //          << "front Min Z1:" << DATA_3D->frontZ[DATA_3D->idxMinThickness]
        //          << "front Min Z2:" << DATA_3D->minThicknessFZ;
    }
    //プラスレンズの場合
    else{
        //qDebug() << "--PULS LNES--\n";
        //ヤゲン位置が０より小さい、または後面よりはみ出した場合は強制的に１mmにする
        //qDebug() << "bevelposD" << bevelposD << "rearZ:" << DATA_3D->rearZ[DATA_3D->idxMaxThickness] << "frontZ:" << DATA_3D->frontZ[DATA_3D->idxMaxThickness];
        if( (int)(bevelposD * 1000) >= DATA_3D->rearZ[DATA_3D->idxMaxThickness] - DATA_3D->frontZ[DATA_3D->idxMaxThickness]){
            bevelposD = 1.0;
        }
        //ヤゲン位置（レンズ前頂点からの距離）を初期化する ★[ヤゲン位置]=[ヤゲン前エッジ位置]+[前エッジの最大値]
        DATA_3D->bevelPos_Top =  DATA_3D->bevelPosEdge + (double)DATA_3D->frontZ[DATA_3D->idxMaxThickness] / 1000.0;
        // qDebug() << "bevelPos_Top:" << DATA_3D->bevelPos_Top << "bevelPosEdge:" << DATA_3D->bevelPosEdge
        //          << "front Max Z1:" << DATA_3D->frontZ[DATA_3D->idxMaxThickness]
        //          << "front Max Z2:" << DATA_3D->maxThicknessFZ;
    }

    //表示を書き換える前に内部変数を(bevelPosEdge)書き換えること
#if false
    DATA_3D->bevelPosEdge = (bevelposD);
    ui->edit_bevel_position->setText(STRF1(bevelposD));  // レンズ前エッジからの距離
#else
    // 20260723
  //double tmpbt = (double)DATA_3D->bevelPosEdge;
    ui->edit_bevel_position->setText(STRF1(DATA_3D->bevelPosEdge));  // レンズ前エッジからの距離(mm)
#endif
    // initial %
    if (DATA_3D->rearCurve != DATA_3D->frontCurve) {
        DATA_3D->bevelCurveRatio = (DATA_3D->bevelCurve - DATA_3D->frontCurve) / (DATA_3D->rearCurve - DATA_3D->frontCurve);
    }
    ui->edit_bevel_curve_ratio->setText(STRF1(DATA_3D->bevelCurveRatio * 100));
    ui->edit_bevel_curve->setText(STRF1(DATA_3D->bevelCurve));
    ui->edit_spheric_dioptre->setText(STRF1(DATA_3D->sphericDioptre));
    ui->edit_cyl_dioptre->setText(STRF1(DATA_3D->cylDioptre));
    ui->edit_cyl_axis->setText(STRF0(DATA_3D->cylAxis) + " °"); //ラジアンではなく、角度です (STRF1(DATA_3D->cylAxis * M_PI / 180) + " °");
    ui->edit_front_curve->setText(STRF1(DATA_3D->frontCurve));
    ui->edit_rear_curve->setText(STRF1(DATA_3D->rearCurve));
    ui->edit_center_thickness->setText(STRF1(qRound((DATA_3D->centerThickness / 1000.0) * 10) / 10.0) + " mm");
    ui->edit_material_diameter->setText(STRF1(DATA_3D->material_diameter)); //20260105

#if true // 20260831
    //Auto時はヤゲン調整できないように関連テキストボックスを無効にする
    if(Global::operationType == "Auto") {
        ui->edit_bevel_curve_ratio->setEnabled(false);
        ui->edit_bevel_curve->setEnabled(false);
        ui->edit_bevel_position->setEnabled(false);
        ui->toolButton_BevelDown->setEnabled(false);
        ui->toolButton_BevelUp->setEnabled(false);
    }
    //Semi時は有効にする
    else if(Global::operationType == "Semi") {
        ui->edit_bevel_curve_ratio->setEnabled(true);
        ui->edit_bevel_curve->setEnabled(true);
        ui->edit_bevel_position->setEnabled(true);
        ui->toolButton_BevelDown->setEnabled(true);
        ui->toolButton_BevelUp->setEnabled(true);
    }
#endif
    updateBevel(0.0); //これをやらないと画面切り替え時に2Dプロファイルが更新されない
}

///
/// \brief これは消してはダメ 20260803
///
void LensEditor3D::updateData()
{
    points = DATA_2D->getModifiedPoints(Global::lensSide);

    //下記は削除しても問題なかった
    //DATA_3D->updateData(points, DATA_2D->lensFrameZ);
    //下記は削除しても問題なかった
    // for (Lens3DPreviewer *targetPreviewer : this->openGlElements) {
    //     targetPreviewer->updatePreviewData();
    // }
}

void LensEditor3D::updateBevelType(const QString &type)
{
    qDebug() << "LensEditor3D::updateBevelType()";
    isGroove = (type == "Groove");
    isFlat = (type == "Flat");
    QString image_ratio_path = ":images/Bevel Ratio/" + QString(isGroove ? "Groove_" : "V_") + "Ratio.png";
    QString image_fromFtoB_path = ":images/Bevel Ratio/" + QString(isGroove ? "Groove_" : "V_") + "From Front.png";
    QString image_fromRtoB_path = ":images/Bevel Ratio/" + QString(isGroove ? "Groove_" : "V_") + "From Back.png";
    QString image_manual_path = ":images/Bevel Ratio/" + QString(isGroove ? "Groove_" : "V_") + "Manual.png";
    QPixmap image_ratio(image_ratio_path);
    QPixmap image_fromFtoB(image_fromFtoB_path);
    QPixmap image_fromRtoB(image_fromRtoB_path);
    QPixmap image_manual(image_manual_path);
    ui->image_ratio->setPixmap(image_ratio.scaled(60, 50, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    ui->image_fromFtoB->setPixmap(image_fromFtoB.scaled(60, 50, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    ui->image_fromRtoB->setPixmap(image_fromRtoB.scaled(60, 50, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    ui->image_manual->setPixmap(image_manual.scaled(60, 50, Qt::KeepAspectRatio, Qt::SmoothTransformation));

    DATA_3D->updateBevelType(type);
    for (Lens3DPreviewer *targetPreviewer : this->openGlElements) {
        targetPreviewer->update();
    }

    updateEndFaceProfile();
}

void LensEditor3D::updateSafetyBevelType(int index, QString type)
{
    DATA_3D->updateSafetyBevelType(index, type);
    for (Lens3DPreviewer *targetPreviewer : this->openGlElements) {
        targetPreviewer->update();
    }

    updateEndFaceProfile();
}

///
/// go_next_index,go_prev_index をクリックしたとき
///
void LensEditor3D::changeSectionIndex()
{
/*
    CustomLabel *changeIndexBtn = qobject_cast<CustomLabel *>(sender());
    qDebug() << changeIndexBtn->objectName();

    if (changeIndexBtn->objectName() == "go_next_index") {
        curSectionIdx = (curSectionIdx + 5) % points.first.size();
    } else {
        curSectionIdx = (curSectionIdx - 5 + points.first.size()) % points.first.size();
    }
    ui->projection_2d_view->setSectionIndex(curSectionIdx);
    //updateEndFaceProfile();
*/
    CustomLabel *changeIndexBtn = qobject_cast<CustomLabel *>(sender());
    //押されていないときは例外が発生するのでチェックをパス
    if(changeIndexBtn != 0){
        qDebug() << changeIndexBtn->objectName();

        if (changeIndexBtn->objectName() == "go_next_index") {
            curSectionIdx = (curSectionIdx + 5) % points.first.size();
        } else if (changeIndexBtn->objectName() == "go_prev_index"){
            curSectionIdx = (curSectionIdx - 5 + points.first.size()) % points.first.size();
        } else{
            ; //クリックされていなければなにもしない
        }
    }

    // //これなら行けた、けどヤゲン位置を調整しても再描画に来ない
    // ui->projection_2d_view->setSectionIndex(curSectionIdx);
    // updateEndFaceProfile();
    //これでも行けた、けどヤゲン位置を調整しても再描画に来ない

    //水色のレンズ断面図を描く (最小コバのポイントを指定）
    drawEndFaceProfile(curSectionIdx);
    //レンズ2D表示の現在位置を示すの赤い印を描く
    ui->projection_2d_view->setSectionIndex(curSectionIdx);
    updateData();
}

/// ashida 改造
/// \brief レンズ２Dプロフィールの再描画　コバ最薄ヤゲン位置にする
/// \param なし
///
void LensEditor3D::updateEndFaceProfile()
{
  //  if(--Global::Update3DCount <= 0) return;
/*
    drawEndFaceProfile(curSectionIdx);
*/
    //最も薄いVCA座標系を計算
    int thinnestPoint = (DATA_LEN / 4 * 5 - DATA_3D->idxMinThickness) % DATA_LEN;
    //水色のレンズ断面図を描く (最小コバのポイントを指定）
    drawEndFaceProfile(thinnestPoint);
    //レンズ2D表示の現在位置を示すの赤い印を最薄位置に移動する
    ui->perspective_2d_view->setSectionIndex(thinnestPoint);

    // ///★初期設定未完なら 最薄の位置へ移動してから、前面からヤゲンまでの距離をヤゲン位置調整の初期値にする
    // if(ui->edit_bevel_position->text() == ""){
    //     double bpos = ui->edit_from_front_input->text().toDouble();
    //     ui->edit_bevel_position->setText(STRF1(bpos));
    // }
    //  上記は LensEditor3D::drawEndFaceProfile() に移動した

    updateData();

    //４面表示の時は再度changeSectionIndexを実行しないと赤いポイントが動かない
    if(curSectionIdx != thinnestPoint){
        curSectionIdx = thinnestPoint;
        changeSectionIndex();
    }

}

///
/// \brief 2Dプロファイル画面を描画している
/// \param sectionIdx
///
void LensEditor3D::drawEndFaceProfile(int sectionIdx)
{
    int width = ui->end_face_profile->width();
    int height = ui->end_face_profile->height();
    QPixmap canvas(width, height);
    canvas.fill(Qt::white);

    //下記で例外発生 ゼロ割り算 したので対策  20260803
    long long  len = points.first.size();
    if(len == 0) return;

    QPair<QPair<QVector<double>, QVector<double>>, int> data =
         DATA_3D->getProfileData(sectionIdx * DATA_LEN / points.first.size());
    int nearCnt = data.second;
    QVector<double> xs = data.first.first;
    QVector<double> ys = data.first.second;

    QVector<double> scaledXs(xs.size()), scaledYs(ys.size());
    double minX = vecMin(xs), maxX = vecMax(xs),
           minY = vecMin(ys), maxY = vecMax(ys);
    double scale = 25;
    if ((maxY - minY) / scale > (height - 80)) {
        scale = (maxY - minY) / (height - 80);
    }
    if ((maxX - minX) / scale > (width - 170)) {
        scale = (maxX - minX) / (width - 170);
    }

    double offX = 0, offY = qMax((height - (maxY - minY) / scale) / 2, 80.0);
    for (int i = 0; i < xs.size(); ++i) {
        scaledXs[i] = (xs[i] - minX) / scale + offX;
        scaledYs[i] = height - (ys[i] - minY) / scale - offY;
    }

    QPainter painter(&canvas);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

     //ここで水色のレンズ断面図を描いている
    QPainterPath path;
    path.moveTo(scaledXs[0], scaledYs[0]);

    for (int i = 1; i < xs.size(); i++) {
        path.lineTo(scaledXs[i], scaledYs[i]);
    }
    path.closeSubpath();

    QColor fillColor(186, 232, 255);
    painter.fillPath(path, QBrush(fillColor));
    painter.setPen(fillColor);
    painter.drawPath(path);

#if 1 //メモリ破壊対策
    double endFaceHeight    = ys[nearCnt + ELEM_FRONT] - ys[nearCnt + ELEM_REAR]; // ここでys[]長は10なのに、12番目をアクセスして例外が発生している
    double distFrontToBevel = ys[nearCnt + ELEM_GROOVE_REAR_CORNER] - ys[nearCnt + ELEM_REAR];
#else
    double endFaceHeight = ys[nearCnt + ELEM_FRONT] - ys[nearCnt + ELEM_REAR];
    double distFrontToBevel = ys[nearCnt + ELEM_GROOVE_REAR_CORNER] - ys[nearCnt + ELEM_REAR];
#endif
//  DATA_3D->EndFaceProfileFrontToBevel = (int)distFrontToBevel; //前面からのヤゲン位置
    QString sEndFaceHeight = STRF1(std::floor((endFaceHeight / 1000.0) * 10) / 10.0);
    QString sDistFrontToBevel = STRF1(std::floor((distFrontToBevel / 1000.0) * 10) / 10.0);
    QString sDistRearToBevel = STRF1(sEndFaceHeight.toDouble() - sDistFrontToBevel.toDouble());
    ui->edit_bevel_pos_from_front->setText(sDistFrontToBevel);

#if false //20260225
  //   /////★最薄の位置へ移動してから、前面からヤゲンまでの距離をヤゲン位置調整の初期値にする
  //   double bpos = ui->edit_bevel_pos_from_front->text().toDouble();
  // //  qDebug() << "bevelPos1" << DATA_3D->bevelPos_Top;
  //   //溝は挙動がよくわからないのでパスする
  //   if(!isGroove){
  //       //0以下にならないこと
  //       if( bpos <= 0.1){
  //           DATA_3D->bevelPos_Top = DATA_3D->bevelPos_Top - (bpos * 1000) + 100;
  //       }
  //       //コバ厚以上にならないこと
  //       else if(bpos >= DATA_3D->minThickness / 1000 - 0.1){
  //           DATA_3D->bevelPos_Top = DATA_3D->bevelPos_Top - (bpos * 1000 - DATA_3D->minThickness) - 100;
  //       }
  //       //qDebug() << "bevelPos2" << DATA_3D->bevelPos_Top;
  //   }
  //   ui->edit_bevel_position->setText(STRF1(bpos));
#endif
    ui->edit_bevel_pos_from_rear->setText(sDistRearToBevel);

    QPen pen(Qt::black);
    pen.setWidth(1);
    painter.setPen(pen);

    QPoint bevelStart;
    QPoint bevelEnd;
    QPoint bevelToRearStart;
    QPoint bevelTORearEnd;
    QPoint surfaceWidthPt;
    QPoint rearToBevelPt;
#if 1 //メモリ破壊対策
    QPoint rearStart(scaledXs[nearCnt + ELEM_REAR] + 20, scaledYs[nearCnt + ELEM_REAR]);
    QPoint rearEnd(scaledXs[nearCnt + ELEM_GROOVE_REAR_END] + 150, scaledYs[nearCnt + ELEM_REAR]);
    QPoint frontStart(scaledXs[nearCnt + ELEM_FRONT] + 20, scaledYs[nearCnt + ELEM_FRONT]);
    QPoint frontEnd(rearEnd.x(), scaledYs[nearCnt + ELEM_FRONT]);
#else
    QPoint rearStart(scaledXs[pEnd] + 20, scaledYs[pEnd]);
    QPoint rearEnd(scaledXs[nearCnt + ELEM_GROOVE_REAR_END] + 150, scaledYs[pEnd]);
    QPoint frontStart(scaledXs[nearCnt + ELEM_FRONT] + 20, scaledYs[nearCnt + ELEM_FRONT]);
    QPoint frontEnd(rearEnd.x(), scaledYs[nearCnt + ELEM_FRONT]);
#endif
    QPoint rearToFrontStart(rearEnd.x() - 10, rearEnd.y());
    QPoint readToFrontEnd(frontEnd.x() - 10, frontEnd.y());
    if (!isFlat) {
        if (isGroove) {
            bevelStart = QPoint(scaledXs[nearCnt + ELEM_GROOVE_REAR_END] + 20, scaledYs[nearCnt + ELEM_GROOVE_REAR_END]);
            bevelEnd = QPoint(bevelStart.x() + 60, bevelStart.y());
        } else {
            bevelStart = QPoint(scaledXs[nearCnt + ELEM_GROOVE_REAR_CORNER] + 20, scaledYs[nearCnt + ELEM_GROOVE_REAR_CORNER]);
            bevelEnd = QPoint(bevelStart.x() + 60, bevelStart.y());
        }
        bevelToRearStart = QPoint(bevelEnd.x() - 10, bevelEnd.y());
        bevelTORearEnd = QPoint(bevelToRearStart.x(), rearEnd.y());
        surfaceWidthPt = QPoint(readToFrontEnd.x() - 10, (bevelEnd.y() - frontEnd.y()) / 2 + frontEnd.y());
        rearToBevelPt = QPoint(bevelToRearStart.x() - 15, rearEnd.y() + 10);
    } else {
        bevelStart = QPoint(-50, -50);
        bevelEnd = QPoint(-50, -50);
        bevelToRearStart = QPoint(-50, -50);
        bevelTORearEnd = QPoint(-50, -50);
        surfaceWidthPt = QPoint(readToFrontEnd.x() - 10, (rearEnd.y() - frontEnd.y()) / 2 + frontEnd.y());
        rearToBevelPt = QPoint(-50, -50);
    }

    painter.drawLine(rearStart, rearEnd);
    painter.drawLine(frontStart, frontEnd);
    painter.drawLine(rearToFrontStart, readToFrontEnd);

    painter.drawLine(bevelStart, bevelEnd);
    painter.drawLine(bevelToRearStart, bevelTORearEnd);

    painter.setRenderHint(QPainter::Antialiasing);
    QFont font("Arial", 12, QFont::Bold);
    painter.setFont(font);
    QFontMetrics fm(font);

    QRect textRect = fm.boundingRect(sEndFaceHeight);
    textRect.moveTopLeft(surfaceWidthPt);
    textRect.adjust(-8, -4, 8, 4); // Add padding
    painter.setBrush(QColor("#E3E3E3")); // Light gray background
    painter.setPen(Qt::NoPen); // No border (or set a border pen here)
    painter.drawRoundedRect(textRect, 10, 10); // Border radius 10px
    painter.setPen(Qt::black);
    painter.drawText(textRect, Qt::AlignCenter, sEndFaceHeight);

    textRect.moveTopLeft(rearToBevelPt);
    painter.setPen(Qt::NoPen); // No border (or set a border pen here)
    painter.drawRoundedRect(textRect, 10, 10); // Border radius 10px
    painter.setPen(Qt::black);
    painter.drawText(textRect, Qt::AlignCenter, sDistFrontToBevel);

    if(Global::polishType == "Polish-On"){
        QPixmap image(":/images/PolishOn.png");
        QPixmap scaledImage = image.scaled(40, 40, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        int dot_x = frontStart.x() + 10;  // it will be compensated
        int dot_y = frontStart.y() + 10; // it will be compensated
        painter.drawPixmap(dot_x, dot_y, scaledImage);
    }

    if(Global::softType == "Soft") {
        QPixmap image(":/images/Soft Types/Soft.png");
        QPixmap scaledImage = image.scaled(40, 40, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        int dot_x = frontStart.x() + 10;  // it will be compensated
        int dot_y = frontStart.y() - 50; // it will be compensated
        painter.drawPixmap(dot_x, dot_y, scaledImage);
    }

    ui->edit_groove_depth->setVisible(isGroove);
    ui->edit_groove_width->setVisible(isGroove);

    if(isGroove) {
        // I バー
        painter.setPen(QPen(Qt::black, 1));
        const int cap = 5;

        int wx  = (int)scaledXs[nearCnt + ELEM_GROOVE_FRONT_CORNER] - 12;
        int wy1 = (int)scaledYs[nearCnt + ELEM_GROOVE_FRONT_CORNER];
        int wy2 = (int)scaledYs[nearCnt + ELEM_GROOVE_REAR_CORNER];
        painter.drawLine(wx, wy1, wx, wy2);
        painter.drawLine(wx - cap, wy1, wx + cap, wy1);
        painter.drawLine(wx - cap, wy2, wx + cap, wy2);

        int dy  = (int)qMin(scaledYs[nearCnt + ELEM_GROOVE_FRONT_START], scaledYs[nearCnt + ELEM_GROOVE_FRONT_CORNER]) - 10;
        int dx1 = (int)scaledXs[nearCnt + ELEM_GROOVE_FRONT_CORNER];   //溝底
        int dx2 = (int)scaledXs[nearCnt + ELEM_GROOVE_FRONT_START];   //リム（開口）
        painter.drawLine(dx1, dy, dx2, dy);
        painter.drawLine(dx1, dy - cap, dx1, dy + cap);
        painter.drawLine(dx2, dy - cap, dx2, dy + cap);

        ui->edit_groove_width->setText(STRF1(qRound((DATA_3D->grooveWidth / 1000.0) * 10) / 10.0));
        ui->edit_groove_width->move(wx - 62, (wy1 + wy2) / 2 - 10);
        ui->edit_groove_width->raise();

        ui->edit_groove_depth->setText(STRF1(qRound((DATA_3D->grooveDepth / 1000.0) * 10) / 10.0));
        ui->edit_groove_depth->move((dx1 + dx2) / 2 - 25, dy - 28);
        ui->edit_groove_depth->raise();
    }

    painter.end();

    ui->end_face_profile->setPixmap(canvas);
}

////4箇所のレンズ断面を3Dで見られる画面
void LensEditor3D::show4Projection()
{
    if (ui->stack_views->currentWidget() != ui->projection_view) {
        ui->projection_2d_view->drawView();
        DATA_3D->updateDataL3D(DATA_2D->getModifiedPoints(Global::lensSide), DATA_2D->lensFrameZ);
        for (Lens3DPreviewer *targetPreviewer : this->openGlElements) {
            targetPreviewer->updatePreviewData();
        }
        ui->stack_views->setCurrentWidget(ui->projection_view);
    }
}

////レンズ断を面回しながら3Dで見られる画面
void LensEditor3D::showPerspective()
{
    if (ui->stack_views->currentWidget() != ui->perspective_view) {
        ui->perspective_2d_view->drawView();
        DATA_3D->updateDataL3D(DATA_2D->getModifiedPoints(Global::lensSide), DATA_2D->lensFrameZ);
        ui->perspective_3d_view->updatePreviewData();
        ui->stack_views->setCurrentWidget(ui->perspective_view);
    }
}

////サイズを調整する画面
void LensEditor3D::showShapeEdit()
{
    if (ui->stack_views->currentWidget() != ui->shape_edit_view) {
        DATA_2D->saveCurrentModifiedData(Global::lensSide);
        ui->shape_edit_view->drawView();
        ui->stack_views->setCurrentWidget(ui->shape_edit_view);
    }
}

////度数、カーブ、DIA、中心厚を入力する画面
void LensEditor3D::showShapeCompare()
{
    if (ui->stack_views->currentWidget() != ui->shape_compare_view) {
        ui->shape_comapre_2d_view->drawView(); //なくても動く??
        ui->stack_views->setCurrentWidget(ui->shape_compare_view);
    }
}

void LensEditor3D::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);

    int newW = this->width() * 0.5 - 5;
    ui->section_view->setFixedWidth(newW);

    ui->perspective_3d_view->setFOVY(11);
    ui->up_side_view->setFOVY(3.1 * 1.7);
    ui->down_side_view->setFOVY(3.1);
    ui->left_side_view->setFOVY(16.8);
    ui->right_side_view->setFOVY(16.8);

    ui->shape_comapre_2d_view->move(0, 0);
    ui->shape_comapre_2d_view->setFixedSize(newW, 400);
}

void LensEditor3D::showNumpadPopup()
{
    CustomLabel *label = qobject_cast<CustomLabel *>(sender());
    selObjectName = label->objectName();
    numpadPopup->setSizeAdjuster(label->objectName(), label->text().toDouble(), label);
}

void LensEditor3D::highlightInputElement(QWidget *element)
{
    element->setStyleSheet("CustomLabel{background-color: #01C37C}");
}

void LensEditor3D::removeHighlight(QWidget *element)
{
    element->setStyleSheet("");
}


///
/// \brief テストのチェックボックスを他クラスからチェックするお助け関数
///
void LensEditor3D::checkBoxThickBasedHelp(bool on_off)
{
    if(on_off) ui->checkBox_ThickBase->setChecked(Qt::Checked);
    else       ui->checkBox_ThickBase->setChecked(Qt::Unchecked );
}

//テストのチェックボックスのイベント登録
void LensEditor3D::onCheckThickBased(int state)
{
    //チェック
    if (state == Qt::Checked) {
        if(Global::lensSide == Side::Right){
            DATA_3D->thicknessBasedByManual_R = true;
        }
        else{
            DATA_3D->thicknessBasedByManual_L = true;
        }
        //レンズ形状変更を無効に
        ui->edit_spheric_dioptre->setEnabled(false);
        ui->edit_cyl_dioptre->setEnabled(false);
        ui->edit_cyl_axis->setEnabled(false);
        ui->edit_front_curve->setEnabled(false);
        ui->edit_rear_curve->setEnabled(false);
        ui->edit_center_thickness->setEnabled(false);
        qDebug() << "Check ON > The Thickness is MESURED Based";
    }
    //アンチェック
    else if (state == Qt::Unchecked)
    {
        if(Global::lensSide == Side::Right){
            DATA_3D->thicknessBasedByManual_R = false;
        }
        else{
            DATA_3D->thicknessBasedByManual_L = false;
        }
        //レンズ形状変更を有効
        ui->edit_spheric_dioptre->setEnabled(true);
        ui->edit_cyl_dioptre->setEnabled(true);
        ui->edit_cyl_axis->setEnabled(true);
        ui->edit_front_curve->setEnabled(true);
        ui->edit_rear_curve->setEnabled(true);
        ui->edit_center_thickness->setEnabled(true);
        qDebug() << "Check OFF > The Thickness is CURVE Based";
    }
#if false
 //FALSE だとメカからの厚み実測で自動でチェックボックスがONにならないし
 //TRUEだとメカから自動で呼ばれると例外発生する  20260731
    //冗長だが、MainWindowから呼ばれた場合はチェックボックスが変化しないので変化させる
    ui->checkBox_ThickBase->setChecked(state);
#else
    g_mainWindow->bevelSettingDefault(); // 自動で再描画させるため  20260731
#endif
    updateData(); //再描画 意味ある?
}


void LensEditor3D::updateAdjustSize(double value)
{
    double ratio = ui->edit_bevel_curve_ratio->text().toDouble();
    double pos = 99;
    // ashida 以下改造

    //1)比率を変更した
    if(selObjectName == "edit_bevel_curve_ratio") {
        //=====★１★ヤゲン比率がセットされた場合、、、 （★２★と排他）
        if(value < 0 || value > 100) return; //範囲外ならなにもしない
        ratio = value;
        //"edit_bevel_curve_ratio"に反映して
        ui->edit_bevel_curve_ratio->setText(STRF1(ratio));
        //比率からカーブ値を計算して"bevelCurve"に書き込む
        DATA_3D->bevelCurve = qRound((DATA_3D->rearCurve * (ratio / 100.0) + fabs(DATA_3D->frontCurve * (1 - (ratio / 100.0)))) * 10.0) / 10.0;
        qDebug() << "***RATIO*** bevelCurve" << DATA_3D->bevelCurve;
        //=======
#if false    //20260225
    //2)前面からの距離を変更した
    } else if(selObjectName == "edit_from_front_input") {
        ratio = 0; pos = 0;
        ui->edit_bevel_position->setText(STRF1(pos));
        DATA_3D->distFromFrontToBevel = value * 1000;
    //3)後ろ面からの距離を変更した
    } else if(selObjectName == "edit_bevel_pos_from_rear") {
        ratio = 100; pos = 0;
        ui->edit_bevel_position->setText(STRF1(pos));
        DATA_3D->distFromRearToBevel = value * 1000;
#endif
    //4)カーブ値を変更したら・・・
    } else if(selObjectName == "edit_bevel_curve") {

#if false //制限しないことにする
    //前カーブ＜後ろカーブの時
        if(DATA_3D->frontCurve < DATA_3D->rearCurve)
    {   //範囲外ならなにもしない
        if(value < DATA_3D->frontCurve || value > DATA_3D->rearCurve) {
            toast("設定カーブは前カーブと後カーブの間にしてください(1)", this);
            return;
        }
    }
    //前カーブ＞=後ろカーブの時
    else
    {   //範囲外ならなにもしない
        if(value > DATA_3D->frontCurve || value < DATA_3D->rearCurve) {
            toast("設定カーブは前カーブと後カーブの間にしてください(2)", this);
            return;
        }
    }
#endif

    //======★２★ヤゲンカーブが変更された場合、、、直接"bevelCurve"に書き込む
    DATA_3D->bevelCurve = value;
    qDebug() << "***CURVE*** bevelCurve" << DATA_3D->bevelCurve;
    //カーブから比率を計算して、、、
    DATA_3D->bevelCurveRatio = (value - DATA_3D->frontCurve) / (DATA_3D->rearCurve - DATA_3D->frontCurve);
    ui->edit_bevel_curve_ratio->setText(STRF1(qRound(DATA_3D->bevelCurveRatio * 100))); //整数に丸める
    //==========
    //ratio = qRound((fabs(value - fabs(DATA_3D->rearCurve)) / (fabs(DATA_3D->frontCurve - fabs(DATA_3D->rearCurve)))) * 100.0);

    //5)ヤゲン位置（最薄）を変更した ★キーパッドで書き換えたらここを実行する★
    } else if(selObjectName == "edit_bevel_position") {
        pos = value;
        //表示を書き換えるとメカに送信されるシグナルが発生するので内部変数もここで書き換える 20260225
        DATA_3D->bevelPosEdge = value;
        //ui->edit_bevel_position->setText(STRF1(pos)); 削除した //表示を書き換えるとメカに送信されるシグナルが発生する
    //6)溝幅を変更した
    } else if(selObjectName == "edit_groove_width") {
        DATA_3D->grooveWidth = value * 1000;
    //7)溝深さを変更した
    } else if(selObjectName == "edit_groove_depth") {
        DATA_3D->grooveDepth = value * 1000;
    //8)S度数を変更した
    } else if (selObjectName == "edit_spheric_dioptre") {
        DATA_3D->sphericDioptre = value;
        DATA_3D->rearCurve = DATA_3D->frontCurve - DATA_3D->sphericDioptre;
        ui->edit_spheric_dioptre->setText(STRF1(DATA_3D->sphericDioptre));
        ui->edit_rear_curve->setText(STRF1(DATA_3D->rearCurve));
    //9)前カーブを変更した
    } else if (selObjectName == "edit_front_curve") {
        DATA_3D->frontCurve = value;
        DATA_3D->sphericDioptre = DATA_3D->frontCurve - DATA_3D->rearCurve;
        ui->edit_front_curve->setText(STRF1(DATA_3D->frontCurve));
        ui->edit_spheric_dioptre->setText(STRF1(DATA_3D->sphericDioptre));
        //前カーブの変更はヤゲンカーブに影響する ashida
        DATA_3D->bevelCurve = qRound((DATA_3D->rearCurve * (DATA_3D->bevelCurveRatio) + fabs(DATA_3D->frontCurve * (1 - (DATA_3D->bevelCurveRatio)))) * 10.0) / 10.0;
    //10)後ろカーブを変更した
    } else if (selObjectName == "edit_rear_curve") {
        DATA_3D->rearCurve = value;
        DATA_3D->sphericDioptre = DATA_3D->frontCurve - DATA_3D->rearCurve;
        ui->edit_spheric_dioptre->setText(STRF1(DATA_3D->sphericDioptre));
        ui->edit_rear_curve->setText(STRF1(DATA_3D->rearCurve));
        //後ろカーブの変更はヤゲンカーブに影響する ashida
        DATA_3D->bevelCurve = qRound((DATA_3D->rearCurve * (DATA_3D->bevelCurveRatio) + fabs(DATA_3D->frontCurve * (1 - (DATA_3D->bevelCurveRatio)))) * 10.0) / 10.0;
    //C度数を変更した
    } else if (selObjectName == "edit_cyl_dioptre") {
        DATA_3D->cylDioptre = value;
        ui->edit_cyl_dioptre->setText(STRF1(DATA_3D->cylDioptre));
    //軸度を変更した
    } else if (selObjectName == "edit_cyl_axis") {
        DATA_3D->cylAxis = value;
        ui->edit_cyl_axis->setText(STRF0(DATA_3D->cylAxis ) + " °");
    //中心厚みを変更した
    } else if (selObjectName == "edit_center_thickness") {
        DATA_3D->centerThickness = value * 1000;
        ui->edit_center_thickness->setText(STRF1(qRound((DATA_3D->centerThickness / 1000.0) * 10) / 10.0) + " mm");
    }
    //マテリアルサイズの設定を追加した 20260105
    else if (selObjectName == "edit_material_diameter") {
        DATA_3D->material_diameter = value;
        ui->edit_material_diameter->setText(STRF1(DATA_3D->material_diameter));
        //下記でディスプレイモードを書き換えないと2Dを再描画してくれない
        ui->shape_comapre_2d_view->setDisplayMode(ShowMode::ShapeCompareMode, Global::lensSide);
    }

    //Debug() << "<<<<<POS>>>> :" << pos;
    //ヤゲン位置が変更されたら・・・
    if(pos != 99){
        //  DATA_3D->bevelPosEdge = pos;
        //  DATA_3D->bevelPos_Top = pos + DATA_3D->frontZ[DATA_3D->idxMinThickness];
        //現在の前面からのヤゲン距離と、、、
        double dt = ui->edit_bevel_pos_from_front->text().toDouble();
        //設定された位置の差分をもとめて、、、
        double sa = pos - dt;
        //ヤゲン位置に加算設定する
        DATA_3D->bevelPos_Top += sa;
    }
    updateBevel(0.0);
    updateBevel(0.0); //２回やるとヤゲンがはみ出さない 20260304
    // //ヤゲン位置のデフォルト設定 これをやってもデフォルトに戻るので意味がない
    // g_mainWindow->bevelSettingDefault();
    //this->update3DView(); 効果なし
}
