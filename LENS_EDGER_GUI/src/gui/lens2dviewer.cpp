#include "lens2dviewer.h"
#include "../utils/utils.h"
#include "../utils/settingdb.h"
#include "../utils/lensdatahandler.h"
#include "../utils/lensdatahandler3d.h"
//#include "../gui/toastwidget.h"
#include "../mecha/mecha.h"

//#include "../gui/mainwindow.h"
//extern MainWindow* g_mainWindow;

/*
int sampleMaterial[] = {
    37223,
    37245,
    37264,
    37285,
    37306,
    37352,
    37376,
    37400,
    37423,
    37444,
    37488,
    37511,
    37533,
    37557,
    37579,
    37627,
    37653,
    37677,
    37702,
    37725,
    37774,
    37796,
    37820,
    37844,
    37869,
    37916,
    37939,
    37959,
    37979,
    37998,
    38037,
    38058,
    38077,
    38095,
    38113,
    38147,
    38165,
    38183,
    38200,
    38218,
    38257,
    38275,
    38291,
    38308,
    38323,
    38354,
    38371,
    38386,
    38401,
    38415,
    38444,
    38458,
    38472,
    38486,
    38500,
    38528,
    38542,
    38556,
    38567,
    38578,
    38605,
    38618,
    38632,
    38646,
    38657,
    38678,
    38688,
    38698,
    38708,
    38718,
    38738,
    38748,
    38758,
    38768,
    38778,
    38798,
    38808,
    38818,
    38828,
    38838,
    38853,
    38860,
    38866,
    38872,
    38881,
    38897,
    38904,
    38910,
    38916,
    38922,
    38937,
    38943,
    38950,
    38953,
    38957,
    38965,
    38968,
    38973,
    38978,
    38981,
    38989,
    38992,
    38997,
    39007,
    39018,
    39037,
    39041,
    39038,
    39032,
    39028,
    39019,
    39017,
    39017,
    39015,
    39016,
    39013,
    39011,
    39009,
    39008,
    39006,
    39005,
    39001,
    38997,
    38994,
    38989,
    38985,
    38983,
    38981,
    38980,
    38976,
    38969,
    38964,
    38959,
    38954,
    38949,
    38941,
    38936,
    38931,
    38926,
    38920,
    38909,
    38904,
    38898,
    38891,
    38885,
    38871,
    38862,
    38856,
    38848,
    38838,
    38820,
    38811,
    38803,
    38795,
    38785,
    38765,
    38755,
    38744,
    38736,
    38726,
    38704,
    38693,
    38681,
    38670,
    38659,
    38637,
    38626,
    38614,
    38603,
    38591,
    38566,
    38554,
    38541,
    38526,
    38513,
    38483,
    38469,
    38456,
    38440,
    38424,
    38394,
    38376,
    38362,
    38346,
    38332,
    38303,
    38286,
    38271,
    38254,
    38237,
    38203,
    38185,
    38167,
    38149,
    38134,
    38098,
    38078,
    38059,
    38038,
    38019,
    37979,
    37960,
    37939,
    37918,
    37899,
    37858,
    37836,
    37815,
    37793,
    37773,
    37732,
    37709,
    37684,
    37661,
    37637,
    37588,
    37565,
    37540,
    37517,
    37495,
    37450,
    37428,
    37406,
    37384,
    37360,
    37315,
    37291,
    37268,
    37247,
    37222,
    37174,
    37146,
    37119,
    37093,
    37068,
    37015,
    36991,
    36966,
    36939,
    36915,
    36867,
    36840,
    36816,
    36790,
    36762,
    36708,
    36680,
    36655,
    36627,
    36599,
    36547,
    36519,
    36492,
    36465,
    36437,
    36382,
    36354,
    36326,
    36296,
    36267,
    36211,
    36183,
    36155,
    36127,
    36097,
    36039,
    36010,
    35979,
    35951,
    35920,
    35860,
    35832,
    35800,
    35768,
    35736,
    35678,
    35649,
    35621,
    35590,
    35559,
    35496,
    35463,
    35429,
    35397,
    35363,
    35296,
    35267,
    35232,
    35198,
    35167,
    35106,
    35074,
    35046,
    35016,
    34982,
    34916,
    34883,
    34846,
    34812,
    34781,
    34715,
    34684,
    34654,
    34620,
    34586,
    34524,
    34487,
    34455,
    34423,
    34386,
    34323,
    34294,
    34263,
    34236,
    34204,
    34132,
    34094,
    34052,
    34016,
    33984,
    33920,
    33890,
    33860,
    33826,
    33796,
    33735,
    33704,
    33670,
    33634,
    33598,
    33530,
    33499,
    33470,
    33442,
    33411,
    33348,
    33315,
    33280,
    33246,
    33216,
    33149,
    33118,
    33090,
    33053,
    33020,
    32952,
    32917,
    32883,
    32851,
    32819,
    32751,
    32716,
    32681,
    32642,
    32601,
    32538,
    32506,
    32477,
    32448,
    32417,
    32358,
    32329,
    32298,
    32266,
    32233,
    32166,
    32137,
    32107,
    32073,
    32039,
    31973,
    31944,
    31912,
    31878,
    31846,
    31776,
    31747,
    31716,
    31681,
    31647,
    31581,
    31552,
    31521,
    31490,
    31458,
    31389,
    31354,
    31320,
    31287,
    31252,
    31193,
    31163,
    31129,
    31100,
    31070,
    31010,
    30984,
    30956,
    30927,
    30898,
    30834,
    30804,
    30771,
    30738,
    30709,
    30645,
    30615,
    30588,
    30558,
    30529,
    30475,
    30442,
    30411,
    30384,
    30356,
    30299,
    30271,
    30238,
    30208,
    30178,
    30118,
    30091,
    30066,
    30038,
    30006,
    29956,
    29927,
    29899,
    29875,
    29850,
    29794,
    29768,
    29747,
    29722,
    29697,
    29647,
    29620,
    29590,
    29565,
    29541,
    29487,
    29461,
    29436,
    29410,
    29379,
    29329,
    29304,
    29279,
    29254,
    29231,
    29183,
    29154,
    29131,
    29106,
    29083,
    29034,
    29010,
    28986,
    28960,
    28937,
    28889,
    28866,
    28842,
    28818,
    28794,
    28746,
    28721,
    28697,
    28677,
    28656,
    28616,
    28594,
    28570,
    28546,
    28522,
    28475,
    28453,
    28431,
    28409,
    28387,
    28345,
    28324,
    28304,
    28283,
    28263,
    28223,
    28203,
    28183,
    28163,
    28143,
    28103,
    28083,
    28063,
    28043,
    28023,
    27983,
    27963,
    27943,
    27923,
    27903,
    27863,
    27843,
    27822,
    27802,
    27781,
    27745,
    27728,
    27712,
    27695,
    27676,
    27638,
    27621,
    27604,
    27587,
    27570,
    27535,
    27519,
    27502,
    27486,
    27469,
    27436,
    27420,
    27404,
    27388,
    27374,
    27342,
    27329,
    27316,
    27301,
    27286,
    27258,
    27242,
    27227,
    27213,
    27198,
    27169,
    27156,
    27140,
    27126,
    27115,
    27091,
    27082,
    27071,
    27060,
    27048,
    27023,
    27013,
    27001,
    26990,
    26980,
    26960,
    26950,
    26940,
    26931,
    26920,
    26902,
    26894,
    26884,
    26876,
    26867,
    26848,
    26839,
    26829,
    26819,
    26811,
    26797,
    26790,
    26784,
    26776,
    26767,
    26748,
    26741,
    26733,
    26726,
    26720,
    26707,
    26701,
    26695,
    26689,
    26685,
    26674,
    26668,
    26665,
    26659,
    26654,
    26642,
    26636,
    26630,
    26624,
    26620,
    26614,
    26612,
    26609,
    26607,
    26605,
    26598,
    26596,
    26591,
    26587,
    26585,
    26582,
    26582,
    26581,
    26579,
    26577,
    26573,
    26572,
    26571,
    26571,
    26570,
    26569,
    26570,
    26569,
    26570,
    26569,
    26569,
    26570,
    26569,
    26570,
    26569,
    26571,
    26573,
    26574,
    26577,
    26581,
    26588,
    26591,
    26595,
    26598,
    26599,
    26606,
    26608,
    26610,
    26612,
    26616,
    26623,
    26628,
    26632,
    26638,
    26643,
    26651,
    26656,
    26661,
    26667,
    26672,
    26683,
    26686,
    26691,
    26697,
    26702,
    26715,
    26721,
    26729,
    26736,
    26744,
    26760,
    26767,
    26774,
    26782,
    26789,
    26800,
    26807,
    26814,
    26822,
    26832,
    26851,
    26859,
    26869,
    26879,
    26889,
    26909,
    26918,
    26926,
    26935,
    26945,
    26965,
    26976,
    26988,
    26999,
    27012,
    27036,
    27047,
    27058,
    27069,
    27081,
    27103,
    27115,
    27128,
    27140,
    27152,
    27179,
    27193,
    27209,
    27224,
    27239,
    27270,
    27286,
    27303,
    27317,
    27332,
    27361,
    27374,
    27388,
    27403,
    27420,
    27453,
    27471,
    27489,
    27505,
    27523,
    27558,
    27574,
    27591,
    27609,
    27627,
    27660,
    27678,
    27696,
    27715,
    27735,
    27775,
    27793,
    27811,
    27829,
    27847,
    27880,
    27898,
    27915,
    27933,
    27951,
    27988,
    28006,
    28024,
    28045,
    28064,
    28105,
    28126,
    28148,
    28169,
    28191,
    28235,
    28255,
    28276,
    28298,
    28320,
    28364,
    28387,
    28409,
    28431,
    28453,
    28500,
    28522,
    28546,
    28568,
    28589,
    28632,
    28655,
    28678,
    28701,
    28724,
    28769,
    28790,
    28811,
    28834,
    28858,
    28906,
    28933,
    28958,
    28982,
    29007,
    29057,
    29082,
    29106,
    29130,
    29154,
    29201,
    29223,
    29248,
    29271,
    29295,
    29348,
    29375,
    29400,
    29425,
    29450,
    29499,
    29526,
    29553,
    29580,
    29607,
    29659,
    29684,
    29711,
    29739,
    29765,
    29825,
    29853,
    29885,
    29918,
    29948,
    30011,
    30036,
    30064,
    30092,
    30118,
    30179,
    30209,
    30241,
    30274,
    30304,
    30364,
    30393,
    30421,
    30454,
    30485,
    30548,
    30583,
    30616,
    30651,
    30684,
    30741,
    30771,
    30802,
    30835,
    30866,
    30919,
    30944,
    30975,
    31010,
    31044,
    31106,
    31130,
    31155,
    31186,
    31219,
    31282,
    31309,
    31335,
    31367,
    31399,
    31464,
    31494,
    31523,
    31552,
    31580,
    31640,
    31669,
    31698,
    31729,
    31759,
    31814,
    31843,
    31872,
    31903,
    31938,
    32001,
    32037,
    32074,
    32105,
    32139,
    32199,
    32224,
    32250,
    32279,
    32306,
    32366,
    32403,
    32434,
    32468,
    32503,
    32566,
    32597,
    32625,
    32653,
    32683,
    32751,
    32783,
    32816,
    32849,
    32877,
    32940,
    32970,
    33002,
    33035,
    33070,
    33135,
    33168,
    33200,
    33231,
    33265,
    33330,
    33366,
    33402,
    33434,
    33463,
    33522,
    33553,
    33586,
    33621,
    33659,
    33726,
    33761,
    33794,
    33824,
    33858,
    33925,
    33964,
    34004,
    34040,
    34075,
    34142,
    34174,
    34208,
    34241,
    34273,
    34340,
    34373,
    34403,
    34434,
    34464,
    34534,
    34568,
    34600,
    34632,
    34663,
    34732,
    34766,
    34798,
    34823,
    34849,
    34909,
    34942,
    34975,
    35005,
    35028,
    35084,
    35117,
    35149,
    35182,
    35211,
    35266,
    35296,
    35327,
    35359,
    35387,
    35435,
    35465,
    35494,
    35524,
    35557,
    35617,
    35646,
    35678,
    35710,
    35738,
    35793,
    35823,
    35850,
    35878,
    35906,
    35962,
    35989,
    36016,
    36046,
    36074,
    36127,
    36156,
    36185,
    36211,
    36237,
    36297,
    36322,
    36349,
    36379,
    36408,
    36459,
    36488,
    36514,
    36536,
    36561,
    36613,
    36638,
    36665,
    36694,
    36719,
    36770,
    36799,
    36822,
    36845,
    36872,
    36925,
    36951,
    36978,
    37005,
    37028,
    37082,
    37110,
    37135,
    37163,
    37189
};
*/

inline const QString adjuster_path = ":/images/len_edit_mode_size_adjuster.png";

Lens2DViewer::Lens2DViewer(QWidget *parent) : QLabel(parent)
{

    setScaledContents(true);
    numpad = new NumpadPopup(this, this);
    initStatus();
}

Lens2DViewer::~Lens2DViewer()
{
}

///サイズ調整画面の初期値
void Lens2DViewer::initStatus(double zoomFactor/* = 1.0*/) {
    editModeValues = { {"edit_mode_up",  0 }, //Global::SizeAdjustUp},   //サイズ調整、UP初期値=0
                     {"edit_mode_down",  0 }, //Global::SizeAdjustDown},   //サイズ調整、UP初期値=0
                     {"edit_mode_right", 0 }, //Global::SizeAdjustRight},  //サイズ調整、UP初期値=0
                     {"edit_mode_left",  0 }, //Global::SizeAdjustLeft},   //サイズ調整、UP初期値=0
                     {"edit_mode_scale", SETTING_DB->defaultScaleSize()}}; //スケールはデフォルト設定から読み出し
    activeEditModeCaller = "";
    sectionIndex = DATA_LEN * 3 / 4;
    this->zoomFactor = zoomFactor;
    //スケールは０でない可能性があるので変数(modifiedInfos,editModeValues)にセットしておく。
    //★他の調整値は変更イベントでLens2DViewer::updateAdjustSize()が呼ばれるので必要ない
    QString key = "scale";
    double value = SETTING_DB->defaultScaleSize();
    //スケール設定は両眼に有効なので両眼に設定しておく 単位は1/100mm
    DATA_2D->modifiedInfos[Side::Right][key] = value * 100;
    DATA_2D->modifiedInfos[Side::Left][key]  = value * 100;
}

void Lens2DViewer::drawView()
{
    if (showMode == ShowMode::Undefined) {
        return;
    }

    initializeCanvas(showMode);

    QPainter painter(&canvas);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    int canvasW = canvas.width();
    int canvasH = canvas.height();

    QPair<QVector<double>, QVector<double>> points[3];
    double frameWs[3], frameHs[3];
    double frameCenterXs[3], frameCenterYs[3];
    double lensOffsetXs[3], lensOffsetYs[3];
    double lensBottomYs[3];

    int orgLensW = scaled_mm_to_pixels(DATA_2D->lensOrgArea[showSides].width());
    int orgLensH = scaled_mm_to_pixels(DATA_2D->lensOrgArea[showSides].height());
    int orgOffsetX = (canvasW - orgLensW) / 2;
    int orgOffsetY = (canvasH - orgLensH) / 2;

    for (int side = Side::Right; side <= Side::Left; side++) {
        if (showSides & side) {
            points[side] = DATA_2D->getModifiedPoints((Side)side); //サイズ調整されたShape(X,Y)を取り出す（VCAの順序で）
            frameWs[side] = scaled_mm_to_pixels(vecMax(points[side].first) - vecMin(points[side].first));
            frameHs[side] = scaled_mm_to_pixels(vecMax(points[side].second) - vecMin(points[side].second));
            lensOffsetXs[side] = (canvasW - frameWs[side]) / 2.0;
            lensOffsetYs[side] = (canvasH - frameHs[side]) / 2.0;

            if (Side::RightAndLeft == showSides) {
                int sign = (side == Side::Right) ? 1 : -1;
                lensOffsetXs[side] = (double)(canvasW / 2.0) - (sign + 1) / 2 * frameWs[side] - sign * mm_to_pixels(DATA_2D->DBL / 2);
            }

            if (ShowMode::ShapeEditMode == showMode) {
                // The frame center should be same for origin and modified
                lensOffsetXs[side] = orgOffsetX + scaled_mm_to_pixels(vecMin(points[side].first) - DATA_2D->lensOrgArea[side].left());
                lensOffsetYs[side] = orgOffsetY - scaled_mm_to_pixels(vecMax(points[side].second) - DATA_2D->lensOrgArea[side].bottom());
            } else {
                //DBのフレーム、2D画面のフレーム、3D画面のフレーム 全部を描画している ★VCAの順序でVecter(X,Y)を食わせる必要がある
                drawLensFrame(painter, points[side].first, points[side].second, frameWs[side], frameHs[side], lensOffsetXs[side], lensOffsetYs[side], Qt::gray);
            }

            frameCenterXs[side] = lensOffsetXs[side] + frameWs[side] / 2;
            frameCenterYs[side] = lensOffsetYs[side] + frameHs[side] / 2;
            lensBottomYs[side] = lensOffsetYs[side] + frameHs[side];
        }
    }

    if (showMode == ShowMode::FrameEditMode) {
        double pd[] = {DATA_2D->pupilTotalDistance, DATA_2D->pupilDistances[Side::Right], DATA_2D->pupilDistances[Side::Left]};
        double pupilXs[3], pupilYs[3];
        QVector<double> scaledXs[3], scaledYs[3];
        double endXs[3], endYs[3];

        int maxPaddingY = qMax(lensBottomYs[Side::Left], lensBottomYs[Side::Right]) + 6;

        for (int side = Side::Right; side <= Side::Left; side++) {
            int delta = side == Side::Right ? -50 : 50;
            int sign = ((side == Side::Right) ? 1 : -1);

            pupilXs[side] = (lensOffsetXs[side] + (sign + 1) / 2 * frameWs[side]) - sign * mm_to_pixels(pd[side] - DATA_2D->DBL / 2.0);
            pupilYs[side] = lensBottomYs[side] - mm_to_pixels(DATA_2D->ftHeights[side]);

            scaledXs[side] = translate_interp(points[side].first, vecMin(points[side].first), vecMax(points[side].first), lensOffsetXs[side], lensOffsetXs[side] + frameWs[side]);
            scaledYs[side] = translate_interp(points[side].second, vecMin(points[side].second), vecMax(points[side].second), lensOffsetYs[side] + frameHs[side], lensOffsetYs[side]);

            endXs[side] = (side == Side::Right) ? vecMax(scaledXs[side]) : vecMin(scaledXs[side]);
            endYs[side] = scaledYs[side][(side == Side::Right) ? vecMaxIndex(scaledXs[side]) : vecMinIndex(scaledXs[side])];

            // Find x for PDHeight
            int pupil_intersect_idx = -1;
            for (int j = scaledXs[side].size() - 1; j >= 0; j--) {
                if (scaledXs[side][j] < pupilXs[side] && pupilXs[side] < scaledXs[side][(j + 1) % scaledXs[side].size()]) {
                    pupil_intersect_idx = j; break;
                }
            }
            //pupil_intersect_idx = -1 になって例外が発生するので対策した。>原因わかったので削除
            if(pupil_intersect_idx < 0) {
                qDebug() << "PD=" << DATA_2D->pupilTotalDistance  << DATA_2D->pupilDistances[Side::Right] << DATA_2D->pupilDistances[Side::Left] ;
                QMessageBox::warning(this, "Error", "pupil_intersect_idx is (-1)");
                return;
              //  toast("pupil_intersect_idx is (-1)", (QWidget*)(this->parent()));
              //  pupil_intersect_idx = 0;
            }
            double pdBottomY = scaledYs[side][pupil_intersect_idx];
            DATA_2D->pdHeights[side] = (pupil_intersect_idx == -1) ? 0 : qRound(pixels_to_mm((pdBottomY - pupilYs[side])) * 10.0) / 10.0;
            DATA_2D->epHeights[side] = qRound(pixels_to_mm((frameCenterYs[side] - pupilYs[side])) * 10.0) / 10.0;
            DATA_2D->epWidths[side] = pixels_to_mm(qAbs(frameCenterXs[side] - pupilXs[side]));
            // Draw lens adaptor
            drawImage(painter, Global::isFrameCenterMode ? QPoint(pupilXs[side], pupilYs[side]) : QPoint(frameCenterXs[side], frameCenterYs[side]), ":/images/lens-adaptor.png");

            // Draw center of frame
            drawPoint(painter, QPoint(frameCenterXs[side], frameCenterYs[side]), 5, Qt::red);

            int x_padding = (int)(frameWs[side] * 0.02);
            int lens_edge_x = (side == Side::Right) ? (lensOffsetXs[side] - x_padding) : (vecMax(scaledXs[side]) + x_padding);
            int bottom_y = Global::showHeightType == ShowFTHeight ? lensBottomYs[side] : (Global::showHeightType == ShowPDHeight ? pdBottomY : frameCenterYs[side]);

            // vertical line passing the left edge of the lens
            drawLine(painter, QPoint(lens_edge_x + delta, pupilYs[side]), QPoint(lens_edge_x + delta, bottom_y), QColor("#7c7c7c"), 1, false, true);
            emit ftHeightUpdated(side, QPoint(lens_edge_x + delta, (pupilYs[side] + bottom_y) / 2));

            // horizontal line passing the bottom edge of the lens
            drawLine(painter, QPoint(lens_edge_x + delta, bottom_y), QPoint(pupilXs[side], bottom_y), QColor("#7c7c7c"), 1, true, false);

            // horizontal line passing pupil center
            drawLine(painter, QPoint(pupilXs[side], pupilYs[side]), QPoint(lens_edge_x + delta, pupilYs[side]), QColor("#7c7c7c"), 1, true, false);

            // vertical line passing the pupil center
            drawLine(painter, QPoint(pupilXs[side], lensOffsetYs[side] - 20), QPoint(pupilXs[side], maxPaddingY), QColor("#7c7c7c"), 1, true, false);

            // draw crosshair image at the pupil center
            drawImage(painter, QPoint(pupilXs[side], pupilYs[side]), ":/images/center.png");

            // vertical line passing edge of DBL
            // drawLine(painter, QPoint(dbl_x[i], dbl_y[i]), QPoint(dbl_x[i], (lens_y_base[Side::Right] + dbl_y[Side::Right]) / 2.0), QColor("#7c7c7c"), 2, true, false);
        }

        // horizontal line to display DBL
        drawLine(painter, QPoint(endXs[Side::Right], endYs[Side::Right] + (lensBottomYs[Side::Right] - endYs[Side::Right]) / 2.0 - 10),
                 QPoint(endXs[Side::Left], endYs[Side::Right] + (lensBottomYs[Side::Right] - endYs[Side::Right]) / 2.0 - 10), QColor("#7c7c7c"), 1, false, true);
        emit dblUpdated(QPoint((endXs[Side::Right] + endXs[Side::Left]) / 2, endYs[Side::Right] + (lensBottomYs[Side::Right] - endYs[Side::Right]) / 2.0 - 10));

        // top horizontal line from right lens to middle
        int minY = qMin(lensOffsetYs[Side::Left], lensOffsetYs[Side::Right]) - 20;
        int minPupilY = qMax(pupilYs[Side::Left], pupilYs[Side::Right]);
        drawLine(painter, QPoint(pupilXs[Side::Right], minY), QPoint(canvasW / 2, minY), QColor("#7c7c7c"), 1, false, true);

        // top horizontal line from middle to left right lens
        drawLine(painter, QPoint(canvasW / 2, minY), QPoint(pupilXs[Side::Left], minY), QColor("#7c7c7c"), 1, false, true);

        // middle vertical line
        drawLine(painter, QPoint(canvasW / 2, minY), QPoint(canvasW / 2, minPupilY), QColor("#7c7c7c"), 1, true, false);

        // bottom horizontal line from right to left  lens
        drawLine(painter, QPoint(pupilXs[Side::Right], maxPaddingY), QPoint(pupilXs[Side::Left], maxPaddingY), QColor("#7c7c7c"), 1, false, true);
        emit pdUpdated(QPoint((pupilXs[Side::Right] + canvasW / 2) / 2, minY), QPoint((pupilXs[Side::Left] + canvasW / 2) / 2, minY),
                       QPoint((pupilXs[Side::Right] + pupilXs[Side::Left]) / 2, maxPaddingY));

    } else if (showMode == ShowMode::ShapeEditMode) {
        //サイズ調整画面---------------
        Side side = showSides;
        // Draw red lens area, should be the same center for origin and modified
        QPair<QVector<double>, QVector<double>> modifiedPoints = DATA_2D->getModifiedPoints(side, true);

        int prevFrameW = scaled_mm_to_pixels((vecMax(modifiedPoints.first) - vecMin(modifiedPoints.first)));
        int prevFrameH = scaled_mm_to_pixels((vecMax(modifiedPoints.second) - vecMin(modifiedPoints.second)));

        int lensDeltaX = scaled_mm_to_pixels((vecMin(modifiedPoints.first) - DATA_2D->lensOrgArea[side].left()));
        int lensDeltaY = scaled_mm_to_pixels((vecMax(modifiedPoints.second) - DATA_2D->lensOrgArea[side].bottom()));
        int prevOffsetX = orgOffsetX + lensDeltaX;
        int prevOffsetY = orgOffsetY - lensDeltaY;

        auto adjuster = QPixmap(adjuster_path);
        int adjusterW = adjuster.width(), adjusterH = adjuster.height();

        // Draw outline rectangle of the modified frame
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(Qt::lightGray, 1));
        painter.drawRect(lensOffsetXs[side], lensOffsetYs[side], frameWs[side], frameHs[side]);
        // Draw cross lines
        painter.drawLine(lensOffsetXs[side], frameCenterYs[side], lensOffsetXs[side] + frameWs[side], frameCenterYs[side]);
        painter.drawLine(frameCenterXs[side], lensOffsetYs[side], frameCenterXs[side], lensOffsetYs[side] + frameHs[side]);
        drawLine(painter, QPoint(lensOffsetXs[side], lensOffsetYs[side] + frameHs[side]),
                 QPoint(lensOffsetXs[side] + frameWs[side], lensOffsetYs[side]), Qt::lightGray, 1, false, true);

        // サイズ調整画面のカレントフレーム描画 Draw the current frame
        drawLensFrame(painter, points[side].first, points[side].second, frameWs[side], frameHs[side], lensOffsetXs[side], lensOffsetYs[side], Qt::red, 1);

        // サイズ調整画面のプレビューフレーム描画 Draw the previous frame
        drawLensFrame(painter, modifiedPoints.first, modifiedPoints.second, prevFrameW, prevFrameH, prevOffsetX, prevOffsetY, Qt::gray, 4);

        // Draw the buttons for editing frame
        // Left
        QPoint pos = QPoint(lensOffsetXs[side] + frameWs[side] / 4, lensOffsetYs[side] - adjusterH / 2 - 5);
        drawButton(painter, pos, adjuster_path, [&]() { onClickEditModeButton("edit_mode_left"); });
        drawLabel(painter, pos, STR_N(editModeValues.value("edit_mode_left"), 'f', 2), Qt::black, 9);
    //  Global::SizeAdjustLeft = STR_N(editModeValues.value("edit_mode_left"), 'f', 2).toDouble(); //グローバルに保存
    //  qDebug() << "Size Adjust RIGHT:" << Global::SizeAdjustLeft;
        // Right
        pos = QPoint(lensOffsetXs[side] + frameWs[side] * 3 / 4, lensOffsetYs[side] - adjusterH / 2 - 5);
        drawButton(painter, pos, adjuster_path, [&]() { onClickEditModeButton("edit_mode_right"); });
        drawLabel(painter, pos, STR_N(editModeValues.value("edit_mode_right"), 'f', 2), Qt::black, 9);
    //  Global::SizeAdjustRight = STR_N(editModeValues.value("edit_mode_right"), 'f', 2).toDouble(); //グローバルに保存
    //  qDebug() << "Size Adjust RIGHT:" << Global::SizeAdjustRight;
        // Up
        pos = QPoint(lensOffsetXs[side] + frameWs[side] + adjusterW / 2 + 5, lensOffsetYs[side] + frameHs[side] / 4);
        drawButton(painter, pos, adjuster_path, [&]() { onClickEditModeButton("edit_mode_up"); });
        drawLabel(painter, pos, STR_N(editModeValues.value("edit_mode_up"), 'f', 2), Qt::black, 9);
    //  Global::SizeAdjustUp = STR_N(editModeValues.value("edit_mode_up"), 'f', 2).toDouble(); //グローバルに保存
    //  qDebug() << "Size Adjust UP:" << Global::SizeAdjustUp;
        // Down
        pos = QPoint(lensOffsetXs[side] + frameWs[side] + adjusterW / 2 + 5, lensOffsetYs[side] + frameHs[side] * 3 / 4);
        drawButton(painter, pos, adjuster_path, [&]() { onClickEditModeButton("edit_mode_down"); });
        drawLabel(painter, pos, STR_N(editModeValues.value("edit_mode_down"), 'f', 2), Qt::black, 9);
    //  Global::SizeAdjustDown = STR_N(editModeValues.value("edit_mode_down"), 'f', 2).toDouble(); //グローバルに保存
    //  qDebug() << "Size Adjust DOWN:" << Global::SizeAdjustDown;
        // Scale
        pos = QPoint(lensOffsetXs[side] - adjusterW / 2, lensOffsetYs[side] + frameHs[side] + adjusterH / 2 + 5);
        drawButton(painter, pos, adjuster_path, [&]() { onClickEditModeButton("edit_mode_scale"); });
        drawLabel(painter, pos, STR_N(editModeValues.value("edit_mode_scale"), 'f', 2), Qt::black, 9);
    //  Global::SizeAdjustScale = STR_N(editModeValues.value("edit_mode_scale"), 'f', 2).toDouble(); //グローバルに保存
    //  qDebug() << "Size Adjust SCALE:" << SETTING_DB->defaultScaleSize();

    } else if (showMode == ShowMode::SectionMode) {
        Side side = showSides;
        int x = interp(points[side].first[sectionIndex], {vecMin(points[side].first), vecMax(points[side].first)},
                           {lensOffsetXs[side] * 1.0, frameWs[side] + lensOffsetXs[side] * 1.0});
        int y = interp(points[side].second[sectionIndex], {vecMin(points[side].second), vecMax(points[side].second)},
                           {frameHs[side] + lensOffsetYs[side] * 1.0, lensOffsetYs[side] * 1.0});
        // Draw the section point 現在、指しているポイントマーク
        drawPoint(painter, QPoint(x, y), 10, Qt::red);  // 赤印のサイズ 8->10
        clickableAreas.append(ClickableArea(x - 10, y - 10, 20, 20, [=]() { emit edgePositionSelected(-1); }));

        // Draw the frame center point レンズの中心の赤いマーク
        drawPoint(painter, QPoint(frameCenterXs[side], frameCenterYs[side]), 8, Qt::red);

        // Draw dot at the thinest point and thickest point of surface
        //if(Global::autoType == "Semi") {
            int thinestIdx = (DATA_LEN / 4 * 5 - DATA_3D->idxMinThickness) % DATA_LEN;
            int thickestIdx = (DATA_LEN / 4 * 5 - DATA_3D->idxMaxThickness) % DATA_LEN;
            int thinestX = interp(points[side].first[thinestIdx], {vecMin(points[side].first), vecMax(points[side].first)},
                                {lensOffsetXs[side] * 1.0, frameWs[side] + lensOffsetXs[side] * 1.0});
            int thinestY = interp(points[side].second[thinestIdx], {vecMin(points[side].second), vecMax(points[side].second)},
                                {frameHs[side] + lensOffsetYs[side] * 1.0, lensOffsetYs[side] * 1.0});

            int thicknestX = interp(points[side].first[thickestIdx], {vecMin(points[side].first), vecMax(points[side].first)},
                                 {lensOffsetXs[side] * 1.0, frameWs[side] + lensOffsetXs[side] * 1.0});
            int thicknestY = interp(points[side].second[thickestIdx], {vecMin(points[side].second), vecMax(points[side].second)},
                                 {frameHs[side] + lensOffsetYs[side] * 1.0, lensOffsetYs[side] * 1.0});

            drawPoint(painter, QPoint(thinestX, thinestY), 8, Qt::green);
            clickableAreas.append(ClickableArea(thinestX - 10, thinestY - 10, 20, 20, [=]() { emit edgePositionSelected(thinestIdx); }));
            drawPoint(painter, QPoint(thicknestX, thicknestY), 8, Qt::blue);
            clickableAreas.append(ClickableArea(thicknestX - 10, thicknestY - 10, 20, 20, [=]() { emit edgePositionSelected(thickestIdx); }));
        //}

    } else if (showMode == ShowMode::ShapeCompareMode) {
        //----- レンズとマテリアルが表示される画面 ----------//
        Side side = showSides;
        QPair<QPoint, int> lensCircle = DATA_2D->getModifiedLensCircle(side);
        int frameRadius = scaled_mm_to_pixels(lensCircle.second);

        double pd[] = {DATA_2D->pupilTotalDistance, DATA_2D->pupilDistances[Side::Right], DATA_2D->pupilDistances[Side::Left]};
        int sign = ((side == Side::Right) ? 1 : -1);
        double pupilX = (lensOffsetXs[side] + (sign + 1) / 2 * frameWs[side]) - sign * mm_to_pixels(pd[side] - DATA_2D->DBL / 2.0);
        double pupilY = lensBottomYs[side] - mm_to_pixels(DATA_2D->ftHeights[side]);

        QVector<double> xs = points[side].first, ys = points[side].second;
        auto scaledXs = translate_interp(xs, vecMin(xs), vecMax(xs), lensOffsetXs[side], lensOffsetXs[side] + frameWs[side]);
        auto scaledYs = translate_interp(ys, vecMin(ys), vecMax(ys), lensOffsetYs[side] + frameHs[side], lensOffsetYs[side]);

        //ShapeのX,YにPD,EPをオフセットして原点からの距離を計算して最大＝最小レンズ径を探す ※やっていない
        double pupilRadius = 0;
        //マテリアル表示///////
        //デフォルト表示
        if(true){
            for (int i = 0; i < scaledXs.size(); ++i) {
                double r = hypot(scaledXs[i] - pupilX, scaledYs[i] - pupilY); //hypot(a,b) = sqrt(a*a + b*b)
                //UIで設定されているマテリアル直径をピクセル半径にする 20260105
                double mtRad = mm_to_pixels(DATA_3D->material_diameter / 2.0);
                r = mtRad;
                if (r > pupilRadius) pupilRadius = r;
            }
            //マテリアルを楕円で描画   drawEllipse(int x, int y, int width, int height)
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(QColor("#8598bc"), 2));
            //         楕円を書く (     中心:X          ,     中心:Y          ,       幅        ,     高さ        );
            painter.drawEllipse(pupilX - pupilRadius, pupilY - pupilRadius, pupilRadius * 2, pupilRadius * 2);
        }
        //マテリアルトレースデータがあるときはこれも表示する(赤で)
        if(Global::MaterialTraceFlg){
      //  if(true){
            QPair<QVector<double>, QVector<double>> pointsMT;
            float theta;
            double xx,yy;
            for(int i = 0; i < DATA_LEN; ++i){
                theta = 2.0 * PI * (float)(i) / (float)1000;
#if false       //サンプルROMデータを表示
                xx = sampleMaterial[i] / 10 * sin(theta); //サンプルはumなので1/10する
                yy = sampleMaterial[i] / 10 * cos(theta);
                // xx = 3750.0 * sin(theta); // 75mmマル
                // yy = 3750.0 * cos(theta); // 75mmマル
#else       //実測したマテリアルデータ
                xx = material_data[i] / 10 * sin(theta); //material_dataはumなので1/10する
                yy = material_data[i] / 10 * cos(theta); //material_dataはumなので1/10する
#endif
                pointsMT.first.append(xx);
                pointsMT.second.append(yy);
            }
            double wid = scaled_mm_to_pixels(vecMax(pointsMT.first) - vecMin(pointsMT.first));   //マテリアルの幅
            double hei = scaled_mm_to_pixels(vecMax(pointsMT.second) - vecMin(pointsMT.second)); //マテリアルの高さ
            double pix = mm_to_pixels(pointsMT.first[750] / 100.0); // 1000 / 4 * 3
            double piy = mm_to_pixels(pointsMT.second[0] / 100.0);  //

            // double offsetX = pupilX - pix;
            // double offsetY = pupilY + piy;
            // double offsetX = (pupilX - wid) / 2.0;
            // double offsetY = (pupilY + hei) / 2.0; 左した
            // double offsetX = (pupilX - wid);    //左上
            // double offsetY = (pupilY - hei);
            // double offsetX = (pupilX);    //右下
            // double offsetY = (pupilY);
            // double offsetX = pupilX - (wid / 2.0); 無理やり中心になる
            // double offsetY = pupilY - (hei / 2.0);

            double offsetX = pupilX + pix;
            double offsetY = pupilY - piy;
            drawLensFrame(painter, pointsMT.first, pointsMT.second, wid, hei, offsetX, offsetY, Qt::red, 2); //赤
        }
        // レンズのBOXの四角を描画 painter.drawRect(x, y, width, height):
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(Qt::cyan, 1, Qt::DotLine));
        painter.drawRect(lensOffsetXs[side], lensOffsetYs[side], frameWs[side], frameHs[side]);

        // フレーム中心（赤）、光学中心/サクションカップ位置(光芯)（緑）
        drawPoint(painter, QPoint(frameCenterXs[side], frameCenterYs[side]), 6, Qt::red);
        drawPoint(painter, QPoint(pupilX, pupilY), 6, Qt::green);

        //HVOX(Aサイズ),VBOX(Bサイズ),最小レンズ径(Dia)のラベルを表示する
        //QRect radiusRect(pupilX - pupilRadius - 50, pupilY, 70, 20); やめる
        QRect widthRect(frameCenterXs[side] - 25, lensOffsetYs[side] - 25, 60, 20); //Aサイズを表示する枠
        QRect heightRect(frameCenterXs[side] + frameRadius + 2, frameCenterYs[side] - 10, 60, 20);//Bサイズを表示する枠
        painter.setBrush(QBrush(QColor(227, 227, 227)));
        painter.setPen(Qt::NoPen); // No border
        //painter.drawRoundedRect(radiusRect, 5, 5); 最小レンズ径 やめる
        painter.drawRoundedRect(widthRect, 5, 5);   //Aサイズを表示する枠
        painter.drawRoundedRect(heightRect, 5, 5);  //Bサイズを表示する枠
        painter.setPen(Qt::black);
        painter.setFont(QFont("Arial", 12, QFont::Bold));

        /*
        // QVector<int> polarCoords = DATA_2D->orgPolarCoords[side];  レンズのRはこれ
        // points[side] = DATA_2D->getModifiedPoints((Side)side);  //レンズのX,Y(mm)はこれ
        // qDebug() << "ftHeights =" << DATA_2D->ftHeights[side];
        // qDebug() << "pdHeights =" << DATA_2D->pdHeights[side];
        // qDebug() << "epHeights =" << DATA_2D->epHeights[side];  //これをXにマイナスする
        // qDebug() << "epWidths  =" << DATA_2D->epWidths[side];   //これをYにマイナスする
        //最小レンズ径を計算する
        double xx[DATA_LEN];
        double yy[DATA_LEN];
        //ShapeをX,Y座標にして、PD、EPだけずらす
        for (int i = 0; i < DATA_LEN; ++i) {
            xx[i] = (double)(points[side].first[i] - DATA_2D->epWidths[side] * 100.0);
            yy[i] = (double)(points[side].second[i] - DATA_2D->epHeights[side] * 100.0);
         }
        //X,Y座標をRに変換して最大Rを探す、それが最小レンズ径になる
        double maxR = 0.0;
        for (int i = 0; i < DATA_LEN; ++i) {
            double rr = pow((pow(xx[i],2) + pow(yy[i],2)), 0.5);
            if(maxR < rr) maxR = rr;
         }
        qDebug() << "***new R=" << maxR / 100.0 << "old R=" << pixels_to_mm(pupilRadius) << "***";
        painter.drawText(radiusRect, Qt::AlignCenter, "R:" + STR_N(maxR / 100.0, 'f', 1));
        */

        //HVOX(Aサイズ),VBOX(Bサイズ),最小レンズ径(Dia)の値を表示する
        //painter.drawText(radiusRect, Qt::AlignCenter, "Dia:" + STR_N(pixels_to_mm(pupilRadius * 2), 'f', 1)); やめる
        painter.drawText(widthRect, Qt::AlignCenter, "A:" + STR_N(DATA_2D->lensOrgArea[side].width() / 100, 'f', 1));
        painter.drawText(heightRect, Qt::AlignCenter, "B:" + STR_N(DATA_2D->lensOrgArea[side].height() / 100, 'f', 1));
    } else {
    }
    painter.end();
    setPixmap(canvas);

}


void Lens2DViewer::mousePressEvent(QMouseEvent *ev)
{
    foreach (auto area, clickableAreas)  {
        if (QRect(QPoint(area.x, area.y), QSize(area.width, area.height)).contains(ev->pos())) {
            area.callback();
            break;
        }
    }
}

void Lens2DViewer::resizeEvent(QResizeEvent *)
{
    drawView();
}

void Lens2DViewer::initializeCanvas(int mode)
{
    qreal pixelRatio = devicePixelRatioF(); // Get device pixel ratio for high-DPI support
    canvas = QPixmap(width() * pixelRatio * zoomFactor, height() * pixelRatio * zoomFactor);
    canvas.setDevicePixelRatio(pixelRatio); // Set pixel ratio for proper scaling
    canvas.fill((mode == ShowMode::PreviewMode) ? Qt::transparent : Qt::white);

    clickableAreas.clear();
}

void Lens2DViewer::drawArrowHead(QPainter& painter, QColor lineColor, int thickness, int arrowSize, int x, int y, double angle)
{
    QPen arrow_pen(lineColor);
    arrow_pen.setWidth(thickness);
    painter.setPen(arrow_pen);
    QPointF p1((double)(x - (double)(arrowSize * qCos(angle - M_PI / 6))), (double)(y - (double)(arrowSize * qSin(angle - M_PI / 6))));
    QPointF p2((double)(x - (double)(arrowSize * qCos(angle + M_PI / 6))), (double)(y - (double)(arrowSize * qSin(angle + M_PI / 6))));

    painter.drawLine(x, y, p1.x(), p1.y());
    painter.drawLine(x, y, p2.x(), p2.y());
}

void Lens2DViewer::drawPoint(QPainter& painter, const QPoint& pos, int size, QColor color)
{
    painter.setPen(QPen(color));
    painter.setBrush(color);
    painter.drawEllipse(pos.x() - size / 2, pos.y() - size / 2, size, size);
}

void Lens2DViewer::drawImage(QPainter& painter, const QPoint& pos, const QString &imagePath)
{
    QPixmap image(imagePath);
    painter.drawPixmap(pos.x() - image.width() / 2, pos.y() - image.height() / 2, image);
}

void Lens2DViewer::drawLine(QPainter& painter, const QPoint& start, const QPoint& end, QColor color, int thickness, bool dotted, bool showArrows)
{
    QPen pen(color);
    pen.setWidth(thickness);
    if (dotted) pen.setStyle(Qt::DotLine);
    painter.setPen(pen);

    painter.drawLine(start.x(), start.y(), end.x(), end.y());

    int arrow_size = 10;
    double angle = qAtan2(end.y() - start.y(), end.x() - start.x());
    if (showArrows) {
        drawArrowHead(painter, color, thickness, arrow_size, start.x(), start.y(), angle + M_PI);
        drawArrowHead(painter, color, thickness, arrow_size, end.x(), end.y(), angle);
    }
}

void Lens2DViewer::drawButton(QPainter& painter, const QPoint& pos, const QString& imagePath, fn_void callback)
{
    QPixmap image(imagePath);
    int x = pos.x() - image.width() / 2;
    int y = pos.y() - image.height() / 2;
    painter.drawPixmap(x, y, image);
    if (callback) {
        clickableAreas.append(ClickableArea(x, y, image.width(), image.height(), callback));
    }
}

void Lens2DViewer::drawLabel(QPainter& painter, const QPoint& pos, const QString &text, QColor color, int fontSize)
{
    painter.setPen(QPen(color));
    QFont font = painter.font();
    font.setPointSize(fontSize);
    font.setBold(true);
    painter.setFont(font);
    painter.drawText(pos.x() - 20, pos.y() - 10 + 1, 40, 20, Qt::AlignHCenter, text);
}

///
/// \brief フレームを描画するファンクション
/// \param painter
/// \param xs       X座標のベクタ
/// \param ys       Y座標のベクタ
/// \param width
/// \param height
/// \param offsetX
/// \param offsetY
/// \param color
/// \param thickness 線の太さ
///
void Lens2DViewer::drawLensFrame(QPainter& painter, QVector<double> xs, QVector<double> ys, double width, double height,
                                 double offsetX, double offsetY, QColor color, int thickness/* = 4*/)
{
    // Added by Raphael
    // Drawing a shape with Bezier curves
    int n = xs.size();
    if (n < 4) return; // Need at least 4 points for a cubic Bezier

    auto scaledXs = translate_interp(xs, vecMin(xs), vecMax(xs), offsetX, width + offsetX);
    auto scaledYs = translate_interp(ys, vecMin(ys), vecMax(ys), height + offsetY, offsetY);

    // Start the path at the first point
    QPainterPath path;
    path.moveTo(scaledXs[0], scaledYs[0]);

    // Sample every 5th point to reduce control points (1000 / 5 = 200 points)
    // Use cubic Bezier curves for smoothness
    int step = 5;
    for (int i = 0; i < n - 3; i += step) {
        int i1 = qMin(i + step, n - 3);
        int i2 = qMin(i + 2 * step, n - 2);
        int i3 = qMin(i + 3 * step, n - 1);
        path.cubicTo(
            scaledXs[i1], scaledYs[i1], // Control point 1
            scaledXs[i2], scaledYs[i2], // Control point 2
            scaledXs[i3], scaledYs[i3]  // End point
            );
    }

    // Close the shape
    if (!scaledXs.isEmpty()) {
        path.cubicTo(scaledXs[n - 2], scaledYs[n - 2], scaledXs[n - 1], scaledYs[n - 1], scaledXs[0], scaledYs[0]);
    }
    //ここで例外が発生するのでtry catch したけど効果なし 20260830
    //try{
        painter.setPen(QPen(color, thickness));
        painter.drawPath(path); //QPainterPathオブジェクトで作成した図形を描画
    // }
    // catch (const std::exception& e)
    // {
    //      qDebug() << "Error!! on drawLensFrame()" << e.what();
    // }
}

void Lens2DViewer::onClickEditModeButton(const QString &caller)
{
    if (!caller.isEmpty()) {
        activeEditModeCaller = caller;
        numpad->setSizeAdjuster(caller, editModeValues[caller]);
    }
}

QPixmap Lens2DViewer::getPreview()
{
    setDisplayMode(ShowMode::PreviewMode);
    return canvas;
}

///
/// \brief サイズが変更されたイベントで実行される
/// \param value
///
void Lens2DViewer::updateAdjustSize(double value)
{
    static QMap<QString, QString> adjustSizeModes = { {"edit_mode_up", "up"},
                                                   {"edit_mode_down", "down"},
                                                   {"edit_mode_right", "right"},
                                                   {"edit_mode_left", "left"},
                                                   {"edit_mode_scale", "scale"}};
    QString key = adjustSizeModes[activeEditModeCaller];
    DATA_2D->modifiedInfos[showSides][key] = value * 100; // 25mm is expressed as 25 x 100 = 2500 in vcaData
    editModeValues[activeEditModeCaller] = value;

    drawView();
    // //サイズ変更されたので、メカにShapeデータを送信する
    // ShapeDataSend(); ///削除
}

void Lens2DViewer::setDisplayMode(ShowMode mode, Side sides)
{
    showMode = mode;
    showSides = sides;

    Global::Show_Mode = showMode; //モードをグローバルに記憶
    //qDebug() << "setDisplayMode(" << Global::Show_Mode << ")";  // Show_Modeはあてにならないかもしれません

    if(showSides == Side::None){
        qDebug() << "showSides == 0 !!!";
    }

    if (ShowMode::PreviewMode == mode) {
        setFixedSize(673, 234); // この根拠は?
    }
    drawView();
}

void Lens2DViewer::setSectionIndex(int index)
{
    sectionIndex = index;
    drawView();
}
void Lens2DViewer::setDisplaySides(Side side)
{
    showSides = side;
    drawView();
}
