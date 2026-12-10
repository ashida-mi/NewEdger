#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <QtMath>
#include <QWidget>
#include <QtWidgets>
#include <QMessageBox>
#include <QFile>
#include <QElapsedTimer>
#include <fstream>

#include "../gui/mainwindow.h"
#include "../global.h"
#include "../utils/utoolpath.h"
#include "../utils/lensdatahandler.h"
#include "../utils/lensdatahandler3d.h"
//#include "../gui/toastwidget.h"
#include "../gui/settings.h"
#include "../utils/toolcutparam.h"

extern MainWindow* g_mainWindow;

extern void dataExtend(int inArray[], int outArray[]);

#define ORGN_LEN 1000
#define TOOL_ANGLE 0.314159		//18°* PI / 180


//★パスデータはuintで計算してメカに送るときはushortにする予定★
 int toolpath1_b[1000 + 1];
 int toolpath1_x[1000 + 1];
 int toolpath1_z[1000 + 1];
 int toolpath1_t[1000 + 1];//単位は1us
 int toolpath2_b[1000 + 1];
 int toolpath2_x[1000 + 1];
 int toolpath2_z[1000 + 1];
 int toolpath2_t[1000 + 1];//単位は1us
 int bevel_f_b[1000 + 100];
 int bevel_f_x[1000 + 100];
 int bevel_f_z[1000 + 100];
 int bevel_f_t[1000 + 100];//単位は1us
 int bevel_r_b[1000 + 100];
 int bevel_r_x[1000 + 100];
 int bevel_r_z[1000 + 100];
 int bevel_r_t[1000 + 100];//単位は1us

//粗削り回数

 //粗削り侵入速度係数(%)
int _roughIntoTimeEffect = 100;
//粗削り速度係数(A) (%)
int _roughCutTimeEffect = 100;
//粗削り速度係数(B)
double _roughCutTimeEffect2 = 1.0;
//粗削り回数の閾値(Vm)
int _roughCutTimeThre = 400;

//粗のツールパステーブルのインデックス番号
int pathTableIndex = 0;
//粗１切込み量(um)
int _roughCut1Amount = 5000;
//粗削り 1周の時間の範囲(ms) 材質ごと。0 なら制限なし
//  最長 > 0 かつ 回数Auto のときは「全周回が最長以下になる最小の回数」を自動で決める
int _roughLapMinMs = 0;
int _roughLapMaxMs = 0;
//粗削り B軸速度の式（材質ごと、ツール画面 粗のダイアログ）2026-12-09
//  負荷 L = vm × (r/25mm)^m 、1点の時間 T(ms) = _roughSpeedA × L^b
RoughSpeedParam _roughSpeed = { 10, 0.0, 1.0, 0.0 };
double _roughSpeedABase = 0.0;  //段階10の a (ms/mm3)。speed_a=0 なら 24.5×(A/100)^B
double _roughSpeedA = 0.0;      //段階をかけた a' (ms/mm3)
//仕上げ速度
int _finishCutTime = 20000;

//参考切削時間計算用
int cuttingTime[5];
int loopCount;

// SIN,COSテーブル定義
float sinTable[TPATH_LEN];
float cosTable[TPATH_LEN];

//
toolPath::toolPath()
{
    //特になし
}

///
/// \brief マテリアルサイズをチェック
/// \param whichData false=非実測のマテリアルサイズを参照、true=実測値を参照
/// \return  false/true
///
bool toolPath::CheckMaterialSize(bool whichData)
{
    qDebug() << "***** CheckMaterialSize() *****";
    int *materialR = new int[TPATH_LEN];
    //実測値なら
    if(whichData){
        memcpy(materialR, material_data,  sizeof(int) * TPATH_LEN);
      // std::reverse(materialR, materialR + TPATH_LEN);  // 順序を逆にする
    }
    //非実測のマテリアルサイズを参照
    else{
        //マテリアルデータを作る（SLENGTHポイントの直径=MaterialSizeの円 単位um）
        for (int i = 0; i < TPATH_LEN; i++) {
            materialR[i] = (int)(DATA_3D->material_diameter / 2.0 * 1000.0);  // um
        }
    }
    Side lens_side = Global::lensSide;  //どっちのレンズ？

    //描画データからターゲットのRを取り出す >>in_rr
    int* in_rr = new int[ORGN_LEN];
    for (int i = 0; i < ORGN_LEN; ++i)
    {  //★10倍してumにする
        in_rr[i] = DATA_2D->orgPolarCoords[lens_side][i] * 10;
    }
    //VCA配列を 逆転&位相変換 する
    DataReverse(in_rr); // um なので注意

    ///////レイアウト情報をチェック/////
    // DBL
    int dbl   = DATA_2D->DBL * 1000;
    //ΔDT
    int dep = (int)(DATA_2D->epHeights[lens_side] * 1000);
    //HBOX
    int hvox = DATA_2D->lensOrgArea[lens_side].width() * 10;
    //ΔPD
    int dpd = (hvox / 2) + (dbl / 2) - (DATA_2D->pupilDistances[lens_side] * 1000);
    {//デバッグ
        // int pDistR = DATA_2D->pupilDistances[Side::Right] * 1000;   //R側PD
        // int pDistL = DATA_2D->pupilDistances[Side::Left] * 1000;    //L側PD
        // int pDistT = DATA_2D->pupilDistances[Side::RightAndLeft] * 1000; //両眼PD
        // qDebug() << "////////\nDBL:"  << dbl
        //                     << "\nHBOX:" << hvox
        //                     << "\npDistR:" << pDistR
        //                     << "\npDistL:" << pDistL
        //                     << "\npDistT:" << pDistT
        //                     << "\nPD:" << dpd
        //                     << "\nEP:" << dep
        //                     << " \n\\\\\\\\\\\\";
    }
    ///枠芯・光芯対応 start /////
    //中心点移動のための符号変換 （LRによって中心点移動のX側の符号が違うので）
    if(lens_side == Side::Right){
        dpd = -dpd;
        dep = -dep;
    }
    else{
        dpd = +dpd;
        dep = -dep;
    }
    //枠芯の場合
    if(Global::isFrameCenterMode == false){ //false=枠芯、true=光芯
        //マテリアルの中心点移動をする materialR -> material_r
        toolPath::shiftCenterPoint(dpd, dep, materialR, material_r);
        //元データの中心点移動をしない
        ; // in_rrTmp() のままなにもしない
    }
    //光芯の場合
    else{
        //マテリアルの中心点移動はしない →コピーするだけ materialR -> material_r
        memcpy(material_r, materialR,  sizeof(int) * TPATH_LEN);
        //元データの中心点移動をする
        toolPath::shiftCenterPoint(dpd, dep, in_rr, in_rr);
    }
    delete[] materialR;       // 配列を解放
    materialR = nullptr;      // 二重解放やダングリングポインタを防ぐ
    ///枠芯光芯 end ////////////
    //サイズが足りているかチェック
    for (int i = 0; i < TPATH_LEN; i++)  {
    //  if (in_rr[i] >= materialR[i]) { バグ20261125
        if (in_rr[i] >= material_r[i]) {
            return false; //足らない
        }
    }
    delete[] in_rr;           // 配列を解放
    in_rr = nullptr;          // 二重解放やダングリングポインタを防ぐ
    return true;
}

//高速サイン計算
float toolPath::mySin(int angle)
{
    return sinTable[angle];
}

//高速コサイン計算
float toolPath::myCos(int angle)
{
    return cosTable[angle];
}

// SIN,COSテーブル初期化関数
void toolPath::InitSinCosTable()
{
    //float PI =	3.141592;
    float theta;
    for (int i = 0; i < TPATH_LEN; i++)
    {
        theta = 2.0 * PI * (float)(i) / (float)TPATH_LEN;
        sinTable[i] = sin(theta);
        cosTable[i] = cos(theta);
    }
}

//以下、オフセット関数 ////////

#define MAX_VERTICES 1024
// 事前計算用の辺データ配列（スタック節約のため static 配置）
static double seg_ax[MAX_VERTICES], seg_ay[MAX_VERTICES];
static double seg_bx[MAX_VERTICES], seg_by[MAX_VERTICES];
static double seg_vx[MAX_VERTICES], seg_vy[MAX_VERTICES];
static double seg_c2[MAX_VERTICES], seg_inv_c2[MAX_VERTICES];
static double seg_min_x[MAX_VERTICES], seg_max_x[MAX_VERTICES];
static double seg_min_y[MAX_VERTICES], seg_max_y[MAX_VERTICES];

typedef struct {
    double x;
    double y;
} Point;

Point make_point(double x, double y) {
    Point p;
    p.x = x;
    p.y = y;
    return p;
}

Point normalize(Point v) {
    double len = hypot(v.x, v.y);
    if (len < 1e-9) {
        return make_point(0.0, 0.0);
    }
    return make_point(v.x / len, v.y / len);
}

// 多角形の重心を計算する補助関数
Point compute_centroid(const Point* poly, int n) {
    double cx = 0.0, cy = 0.0;
    double area = 0.0;
    int i;
    for (i = 0; i < n; i++) {
        int next = (i + 1) % n;
        double cross = (poly[i].x * poly[next].y) - (poly[next].x * poly[i].y);
        area += cross;
        cx += (poly[i].x + poly[next].x) * cross;
        cy += (poly[i].y + poly[next].y) * cross;
    }
    if (fabs(area) < 1e-9) {
        cx = 0.0; cy = 0.0;
        for (i = 0; i < n; i++) {
            cx += poly[i].x;
            cy += poly[i].y;
        }
        return make_point(cx / n, cy / n);
    }
    area *= 0.5;
    return make_point(cx / (6.0 * area), cy / (6.0 * area));
}

// 1本の辺 k と点 p の距離の2乗を高速に計算するインライン関数的な補助関数
static double dist_sq_to_segment(Point p, int k) {
    double wx = p.x - seg_ax[k];
    double wy = p.y - seg_ay[k];
    double c1 = seg_vx[k] * wx + seg_vy[k] * wy;
    double dx, dy;

    if (c1 <= 0.0) {
        return wx * wx + wy * wy;
    }
    if (c1 >= seg_c2[k]) {
        dx = p.x - seg_bx[k];
        dy = p.y - seg_by[k];
        return dx * dx + dy * dy;
    }
    // 割り算を使わず、事前計算した逆数を掛ける
    {
        double t = c1 * seg_inv_c2[k];
        dx = p.x - (seg_ax[k] + t * seg_vx[k]);
        dy = p.y - (seg_ay[k] + t * seg_vy[k]);
        return dx * dx + dy * dy;
    }
}

// 縮小時用：点 p が「すべての辺から abs_offset 以上離れているか」を高速判定
// 1つでも近い辺が見つかった瞬間に 0 を返して打ち切る
static int is_far_enough(Point p, int n, double target_dist_sq, int* hint_idx) {
    int i, k;
    int hint = *hint_idx;

    // 1. まず直前にヒットした辺（hint）とその前後をチェック（高確率で1発で終了する）
    if (dist_sq_to_segment(p, hint) < target_dist_sq) {
        return 0;
    }

    // 2. バウンディングボックスで枝刈りしながら残りの辺をチェック
    for (i = 0; i < n; i++) {
        k = (hint + i) % n;
        if (p.x < seg_min_x[k] || p.x > seg_max_x[k] ||
            p.y < seg_min_y[k] || p.y > seg_max_y[k]) {
            continue; // 枠外なら確実に離れているのでスキップ
        }
        if (dist_sq_to_segment(p, k) < target_dist_sq) {
            *hint_idx = k; // 次回のためにヒットした辺を記憶
            return 0;
        }
    }
    return 1;
}

// 拡大時用：点 p が「いずれかの辺から abs_offset 以内にあるか」を高速判定
static int is_close_enough(Point p, int n, double target_dist_sq, int* hint_idx) {
    int i, k;
    int hint = *hint_idx;

    if (dist_sq_to_segment(p, hint) <= target_dist_sq) {
        return 1;
    }

    for (i = 0; i < n; i++) {
        k = (hint + i) % n;
        if (p.x < seg_min_x[k] || p.x > seg_max_x[k] ||
            p.y < seg_min_y[k] || p.y > seg_max_y[k]) {
            continue;
        }
        if (dist_sq_to_segment(p, k) <= target_dist_sq) {
            *hint_idx = k;
            return 1;
        }
    }
    return 0;
}

// 高速版：閉じた図形を均等にオフセット（縮小・拡大）し、等角度で出力する関数
// offset > 0 : 内側へ縮小
// offset < 0 : 外側へ拡大
// 戻り値: 成功時は in_n (例: 1000)、縮小しすぎて中心まで消滅した場合は 0
int offset_closed_shape_fast(const Point* in_poly, int in_n, Point* out_poly, double offset) {
    Point center;
    double abs_offset, target_dist_sq;
    int i, iter;
    int hint_idx = 0;

    if (in_n < 3 || in_n > MAX_VERTICES) return 0;

    if (fabs(offset) < 1e-9) {
        for (i = 0; i < in_n; i++) out_poly[i] = in_poly[i];
        return in_n;
    }

    abs_offset = fabs(offset);
    target_dist_sq = abs_offset * abs_offset;

    // 1. 全辺のベクトル・逆数・バウンディングボックスを事前計算（最初の1回だけ）
    for (i = 0; i < in_n; i++) {
        int next = (i + 1) % in_n;
        double ax = in_poly[i].x, ay = in_poly[i].y;
        double bx = in_poly[next].x, by = in_poly[next].y;
        double vx = bx - ax, vy = by - ay;
        double c2 = vx * vx + vy * vy;

        seg_ax[i] = ax; seg_ay[i] = ay;
        seg_bx[i] = bx; seg_by[i] = by;
        seg_vx[i] = vx; seg_vy[i] = vy;
        seg_c2[i] = c2;
        seg_inv_c2[i] = (c2 > 1e-18) ? (1.0 / c2) : 0.0;

        seg_min_x[i] = ((ax < bx) ? ax : bx) - abs_offset;
        seg_max_x[i] = ((ax > bx) ? ax : bx) + abs_offset;
        seg_min_y[i] = ((ay < by) ? ay : by) - abs_offset;
        seg_max_y[i] = ((ay > by) ? ay : by) + abs_offset;
    }

    // 角度の基準点（重心）を計算（原点(0,0)固定にしたい場合は make_point(0.0, 0.0) に変更）
    center = compute_centroid(in_poly, in_n);

    // 縮小時：中心点そのものがすでに輪郭から offset 未満なら縮小不可
    if (offset > 0.0) {
        if (!is_far_enough(center, in_n, target_dist_sq, &hint_idx)) {
            return 0;
        }
    }

    // 2. 各ポイントの角度方向ごとに二分探索（24回で十分な精度）
    for (i = 0; i < in_n; i++) {
        double dx = in_poly[i].x - center.x;
        double dy = in_poly[i].y - center.y;
        double r_boundary = hypot(dx, dy);
        double dir_x, dir_y;
        double low, high, mid;

        if (r_boundary < 1e-9) {
            out_poly[i] = center;
            continue;
        }

        dir_x = dx / r_boundary;
        dir_y = dy / r_boundary;
        hint_idx = i; // 初期ヒントとして同じインデックスの辺を指定

        if (offset > 0.0) {
            // 縮小処理
            low = 0.0;
            high = r_boundary;
            for (iter = 0; iter < 24; iter++) {
                Point test_pt;
                mid = 0.5 * (low + high);
                test_pt = make_point(center.x + dir_x * mid, center.y + dir_y * mid);

                if (is_far_enough(test_pt, in_n, target_dist_sq, &hint_idx)) {
                    low = mid;
                }
                else {
                    high = mid;
                }
            }
            out_poly[i] = make_point(center.x + dir_x * low, center.y + dir_y * low);
        }
        else {
            // 拡大処理
            low = r_boundary;
            high = r_boundary + abs_offset * 2.0;
            while (is_close_enough(make_point(center.x + dir_x * high, center.y + dir_y * high),
                                   in_n, target_dist_sq, &hint_idx)) {
                low = high;
                high += abs_offset * 2.0;
            }
            for (iter = 0; iter < 24; iter++) {
                Point test_pt;
                mid = 0.5 * (low + high);
                test_pt = make_point(center.x + dir_x * mid, center.y + dir_y * mid);

                if (is_close_enough(test_pt, in_n, target_dist_sq, &hint_idx)) {
                    low = mid;
                }
                else {
                    high = mid;
                }
            }
            out_poly[i] = make_point(center.x + dir_x * low, center.y + dir_y * low);
        }
    }
    return in_n;
}

///
/// \brief Shapeデータをオフセットする
/// \param inR   :入力テーブル 1000ポイント、単位:1/100mm
/// \param outR  :出力テーブル 1000ポイント、単位:1/100mm
/// \param offset:オフセット値 マイナス=小さく、プラス=大きく、単位:1/100mm
///
void ShapeOffset(int inR[], int outR[], int offset)
{
    Point *inData = new Point[TPATH_LEN];
    Point *outData = new Point[TPATH_LEN];
    //入力ポイントを作る
    for (int i = 0; i < TPATH_LEN; ++i) {
        double theta = 2.0 * PI * (i) / (double)TPATH_LEN;
        inData[i].x = (double)inR[i] * sin(theta);
        inData[i].y = (double)inR[i] * cos(theta);
    }
    //オフセット関数
    offset_closed_shape_fast(inData, TPATH_LEN, outData, (double)(-offset));
    //出力ポイントを作る
    for (int i = 0; i < TPATH_LEN; ++i) {
        double len = hypot(outData[i].x, outData[i].y); //三平方の定理でX,YからRRを求める
        outR[i] = (int)len;
    }
    // //デバッグ
    // qDebug() << "inX,inY,outX,outY";
    // for (int i = 0; i < ORGN_LEN; ++i){
    //     qDebug() << inData[i].x << "," << inData[i].y << "," << outData[i].x << "," << outData[i].y;
    // }
    // 使い終わったら必ず delete[] で解放する
    delete[] inData;
    delete[] outData;
}

// オフセット関数 ここまで //////////////

//以下、凹形状があれば修正するファンクション ///////
// 外積の計算 (O -> A と O -> B)
static double cross(Point o, Point a, Point b) {
    return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
}

// 2点間の距離の2乗
static double dist_sq(Point a, Point b) {
    return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y);
}

// qsort用の比較関数
static int compare_points(const void* a, const void* b) {
    Point* p1 = (Point*)a;
    Point* p2 = (Point*)b;
    if (p1->x != p2->x) return (p1->x < p2->x) ? -1 : 1;
    if (p1->y != p2->y) return (p1->y < p2->y) ? -1 : 1;
    return 0;
}

// 点Pと線分ABの最短距離の2乗を求める関数
static double point_to_segment_dist_sq(Point p, Point a, Point b) {
    double ab_x = b.x - a.x;
    double ab_y = b.y - a.y;
    double len_sq = ab_x * ab_x + ab_y * ab_y;

    if (len_sq < 1e-12) return dist_sq(p, a);

    double t = ((p.x - a.x) * ab_x + (p.y - a.y) * ab_y) / len_sq;
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;

    Point proj = { a.x + t * ab_x, a.y + t * ab_y };
    return dist_sq(p, proj);
}

/**
 * 中心Cから点Pへ向かう半直線と、線分ABの交点を求める関数
 * 交差する場合は true を返し、out_pt に交点座標、out_dist にCからの距離を格納
 */
static int ray_segment_intersect(Point c, Point p, Point a, Point b, Point* out_pt, double* out_dist) {
    double r_dx = p.x - c.x;
    double r_dy = p.y - c.y;
    double r_len = hypot(r_dx, r_dy);
    if (r_len < 1e-12) return 0;

    // 単位方向ベクトル
    double ux = r_dx / r_len;
    double uy = r_dy / r_len;

    // 線分ABのベクトル
    double s_dx = b.x - a.x;
    double s_dy = b.y - a.y;

    // 外積による分母の計算（平行判定）
    double denom = ux * s_dy - uy * s_dx;
    if (fabs(denom) < 1e-12) return 0;

    double ca_x = a.x - c.x;
    double ca_y = a.y - c.y;

    // t: 半直線上の距離, u: 線分AB上の位置比率 (0.0 ～ 1.0)
    double t = (ca_x * s_dy - ca_y * s_dx) / denom;
    double u = (ca_x * uy - ca_y * ux) / denom;

    // 半直線の前方(t > 0)かつ、線分ABの範囲内(0 <= u <= 1)で交差しているか
    if (t > 0.0 && u >= -1e-9 && u <= 1.0 + 1e-9) {
        out_pt->x = c.x + t * ux;
        out_pt->y = c.y + t * uy;
        *out_dist = t;
        return 1;
    }
    return 0;
}

/**
 * 図形に指定した深さ以上の「凹み」があるかをチェックする関数
 *
 * @param poly      元の頂点配列（1000点など、データは変更されません）
 * @param n         頂点の数
 * @param min_depth 無視する微細なでこぼこの許容深さ（これより深い凹みがあればtrue）
 * @return          凹みがあれば true (1)、なければ false (0)
 */
bool has_concavity(const Point* poly, int n, double min_depth)
{
    if (n < 4) return false;

    // 1. 凸包を計算するためにソート用配列を作成
    Point* sorted = (Point*)malloc(sizeof(Point) * n);
    if (!sorted) return false; // メモリ確保失敗時の安全対策
    for (int i = 0; i < n; i++) sorted[i] = poly[i];
    qsort(sorted, n, sizeof(Point), compare_points);

    // 2. モノトーンチェーン法で凸包を作成
    Point* hull = (Point*)malloc(sizeof(Point) * (2 * n));
    if (!hull) {
        free(sorted);
        return false;
    }

    int k = 0;
    for (int i = 0; i < n; i++) {
        while (k >= 2 && cross(hull[k - 2], hull[k - 1], sorted[i]) <= 0) k--;
        hull[k++] = sorted[i];
    }
    for (int i = n - 2, t = k + 1; i >= 0; i--) {
        while (k >= t && cross(hull[k - 2], hull[k - 1], sorted[i]) <= 0) k--;
        hull[k++] = sorted[i];
    }
    int hull_count = k - 1;

    // 3. 凹み判定（距離の2乗で比較してsqrtの計算コストを削減）
    double threshold_sq = min_depth * min_depth;
    bool found_concave = false;

    for (int i = 0; i < n; i++) {
        Point p = poly[i];
        double min_dist_sq = 1e30;

        // 凸包の最も近い辺までの距離を探す
        for (int j = 0; j < hull_count; j++) {
            Point a = hull[j];
            Point b = hull[(j + 1) % hull_count];
            double d_sq = point_to_segment_dist_sq(p, a, b);
            if (d_sq < min_dist_sq) {
                min_dist_sq = d_sq;
            }
        }

        // 凸包の境界からの距離が閾値を超えていれば「凹みあり」と確定
        if (min_dist_sq > threshold_sq) {
            found_concave = true;
            break; // 1箇所でも見つかれば即終了
        }
    }

    free(sorted);
    free(hull);
    return found_concave;
}

// 点Pを線分AB上に垂線を下ろして投影する関数
Point project_point_on_segment(Point p, Point a, Point b) {
    double ab_x = b.x - a.x;
    double ab_y = b.y - a.y;
    double len_sq = ab_x * ab_x + ab_y * ab_y;

    if (len_sq < 1e-12) return a; // AとBが同じ点の場合

    // 線分AB上の位置比率 t (0.0 ～ 1.0) を計算
    double t = ((p.x - a.x) * ab_x + (p.y - a.y) * ab_y) / len_sq;
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;

    Point proj = { a.x + t * ab_x, a.y + t * ab_y };
    return proj;
}


/**
 * 等角度を保ったまま、凹みを埋めて平らにする関数
 *
 * @param poly      元の頂点配列（1000点など、等角度の並び順が維持されます）
 * @param n         頂点の数
 * @param center    角度の基準となる中心座標（メガネレンズのボクシング中心や原点など）
 * @param min_depth 無視する微細なでこぼこの許容深さ
 */
void fill_concavities_equiangular(Point* poly, int n, Point center, double min_depth) {
    if (n < 4) return;

    // 1. 凸包を計算
    Point* sorted = (Point*)malloc(sizeof(Point) * n);
    if (!sorted) return;
    for (int i = 0; i < n; i++) sorted[i] = poly[i];
    qsort(sorted, n, sizeof(Point), compare_points);

    Point* hull = (Point*)malloc(sizeof(Point) * (2 * n));
    if (!hull) {
        free(sorted);
        return;
    }

    int k = 0;
    for (int i = 0; i < n; i++) {
        while (k >= 2 && cross(hull[k - 2], hull[k - 1], sorted[i]) <= 0) k--;
        hull[k++] = sorted[i];
    }
    for (int i = n - 2, t = k + 1; i >= 0; i--) {
        while (k >= t && cross(hull[k - 2], hull[k - 1], sorted[i]) <= 0) k--;
        hull[k++] = sorted[i];
    }
    int hull_count = k - 1;

    // 2. 各点の角度を保ったまま、凸包との交点へ移動
    for (int i = 0; i < n; i++) {
        Point p = poly[i];
        double orig_dist = hypot(p.x - center.x, p.y - center.y);

        // 中心から点pを通る半直線と、凸包の各辺との交点を探す
        for (int j = 0; j < hull_count; j++) {
            Point a = hull[j];
            Point b = hull[(j + 1) % hull_count];
            Point hit_pt;
            double hit_dist;

            if (ray_segment_intersect(center, p, a, b, &hit_pt, &hit_dist)) {
                // 凸包までの距離の方が、元の点より min_depth 以上外側にある場合（＝凹んでいる）
                if (hit_dist - orig_dist > min_depth) {
                    poly[i] = hit_pt;
                }
                break; // 凸包と半直線の交点は1つだけなので見つかればループを抜ける
            }
        }
    }

    free(sorted);
    free(hull);
}
///
/// \brief 図形に指定した深さ以上の「凹み」があるかをチェックして凹があれば平に修正する
/// \param rr 凹があれば書き換える
/// \param xx 凹があれば書き換える
/// \param yy 凹があれば書き換える
/// \return
///
bool ConcaveCheckAndUpdate(int rr[])
{
    Point *lens_points = new Point[TPATH_LEN];
    //入力ポイントを作る
    for (int i = 0; i < TPATH_LEN; ++i) {
        double theta = 2.0 * PI * (double)(i) / (double)TPATH_LEN;
        lens_points[i].x = (double)rr[i] * sin(theta);
        lens_points[i].y = (double)rr[i] * cos(theta);
    }
    //0.1mm以上の凹があればtrue
    if (has_concavity(lens_points, TPATH_LEN, 100)) {
        qDebug("Exist BOKO so chenged shape");
        //凹を平に修正
        Point center = {0.0, 0.0}; //原点から
        fill_concavities_equiangular(lens_points,TPATH_LEN, center, 100);
        //Point を Rに変換して戻す
        for (int i = 0; i < TPATH_LEN; ++i) {
            rr[i] = sqrt(lens_points[i].x * lens_points[i].x + lens_points[i].y * lens_points[i].y);
        }
        delete[] lens_points;
        return true;
    } else {
        //qDebug("Not Concave");
        delete[] lens_points;
        return false;
    }
}

//ここまで////////

///
/// \brief ある配列の第一象限中で最大値のインデックス
/// \param arr
/// \param n
/// \return
///
int getRRmax(int arr[], int n) {
    int max_index = 0;

    for (int i = 1; i < n / 4; i++) {
        if (arr[i] > arr[max_index]) {
            max_index = i;
        }
//        qDebug() << i << "," << arr[i];
    }
    return max_index;
}

/**
 * 始点 (X=0, Y0) からShapeの第一象限に線を引いたとき、接線のポイントを求める
 *
 * @param xx[],yy[]   元の凸形状の1000点 (インデックス0が12時、時計回り、中心角等間隔)のX,Y
 * @param n           総点数 (1000)
 * @param Y0          始点のY座標 (src_pts.y より十分大きい値)
 * @param out_count   生成された点の個数 (インデックス 0 ～ 接点k までの k+1 個)
 * @return            成功したら true
 */
bool generate_tangent_points_cw( const int xx[], const int yy[], int n, int Y0, int* out_count)
{
    int best_idx = -1;

    // 1. 時計回りなので、第1象限はインデックス 1 から n/2 未満の範囲に存在する
    int max_search = n / 2;

    for (int i = 1; i < max_search; i++) {
        // x <= 0 に到達したら第1象限を抜けたので終了
        if (xx[i] <= 0) {
            if (best_idx != -1) break;
            continue;
        }

        if (best_idx == -1) {
            best_idx = i;
        }
        else {
            // 傾き比較: (y_i - Y0)/x_i > (y_best - Y0)/x_best
            int lhs = (yy[i]        - Y0) * xx[best_idx];
            int rhs = (yy[best_idx] - Y0) * xx[i];

            if (lhs > rhs) {
                best_idx = i;
            }
            else if (lhs < rhs) {
                // 凸形状のため、傾きが減少に転じた時点で best_idx が接点と確定
                break;
            }
        }
    }
    if (best_idx == -1) {
        return false;
    }
    *out_count = best_idx + 1;
    return true;
}





//
// 1ステップ半時計回りで極座標を回してX,Y座標を再計算する
//
void rotate_shape_data(const int dataLen, int *rdata, int *xdata, int *ydata, int fromP, int toP )
{
    //float PI =	3.141592;
    static int* rr = new int[dataLen];
    int i, j, k;
    float theta;
    //コピー
    memcpy(rr, rdata, sizeof(int) * dataLen);
    //1進める
    for(i = 1, j = 0; j < dataLen; ++i, ++j)
    {
        if(i>= dataLen){
            k=i- dataLen;
        }
        else{
            k=i;
        }
        rdata[j]=rr[k];
        if(j > fromP || j < toP){
        //  theta = (float)2 * PI * (float)j / (float)dataLen;
        //  xdata[j] = (int)((float)rdata[j] * std::sin(theta));
        //  ydata[j] = (int)((float)rdata[j] * std::cos(theta));
            xdata[j] = (rdata[j] * sinTable[j]);
            ydata[j] = (rdata[j] * cosTable[j]);
        }
    }
}


//ここからツールパスのコード//////////


/// 削点を探す ★切削は12時の位置から始める★  ////
/// in : toolr  砥石の半径(um)
/// in : inR[]  ターゲットの半径(um)
/// in : inX[]  ターゲットのX座標(um)
/// in : inY[]  ターゲットのY座標(um)
///	out: outX[] X補正値（＋レンズ中心からの距離＋砥石半径＝レンズ中心から砥石中心までの距離）
/// out: outZ[] Z値（いまのところ未使用=常時0）
/// out: sakuP[]削点のポイント
int toolPath::calcToolPath(int toolr, int* inR, int* inX, int* inY, int* outX, int* outZ, int* sakuP )
{
    int PITCH = 10;
    int FROM_P = TPATH_LEN / 4 * 3;
    int TO_P   = TPATH_LEN / 4;
    int MODE_SEARCH =0;
    int MODE_PITCH	= 1;
    int MODE_ADJUST =2;
    int M_POINT = 0; //(TPATH_LEN / 4); //測定ポイント 4800/4=1200
    int i, j, n, rn, ln, rcnt, lcnt, zp;
    bool rout, lout;
    int mode, judge;        //モード、判定フラグ
    float toolcenterX, toolcenterY;	//工具円の中心 x,y
    float renzshapeX, renzshapeY;	//当該ポイントx,y
    int ptc, center;        //ピッチ数とセンター差分
    float P, a, b;
    a = (float)toolr;
    b = (float)toolr * cos(TOOL_ANGLE);
    ptc = center = 0;  //ピッチと左右センター差分をリセット
   // int rnmax = 0, rnmin = TPATH_LEN, lnmax = 0, lnmin =TPATH_LEN;
    loopCount = 0;
    float tmpD = cos(TOOL_ANGLE);
    static int nMax;
    //////////////////////////////////////////////////////////////////////////////////////////////
    //全周で・・・
    //////////////////////////////////////////////////////////////////////////////////////////////
    nMax = 0;
    for (i = 0; i < TPATH_LEN; ++i) {
        mode = MODE_SEARCH;	//最初は接触点サーチモード
        ///////////////////////////////////////////////////
        //中心からの距離を離していく （ptcを増加）
        // ★ptc=0から開始すると最初の値(1/4周時点）のptcが０になってしまうバグの苦しい対策としてptc=10から始める★調査要★
        ///////////////////////////////////////////////////
        for (j = 0, ptc = 0 ; ; ++j, ptc++) {
            judge = false;
            //工具円の中心を求めるt
            toolcenterX = 0.f; //使わないけど
            toolcenterY = (float)(inR[M_POINT] + (float)(ptc * PITCH) + (float)toolr * tmpD);
            rcnt = lcnt = 0;			//獲得カウントをリセット
            rout = lout = false;		//外側フラグをOFF
            ///////////////////////
            //左右に振る
            ///////////////////////
            for (n = 0;; ++n) {
                if (n >= TPATH_LEN / 4) { //
              //if (n >= TPATH_LEN / 7) {
                    qDebug("furigataranai !!");
                    return false;
                }
                //右用のカウント
                rn = M_POINT + n + center;
                if (rn >= TPATH_LEN) {
                    rn -= TPATH_LEN;
                }
                else if (rn < 0)
                {
                    rn += TPATH_LEN;
                }
                // if (rn > rnmax) rnmax = rn;
                // if (rn < rnmin) rnmin = rn;
                //左用のカウント
                ln = M_POINT - n + center;
                if (ln >= TPATH_LEN)
                {
                    ln -= TPATH_LEN;
                }
                else if (ln < 0)
                {
                    ln += TPATH_LEN;
                }
                // if (ln > lnmax) lnmax = ln;
                // if (ln < lnmin) lnmin = ln;
                //新設エラー ///////
                if ((rn <= FROM_P && rn >= TO_P) || (ln <= FROM_P && ln >= TO_P)) {
                    qDebug() << "X,Y No Zahyou!! rn:" << rn << " ln:" << ln;
                    return false;
                }
                //右をチェック
                renzshapeX = (float)inX[rn];
                renzshapeY = toolcenterY - (float)inY[rn];
                //工具円の内部かどうか？
                P = (renzshapeX * renzshapeX) / (a * a) + (renzshapeY * renzshapeY) / (b * b) - 1;
                if (P <= 0) {
                    ++rcnt; //内部なら右獲得数を＋＋
                }
                else {
                    rout = true;
                }
                //左をチェック
                renzshapeX = (float)inX[ln];
                renzshapeY = toolcenterY - (float)inY[ln];
                //工具円の内部かどうか？
                P = (renzshapeX * renzshapeX) / (a * a) + (renzshapeY * renzshapeY) / (b * b) - 1;
                if (P <= 0) {
                    ++lcnt; //内部なら左獲得数を＋＋
                }
                else {
                    lout = true;
                }
                //両方ハズれたら、左右カウントを見てどっち側に食い込んでいるか決める
                if (rout == true && lout == true) {
                    //最初からどっちもかすっていないならピッチを減らしてトライ
                    if (mode == MODE_SEARCH && rcnt == 0 && lcnt == 0) {
                        ptc -= 4;
                        //qDebug() << "ptc" << ptc;
                        break;
                    }
                    //ptcを増加していってどっちもかすらないならptcを2戻してcenter調整モードへ
                    if (mode == MODE_PITCH && rcnt == 0 && lcnt == 0) {
                        ptc -= 2;
                        mode = MODE_ADJUST;
                        break;
                    }
                    //MODE_ADJUSTで左右1個でもかすったらそこが削点だ!
                    if (mode == MODE_ADJUST && (rcnt != 0 || lcnt != 0)) {
                        judge = true;
                        break;
                    }
                    //右の方が多いなら右に進めて次のピッチへ
                    if (rcnt > lcnt) {
                        mode = MODE_PITCH;
                        ++center;
                        break;
                    }
                    //左の方が多いなら左に進めて次のピッチへ
                    else if (rcnt < lcnt) {
                        mode = MODE_PITCH;
                        --center;
                        break;
                    }
                    //左右同数ならそのまま次のピッチへ
                    else {
                        mode = MODE_PITCH;
                        break;
                    }
                }
                ++loopCount;
            }
            if(nMax < n) nMax = n;
           // qDebug() << "rnMin" << rnMin << "rnMax" << rnMax << "lnMin" << lnMin << "lnMax" << lnMax;;
            ++loopCount;

            //左右に振るループ終わり/////////////////////

            //削点決定////
            if (judge == true) {
                outX[i] = ptc * PITCH;		//X補正値
                //  outP[i] = center;		//ポイントズレ 特に必要ない
                //Z計算
                int centerX = center;
                if(centerX < 0) centerX += TPATH_LEN;
                float dzd = (toolcenterX - (float)inX[M_POINT + centerX]) * tan(TOOL_ANGLE);
                zp = i + center;
                if (zp >= TPATH_LEN) {
                    zp = zp - TPATH_LEN;
                }
                else if (zp < 0) {
                    zp = TPATH_LEN + zp;
                }
                //削点ポイント記録
                sakuP[i] = zp;
                //Zデータの出力 ★いまのところ常時0
                outZ[i] = 0;  //testdata_Z[zp] - ((int)zoffset - (int)dzd);  //Z値
                break;
            }/////////////
        }
        //中心からの距離を離していくループ終わり//////////////
        //qDebug() << ln << "," << rn ;

        //図形を回転させる（1ステップ半時計回りで極座標を回してX,Y座標を再計算）inZ座標は回さない
        rotate_shape_data(TPATH_LEN, inR, inX, inY, FROM_P, TO_P);
    }
    qDebug() << "NMAX=" << nMax ;
    ///全周ループ////////////////////////////////////////////////////////////////////
    //qDebug() << "******loopCount:" << loopCount;
    return true;
}

/////////////////////////////////////////////////////////////////////////
/////ここから切削体積計算/////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////

/// <summary>
/// あるカーブ値のレンズ中心からの距離での(レンズ頂点からの)前面高さ
/// </summary>
/// <param name="Curve"> カーブ値</param>
/// <param name="inR">   中心からの距離(um)</param>
/// <param name="height">厚み(um)</param>
/// <return>heightがマイナスになったらFalseを返す</return>
bool calcLensHeightS(double Curve, int inR, int* height)
{
    double theta, tmpC;
    int centerThickness = 0;
    //0割り算対策
    if (Curve <= 0) Curve = 0.1;
    //カーブ値から半径へ変換する
    int lens = (int)(1.0 / Curve * 523000.0);
    //極座標Xから各稜線のθを求めて高さを求める
    theta = asin((double)inR / (double)lens);
    tmpC = lens * cos(theta);
    *height = (int)(lens - tmpC) + centerThickness;
    if (*height < 0)
    {
        return false;
    }
    return true;
}

/// <summary>
/// レンズの（中心からの距離xの場所の）厚みを求める（半径ベース）
/// </summary>
/// <param name="frontCurve">前面カーブ値</param>
/// <param name="rearCurve">後面カーブ値</param>
/// <param name="centerThickness">中心厚を設定する(um)</param>
/// <param name="inR">中心からの距離(um)</param>
/// <param name="thickness">厚み(um)</param>
/// <return>thicknessがマイナスになったら(1)にして（プラスレンズの場合外径が大きくなると薄くなるので）Falseを返す</return>
bool calcLensHhicknessBaseR(double frontCurve, double rearCurve, int centerThickness, int inR, int* thickness)
{
    double theta, tmpC;
    //0割り算対策
    if (frontCurve <= 0) frontCurve = 0.1;
    if (rearCurve <= 0) rearCurve = 0.1;

    //カーブ値から半径へ変換する
    int lens_fr = (int)(1.0 / frontCurve * 523000.0);
    int lens_rr = (int)(1.0 / rearCurve * 523000.0);

    //極座標Xから各稜線のθを求めて厚みを求める
    //前面の高さ
    theta = asin((double)inR / (double)lens_fr);
    tmpC = lens_fr * cos(theta);
    int z_f = (int)(lens_fr - tmpC) + 0;
    //後面の高さ
    theta = asin((double)inR / (double)lens_rr);
    tmpC = lens_rr * cos(theta);
    int z_r = (int)(lens_rr - tmpC) + centerThickness;
    //厚みを返す
    *thickness = z_r - z_f;
    if (*thickness < 0)
    {
        *thickness = 1;
        return false;
    }
    return true;
}


/// <summary>
/// レンズの（中心からの距離xの場所の）厚みを求める（X,Y座標ベース）calcLensHeight()を参考
/// </summary>
/// <param name="frontCurve">前面カーブ値</param>
/// <param name="rearCurve">後面カーブ値</param>
/// <param name="centerThickness">中心厚(um)</param>
/// <param name="pX">求めるポイントのX座標(um)</param>
/// <param name="pY">求めるポイントのY座標(um)</param>
/// <param name="inR">中心からの距離(um)</param>
/// <param name="biasX">中心点移動 X方向(um)</param>
/// <param name="biasY">中心点移動 Y方向(um)</param>
/// <param name="thickness">厚みを返す(um)</param>
/// <return>thicknessがマイナスになったら（プラスレンズの場合外径が大きくなると薄くなるので）Falseを返す</return>
bool calcLensHhickness(double frontCurve, double rearCurve, int centerThickness, int pX, int pY,  int biasX, int biasY, int* thickness)
{
    double theta, tmpC;
    //0割り算対策
    if (frontCurve <= 0) frontCurve = 0.1;
    if (rearCurve <= 0) rearCurve = 0.1;

    //カーブ値から半径へ変換する
    int lens_fr = (int)(1.0 / frontCurve * 523000.0);
    int lens_rr = (int)(1.0 / rearCurve * 523000.0);

    // //極座標Xから各稜線のθを求めて厚みを求める
    // //前面の高さ
    // theta = asin((double)inR / (double)lens_fr);
    // tmpC = lens_fr * cos(theta);
    // int z_f = (int)(lens_fr - tmpC) + 0;
    // //後面の高さ
    // theta = asin((double)inR / (double)lens_rr);
    // tmpC = lens_rr * cos(theta);
    // int z_r = (int)(lens_rr - tmpC) + centerThickness;

    //中心を移動させて、その中心からの指定ポイントまでの長さを求める
    int len = (sqrt(pow(pX - biasX, 2.0) + pow(pY - biasY, 2.0))); // um
    //極座標Xから各稜線のθを求めて厚みを求める
    //前面の高さ
    theta = asin((double)len / (double)lens_fr);
    tmpC = lens_fr * cos(theta);
    int z_f = (int)(lens_fr - tmpC) + 0;
    //後面の高さ
    theta = asin((double)len / (double)lens_rr);
    tmpC = lens_rr * cos(theta);
    int z_r = (int)(lens_rr - tmpC) + centerThickness;
    //厚みを返す
    *thickness = z_r - z_f;
    if (*thickness < 0)
    {
        return false;
    }
    return true;
}


/// <summary>
/// int[]型の移動平均  コピー元とコピー先は同じでもOK！
/// 12時の位置で閉じていない形状の場合は起点と終点を跨がない
/// </summary>
/// <param name="len"></param>
/// <param name="dst">コピー先</param>
/// <param name="src">コピー元</param>
/// <param name="with">with=0の時はコピーするだけ </param>
void toolPath::intLPF(int len, int dst[], int src[], int with)
{
    int i, j, pp1, pp2;
    int rbf;
    int avewidth;
    bool noClosed; //12時の位置で閉じた形状かどうか？
    //メモリの確保
    int* tmpfuf = (int*)malloc(sizeof(int) * len);

    if (with == 0)
    {
        for (i = 0; i < len; ++i)
        {
            dst[i] = src[i];
        }
        return;
    }
    avewidth = with / 2;
    if(abs(src[len - 1] - src[0]) > 1000) noClosed = true;
    else                                  noClosed = false;
    for (i = 0; i < len; ++i)
    {
        rbf = 0;
        //現在よりAVEWIDTH個前の値から現在までの平均を算出
        for (j = 0; j < avewidth; ++j)
        {
            pp1 = i - j;
            if (pp1 < 0)
            {
                if(noClosed)
                    pp1 = 0;
                else
                    pp1 = pp1 + len;
            }
            rbf += src[pp1];  //加算
        }
        //現在+1よりAVEWIDTH個後ろの値から現在までの平均を算出
        for (j = 1; j < avewidth + 1; ++j)
        {
            pp2 = i + j;
            if (pp2 >= len)
            {
                if(noClosed)
                    pp2 = 0;
                else
                    pp2 = pp2 - len;
            }
            rbf += src[pp2];  //加算
        }
        // 割る
        tmpfuf[i] = (int)(rbf / with);
    }
    //dstにコピー
    for (i = 0; i < len; ++i)
    {
        dst[i] = tmpfuf[i];
    }
    std::free(tmpfuf);
}

/// <summary>
/// double[]型の移動平均  コピー元とコピー先は同じでもOK！
/// ★テーブルはリングバッファを想定していないので０ポイントを跨がない仕様に変更★
/// </summary>
/// <param name="len"></param>
/// <param name="dst"></param>
/// <param name="src"></param>
/// <param name="with">with=0の時はコピーするだけ </param>
static void doublelLPF(int len, double dst[], double src[], int with)
{
    int i, j, pp1, pp2;
    double rbf;
    double avewidth;
    //メモリの確保
    double* tmpfuf = (double*)malloc(sizeof(double) * (double)len);

    if (with == 0)
    {
        for (i = 0; i < len; ++i)
        {
            dst[i] = src[i];
        }
        return;
    }
    avewidth = with / 2;
    for (i = 0; i < len; ++i)
    {
        rbf = 0;
        //現在よりAVEWIDTH個前の値から現在までの平均を算出
        for (j = 0; j < avewidth; ++j)
        {
            pp1 = i - j;
            if (pp1 < 0)
            {
                pp1 = 0;
            }
            rbf += src[pp1];  //加算
        }
        //現在+1よりAVEWIDTH個後ろの値から現在までの平均を算出
        for (j = 1; j < avewidth + 1; ++j)
        {
            pp2 = i + j;
            if (pp2 >= len)
            {
                pp2 = len - 1;
            }
            rbf += src[pp2];  //加算
        }
        // 割る
        tmpfuf[i] = rbf / with;
    }
    //dstにコピー
    for (i = 0; i < len; ++i)
    {
        dst[i] = tmpfuf[i];
    }
    std::free(tmpfuf);
}

///
/// \brief データ1000から1000に引き延ばす（補完する）★コピーするだけ★
/// \param inArray
/// \param outArray
void dataExtend(int inArray[], int outArray[])
{
    if(ORGN_LEN == TPATH_LEN){
        for (int i = 0; i < TPATH_LEN; i++)
        {
            int j = i;
            outArray[i] = inArray[j];
        }
    }
    else{
        double interval = (double)ORGN_LEN / (double)TPATH_LEN; //0.625
        for (int i = 0; i < TPATH_LEN; i++)
        {
            int j = (int)((double)i *  interval);
            outArray[i] = inArray[j];
        }
    }
}

///
/// データ配列(TPATH_LEN)の要素を反転して90°遅らせる（OMA形式をFUJI形式に変換)
///
void toolPath::DataReverse(int *array)
{
    int i;
    int* temp = new int[TPATH_LEN];
    //位相を90°遅らせる
    for(i = 0; i < (TPATH_LEN * 3 / 4); ++i){
        temp[i] = array[(TPATH_LEN * 1 / 4) + i];
    }
    for( ;i < TPATH_LEN; ++i){
        temp[i] = array[i - (TPATH_LEN * 3 / 4)];
    }
    //方向を逆
    for(i=0; i<TPATH_LEN; ++i){
        array[TPATH_LEN - 1 - i] = temp[i];
    }
    delete[] temp;
}

///上記の引数の型ちがい
void toolPath::DataReverse(QPair<QVector<double>, QVector<double>> &points )
{
    int i;
    QPair<QVector<double>, QVector<double>> temp;
    //位相を90°遅らせる
    for(i = 0; i < (TPATH_LEN * 3 / 4); ++i){
        temp.first.append(points.first[(TPATH_LEN * 1 / 4) + i]);
        temp.second.append(points.second[(TPATH_LEN * 1 / 4) + i]);
    }
    for( ;i < TPATH_LEN; ++i){
        temp.first.append(points.first[i - (TPATH_LEN * 3 / 4)]);
        temp.second.append(points.second[i - (TPATH_LEN * 3 / 4)]);
    }
    //方向を逆
    for(i = 0; i < TPATH_LEN; ++i){
        points.first[TPATH_LEN - 1 - i] = temp.first[i];
        points.second[TPATH_LEN - 1 - i] = temp.second[i];
    }
}


/// <summary>
/// 中心点移動
/// 下記を参考に中心点移動を組み込む
/// C:\Users\VAIO\Documents\Visual Studio 2022\社内システム\DryEdger2\DryEdger2\Data.cs
/// </summary>
/// <param name="xsft">中心移動距離 X（プラスならX軸正方向に移動）</param>
/// <param name="ysft">中心移動距離 Y（プラスならY軸正方向に移動）</param>
/// <param name="inR">入力R</param>
/// <param name="outR">出力R</param>
void toolPath::shiftCenterPoint(int xsft, int ysft, int *inR, int *outR)
{
    const int dataLen =TPATH_LEN;
    //const double PI	=3.141592;
    int i, k;
    int step;
    int rr;
    float tan_theta;
    int zone, nextzone;
    int Xshift, Yshift;
    double theta;
    int* wkr = new int[dataLen];
    int* wkcount = new int[dataLen];
    int* outX = new int[dataLen];
    int* outY = new int[dataLen];

    //	Rからx, y　生成
    for (i = 0; i < dataLen; i++)
    {
        theta = 2.0 * PI * (double)i / dataLen;
        double xdata = (double)(inR[i] * sin(theta));
        double ydata = (double)(inR[i] * cos(theta));
        outX[i] = (int)xdata;
        outY[i] = (int)ydata;
    }
    //移動量
    Xshift = xsft;
    Yshift = ysft;
    // work buffer の初期化
    for (k = 0; k < dataLen; k++)
    {
        wkr[k] = 0;
        wkcount[k] = 0;
    }
    zone = 0;
    float dxx, dyy;
    for (i = 0; i < dataLen; i++)
    {
        dxx = outX[i] + Xshift;   // ラップ角補正後のXシフト
        dyy = outY[i] + Yshift;   // ラップ角補正後のYシフト
        rr = (int)sqrt(dxx * dxx + dyy * dyy);

        // トレース角補正
        nextzone = 0;
        // ゾーンを判定
        if (zone == 0 || zone == 2 || zone == 4)
        {
            tan_theta = dxx / dyy;
            if (tan_theta > 1.0) nextzone = 1;
            step = (int)((float)dataLen / (2.0 * PI) * atan(tan_theta) + 0.5);
        }
        else
        {
            tan_theta = dyy / dxx;
            if (tan_theta < -1.0) nextzone = 1;
            step = (int)(dataLen / 4 - (dataLen / (2.0 * PI) * atan(tan_theta) + 0.5));
        }
        // 絶対stepの算出    -1以上の数を２で割り、正しく切り下げする
        step = step + dataLen / 2 * ((zone + 2) / 2 - 1);
        zone = zone + nextzone;
        // step角補正
        k = (int)(((double)dataLen / (double)dataLen) * step);
        // looping
        if (k >= dataLen) k -= dataLen;
        if (k < 0) k += dataLen;
        // ----ベクトル補正-----
        wkr[k] += (int)rr;
        wkcount[k]++;
    }
    //-----	 2nd.step Vetcor Stylus Correction	-------
    {
        int first = 0, last = 0, next, diff;
        for (next = 0; next < dataLen; next += 1)
        {
            if (wkcount[next] != 0)
            {
                wkr[next] = wkr[next] / wkcount[next];
                first = last = next;
                break;
            }
        }
        for (next += 1; next < dataLen; next += 1)
        {
            if (wkcount[next] != 0)
            {
                wkr[next] = wkr[next] / wkcount[next];
                diff = next - last;
                for (i = 1; i < diff; i += 1)
                {
                    k = last + i;
                    wkr[k] = (wkr[last] * (diff - i) +
                              wkr[next] * i + diff / 2) / diff;
                }
                last = next;
            }
        }
        diff = dataLen + first - last;
        for (i = 1; i < diff; i += 1)
        {
            k = (last + i) % dataLen;
            wkr[k] = (wkr[last] * (diff - i) +
                      wkr[first] * i + diff / 2) / diff;
        }
    }
    for (i = 0; i < dataLen; ++i)
    {
        outR[i] = wkr[i];
    }
    delete[] wkr;
    delete[] wkcount;
    delete[] outX;
    delete[] outY;
}


///X,YからRを求める ここでRは10倍している
/// ★注意：データの並びはFUJI形式でないとデータが壊れるので注意★
void toolPath::Calc_R_From_XY(QPair<QVector<double>, QVector<double>> &points, int *outR)
{
    const int dataLen =TPATH_LEN;
    int i, k;
    int step;
    int rr;
    float tan_theta;
    int zone, nextzone;
    int* wkr = new int[dataLen];
    int* wkcount = new int[dataLen];
    int* outX = new int[dataLen];
    int* outY = new int[dataLen];

    //QPair<QVector<double>, QVector<double>> を outX,outYに展開
    for (i = 0; i < dataLen; i++) {
        outX[i] =  (int)(points.first[i]  * 10);
        outY[i] =  (int)(points.second[i] * 10);
    }
    // work buffer の初期化
    for (k = 0; k < dataLen; k++) {
        wkr[k] = 0;
        wkcount[k] = 0;
    }
    zone = 0;
    float dxx, dyy;
    for (i = 0; i < dataLen; i++){
        dxx = outX[i] + 0;   // ラップ角補正後のXシフト=0
        dyy = outY[i] + 0;   // ラップ角補正後のYシフト=0
        rr = (int)sqrt(dxx * dxx + dyy * dyy);
        // トレース角補正
        nextzone = 0;
        // ゾーンを判定
        if (zone == 0 || zone == 2 || zone == 4)
        {
            tan_theta = dxx / dyy;
            if (tan_theta > 1.0) nextzone = 1;
            step = (int)((float)dataLen / (2.0 * PI) * atan(tan_theta) + 0.5);
        }
        else
        {
            tan_theta = dyy / dxx;
            if (tan_theta < -1.0) nextzone = 1;
            step = (int)(dataLen / 4 - (dataLen / (2.0 * PI) * atan(tan_theta) + 0.5));
        }
        // 絶対stepの算出    -1以上の数を２で割り、正しく切り下げする
        step = step + dataLen / 2 * ((zone + 2) / 2 - 1);
        zone = zone + nextzone;
        // step角補正
        k = (int)(((double)dataLen / (double)dataLen) * step);
        // looping
        if (k >= dataLen) k -= dataLen;
        if (k < 0) k += dataLen;
        // ----ベクトル補正-----
        wkr[k] += (int)rr;
        wkcount[k]++;
    }
    //-----	 2nd.step Vetcor Stylus Correction	-------
    {
        int first = 0, last = 0, next, diff;
        for (next = 0; next < dataLen; next += 1)
        {
            if (wkcount[next] != 0)
            {
                wkr[next] = wkr[next] / wkcount[next];
                first = last = next;
                break;
            }
        }
        for (next += 1; next < dataLen; next += 1)
        {
            if (wkcount[next] != 0)
            {
                wkr[next] = wkr[next] / wkcount[next];
                diff = next - last;
                for (i = 1; i < diff; i += 1)
                {
                    k = last + i;
                    wkr[k] = (wkr[last] * (diff - i) +
                              wkr[next] * i + diff / 2) / diff;
                }
                last = next;
            }
        }
        diff = dataLen + first - last;
        for (i = 1; i < diff; i += 1)
        {
            k = (last + i) % dataLen;
            wkr[k] = (wkr[last] * (diff - i) +
                      wkr[first] * i + diff / 2) / diff;
        }
    }
    for (i = 0; i < dataLen; ++i) {
        outR[i] = wkr[i];
    }
    delete[] wkr;
    delete[] wkcount;
    delete[] outX;
    delete[] outY;
}

/// <summary>
/// C言語 円と円の交点 C言語サンプルコード
/// https://www.google.com/search?q=C%E8%A8%80%E8%AA%9E+%E5%86%86%E3%81%A8%E5%86%86%E3%81%AE%E4%BA%A4%E7%82%B9&oq=C%E8%A8%80%E8%AA%9E+%E5%86%86%E3%81%A8%E5%86%86%E3%81%AE%E4%BA%A4%E7%82%B9&gs_lcrp=EgZjaHJvbWUyBggAEEUYOdIBCjExNTEwajBqMTWoAgiwAgE&sourceid=chrome&ie=UTF-8
/// </summary>
int toolPath::getIntersection(Circle c1, Circle c2, double* x1, double* y1, double* x2, double* y2)
{
    double d2 = pow(c2.x - c1.x, 2) + pow(c2.y - c1.y, 2);
    double d = sqrt(d2);

    if (d > c1.r + c2.r || d < fabs(c1.r - c2.r) || d == 0) return 0; // 交点なし

    double a = (pow(c1.r, 2) - pow(c2.r, 2) + d2) / (2 * d);
    double h = sqrt(fmax(0, pow(c1.r, 2) - pow(a, 2)));
    double x3 = c1.x + a * (c2.x - c1.x) / d;
    double y3 = c1.y + a * (c2.y - c1.y) / d;

    *x1 = x3 + h * (c2.y - c1.y) / d;
    *y1 = y3 - h * (c2.x - c1.x) / d;
    *x2 = x3 - h * (c2.y - c1.y) / d;
    *y2 = y3 + h * (c2.x - c1.x) / d;
    return (h == 0) ? 1 : 2; // 接するなら1、2点なら2
}

/// <summary>
/// 切削量の計算（出力）
/// ★INデータとOUTデータは全部12時の位置が原点★
/// ★データは1000ポイント固定
/// </summary>
/// 入力----
/// <param name="materialR">素材の形状[1000] 中心からの距離(mm)/param>
/// <param name="targetR">目標の形状[1000] 中心からの距離(mm)</param>
/// <param name="toolX">ツール中心のX座標</param>
/// <param name="toolY">ツール中心のY座標</param>
/// <param name="sakuP">ポイントP2 切削ポイント（ターゲットと刃物が接触している点）/param>
/// <param name="ss">だんだん切込みするとき:true/param>
/// 出力----
/// <param name="vm_out">単位角度あたりの切削体積（モーメント重み付き）</param>
void toolPath::calcCutAmount(int materialR[], int targetR[], double toolX[], double toolY[], int sakuP[],double vm_out[], bool ss)
{
    const int data_len = TPATH_LEN;     // データ長 ★２次元配列をnewするのはめちゃくちゃ難しいのでとりあえず固定で★
    int i, j;
    double theta;
    double dx, dy;
    static double P2x[data_len],P2y[data_len];		// P2 レンズ中心を原点としたときの切削ポイントの座標
    static double P3x[data_len],P3y[data_len];		// P3 レンズ中心を原点としたときの侵入ポイントの座標
    static double Pmatx[data_len],Pmaty[data_len];	// Pmat マテリアルのX,Y座標
    static double Pfinx[data_len],Pfiny[data_len];  // Pfin 0切削予定のX,Y座標
    double thetaP2P3;
    double thetaP2P2;
    double thetaP3P3;
    double thetaP2;
    double thetaP3;
    double lenP2P2;	//P2,P2'間の距離
    double lenP3P3;	//P3,P3'間の距離
    double T_Rad = (double)_toolRadius / 1000.0;    //砥石の半径(mm)
    double L2;
    double L3;
    double t2;
    double t3;
    double Lx;
    double D2;
    double D3;
    static int pointP3[data_len];		// ポイントP3 侵入ポイント（マテリアル外接部と刃物が当たっている点）
    int pointP3_Rev;	//侵入完了時の反対側の侵入ポイント
    int pointP2_Rev = 0;	//侵入完了時の反対側の切削ポイント
    double toolStartP[2];	//侵入完了時の反対側の侵入ポイントの座標

    //マテリアルとターゲットの形状XYを求める
    for (i = 0; i < data_len; i++)
    {
        theta = 2.0 * PI * (double)(i) / (double)data_len;
        //マテリアルのX,Y座標
        Pmatx[i] = (double)materialR[i] * sin(theta) / 1000.0;
        Pmaty[i] = (double)materialR[i] * cos(theta) / 1000.0;
        //ターゲットのX,Y座標とR
        Pfinx[i] = (double)targetR[i] * sin(theta) / 1000.0;
        Pfiny[i] = (double)targetR[i] * cos(theta) / 1000.0;
    }

    //加工ポイントP2の座標
    for (i = 0; i < data_len; i++)
    {   //P2座標をP2ポイント、ターゲット座標から求める
        P2x[i] = Pfinx[sakuP[i]];
        P2y[i] = Pfiny[sakuP[i]];
    }

    //侵入点のポイントと座標を探します
    double xa, ya, xb, yb, xc, yc;
    int inp;
    bool cutEndSatate;
    for (i = 0; i < data_len; ++i)
    {
        inp = -1;
        //各ポイントのツール中心を原点に
        xa = toolX[i];
        ya = toolY[i];
        //マテリアルの点を時計回りに移動しながら
        for (j = i; ; ++j)
        {
            if (j >= data_len)
            {
                j -= data_len;
            }
            xb = Pmatx[j];
            yb = Pmaty[j];
            //マテリアルの点をツール中心からの座標に変換して
            xc = xa - xb;
            yc = ya - yb;
            //マテリアルの点がツール円の内部なら次のポイントへ
            // ★砥石が傾いている場合★
            // 楕円の公式 X^2 / a^2 + Y^2 / b^2 < 1  を満たせば楕円の内部
            double tool_angle = STONE_ANGLE * PI / 180.0;
            double toolr = (T_Rad);
            //楕円の長径と短径を求める
            double toolrA;
            double toolrB;
            //傾いた楕円の計算が難しいのでとりあえずA,Bで行く ( ﾉД`)ｼｸｼｸ…
            toolrB = toolr * cos(tool_angle);   //傾き18度の想定 X方向
            toolrA = toolr * cos(tool_angle);   //傾き18度の想定 Y方向
            if (((xc * xc) / (toolrA * toolrA) + (yc * yc) / (toolrB * toolrB)) < 1.0)
            {   //ツールの内部
                inp = j;
            }
            //マテリアルの点がツール円の外部になったらそこが侵入点です(P3はマテリアル外形ポイントとイコール）
            else
            {   //ツールの外部
                if (inp == -1)
                {
                    break;
                }
                P3x[i] = xb;  //マテリアル上の侵入ポイント X (P3はマテリアル外形ポイントとイコール）
                P3y[i] = yb;  //マテリアル上の侵入ポイント y (P3はマテリアル外形ポイントとイコール）
                pointP3[i] = j; //侵入ポイント( P3)

                //反対側の最初の侵入ポイントと砥石の中心座標を記録しておく 20260311
                if (i == 0) {
                    cutEndSatate = false;
                    pointP3_Rev = data_len - j;
                    toolStartP[0] = toolX[0];	//TOOL X =  0.0
                    toolStartP[1] = toolY[0];	//TOOL Y = 82.2

                }
                else if(pointP3[i] > pointP3_Rev || cutEndSatate) {
                    cutEndSatate = true;
                    if(pointP2_Rev == 0) pointP2_Rev = i; //２回実行しないように
                    //データが思わしくないので保留・・・・・・
                    Circle c1 = { toolStartP[0], toolStartP[1], (double)_toolRadius * cos(TOOL_ANGLE) / 1000.0 };
                    Circle c2 = { toolX[i], toolY[i], (double)_toolRadius * cos(TOOL_ANGLE) / 1000.0};
                    double x1 = 0.0, y1 = 0.0, x2 = 0.0, y2 = 0.0;
                    int num = getIntersection(c1, c2, &x1, &y1, &x2, &y2);
                    if (num > 0) {
                        if (x2 > 0.0) x2 = 0.0;
                        P3x[i] = x2;
                        P3y[i] = y2;
                    }
                    else {
                        printf("%d 交点なし\n", i);
                    }
                }
                break;
            }
        }
    }
    ///枠芯・光芯対応/////////
    Side lens_side = Global::lensSide;  //どっちのレンズ？
    int biasX, biasY;
    //レイアウト情報をチェック //////
    // DBL
    int dbl   = DATA_2D->DBL * 1000;
    //ΔDT
    int dep = (int)(DATA_2D->epHeights[lens_side] * 1000);
    //HBOX
    int hvox = DATA_2D->lensOrgArea[lens_side].width() * 10;
    //ΔPD
    int dpd = (hvox / 2) + (dbl / 2) - (DATA_2D->pupilDistances[lens_side] * 1000);
    {//デバッグ
        // int pDistR = DATA_2D->pupilDistances[Side::Right] * 1000;   //R側PD
        // int pDistL = DATA_2D->pupilDistances[Side::Left] * 1000;    //L側PD
        // int pDistT = DATA_2D->pupilDistances[Side::RightAndLeft] * 1000; //両眼PD
        // qDebug() << "////////\nDBL:"  << dbl
        //                     << "\nHBOX:" << hvox
        //                     << "\npDistR:" << pDistR
        //                     << "\npDistL:" << pDistL
        //                     << "\npDistT:" << pDistT
        //                     << "\nPD:" << dpd
        //                     << "\nEP:" << dep
        //                     << " \n\\\\\\\\\\\\";
    }
    //枠芯の場合
    if(Global::isFrameCenterMode == false){ //false=枠芯、true=光芯
        //中心点移動する
        biasX = dpd;
        biasY = dep;
    }
    //光芯の場合
    else{
        //中心点移動しない
        biasX = 0;
        biasY = 0;
    }

    for (i = 0; i < data_len; i++)
    {
#ifdef  WITH_MOMENT
        //L2,L3の長さを求める
        L2 = (sqrt(pow(P2x[i], 2.0) + pow(P2y[i], 2.0))); // mm
        L3 = (sqrt(pow(P3x[i], 2.0) + pow(P3y[i], 2.0))); // mm
#else
        L2 = L3 = 1.0;
#endif
        //Lxを円弧計算で求めない
        Lx = sqrt(pow(P3x[i] - P2x[i], 2.0) + pow(P3y[i] - P2y[i], 2.0)); // 単位mm
        // int l2 = (int)(L2 * 1000.0);
        // int l3 = (int)(L3 * 1000.0);
        int t2i = 0, t3i = 0;
        //t2を求める
        if (!calcLensHhickness(_frontCurve, _rearCurve, _centerThickness, (int)(P2x[i] * 1000), (int)(P2y[i] * 1000), biasX, biasY, &t2i))
        {
            printf("マテリアルサイズが大きすぎて外側の厚みがマイナスになります");
            return;
        }
        //t3を求める
        if (!calcLensHhickness(_frontCurve, _rearCurve, _centerThickness, (int)(P3x[i] * 1000), (int)(P3y[i] * 1000), biasX, biasY, &t3i))
        {
            printf("マテリアルサイズが大きすぎて外側の厚みがマイナスになります");
            return;
        }
        t2 = (double)(t2i / 1000.0);
        t3 = (double)(t3i / 1000.0);
        //	S[i] = ((t2[i] + t3[i]) * Lx[i]) / 2.0;    //S(底辺 t2,t3 高さLxの台形の断面積)を求める (mm2)
        //	Sm[i] = ((t2[i] * L2[i] + t3[i] * L3[i]) * Lx[i]) / 2.0;    //Sm(Sにモーメントを加味した値)を求める (mm2)
        double a, c, h;
        a = t2 * L2;
        c = t3 * L3;
        h = Lx;
        //P2,P3間の角度をatan2で求めて記録する
        dx = P3x[i] - P2x[i];
        dy = P3y[i] - P2y[i];
        double radtmp = atan2(dy, dx);
        thetaP2P3 = radtmp * 180.0 / PI; //ラジアンを角度に

        //２線（P2-P3）,（P2‐P2'）の角度θ2を求める
        //線P2-P2' の角度θaを求める
        if (i < data_len - 1) j = i + 1;
        else j = 0;
        dy = P2y[j] - P2y[i];
        dx = P2x[j] - P2x[i];
        double theta_p2p2 = atan2(dy, dx);
        //〃〃の距離を求める
        lenP2P2 = sqrt(pow(dx, 2) + pow(dy, 2));

        //線P3-P3' の角度θaを求める
        if (i < data_len - 1) j = i + 1;
        else j = 0;
        dy = P3y[j] - P3y[i];
        dx = P3x[j] - P3x[i];
        double theta_p3p3 = atan2(dy, dx);
        //〃〃の距離を求める
        lenP3P3 = sqrt(pow(dx, 2) + pow(dy, 2));

        //ラジアンを角度に	thetaP2P3
        thetaP2P2 = theta_p2p2 * 180.0 / PI; //theta2
        thetaP3P3 = theta_p3p3 * 180.0 / PI; //thetaP2P3

        //P2角度の補正 ★いろいろあがいて下記になった★
        if (thetaP2P3 < 0.0)
        {
            thetaP2P3 = thetaP2P3 + 360.0;
        }
        if (thetaP2P2 < 0.0)
        {
            thetaP2P2 = thetaP2P2 + 360.0;
        }
        if (thetaP2P2 == 0.0)
        {
            thetaP2 = 0.0;
        }
        else if (thetaP2P3 >= thetaP2P2)
        {
            thetaP2 = thetaP2P3 - thetaP2P2;
        }
        else if (thetaP2P3 < thetaP2P2)
        {
            thetaP2 = thetaP2P3 - (thetaP2P2 - 360.0);
        }
        if (thetaP2 > 90.0)
        {
            thetaP2 = 0.0;
        }
        //P3角度の補正 ★いろいろあがいて下記になった★
        if (thetaP2P3 < 0.0)
        {
            thetaP2P3 = thetaP2P3 + 360.0;
        }
        if (thetaP3P3 < 0.0)
        {
            thetaP3P3 = thetaP3P3 + 360.0;
        }
        if (thetaP3P3 == 0.0)
        {
            thetaP3 = 0.0;
        }
        else if (thetaP2P3 >= thetaP3P3)
        {
            thetaP3 = thetaP2P3 - thetaP3P3;
        }
        else if (thetaP2P3 < thetaP3P3)
        {
            thetaP3 = thetaP2P3 - (thetaP3P3 - 360.0);
        }
        if (thetaP3 > 90.0)
        {
            thetaP3 = 0.0;
        }
        //D2,D3を求める
        D2 = lenP2P2 * sin(thetaP2 * (PI / 180.0));
        D3 = lenP3P3 * sin(thetaP3 * (PI / 180.0));
        //Vmを求める
        vm_out[i] = (h / 6.0) * (2.0 * a * D2 + a * D3 + D2 * c + 2.0 * c * D3);
    }
    //---Loop 終わり----------------------
    //Vmを移動平均する
    doublelLPF(data_len, vm_out, vm_out, data_len / 25);
    //だんだん切込みしない場合は
    if(!ss){
        //切削終わりは増やさないようにする
        for (i = pointP2_Rev; i < data_len; i++) {
            if (vm_out[i] > vm_out[i - 1]) {
                vm_out[i] = vm_out[i - 1];
            }
        }
    }

/*
    //★最初に削っている、最後の0.77%以降はだんだん減らす
#ifdef WITH_MOMENT
    double vmMin = 50.0;
#else
    double vmMin = 1.0;
#endif
    int jj = 0;
    double vmBase = 0;
    double vms = 0;
    for (i = 0; i < data_len; i++)
    {
    //  if (++jj > (int)((double)data_len * 0.77))
        if (++jj > pointP2_Rev) //
        {
            jj = 0;
            vmBase = vm_out[i];
            vms = (vmBase - vmMin) / (data_len - i);
            //そん時のvm_outがvmMinより小さかったときの対策
            if(vms <= 0.0) vms = 0.001;
        }
        if (vms > 0.0) {
            vm_out[i] = vmBase - vms;
            vmBase = vmBase - vms;
        }
    }
*/
}


/// <summary>
/// 溝太り防止のためのZ補正アルゴリズム
/// 資料は、C:\Users\VAIO\Documents\0_作業フォルダ\Y_新案件\新加工機\_切削速度の検討\溝の切削アルゴリズム.xlsx
/// VSは、C:\Users\VAIO\Documents\Visual Studio 2012\Projects\CuttingAlgorithm\Groove1
/// </summary>
/// 入力----
/// <param name="materialR">加工前の形状[1000] 中心からの距離(um)/param>
/// <param name="targetR">ターゲットの形状[1000] 中心からの距離(um)</param>
/// <param name="targetZ">ターゲットのZ位置[1000] (um)</param>
/// <param name="toolX">ツール中心のX座標</param>
/// <param name="toolY">ツール中心のY座標</param>
/// <param name="sakuP">ポイントP2 切削ポイント（ターゲットと刃物が接触している点）/param>
/// <param name="offsetZup">上側Zの補正値[1000](um)</param> ★値はマイナス★
/// <param name="offsetZdn">下側Zの補正値[1000](um)</param> ★値はプラス★
void toolPath::glooveAlgo(int materialR[], int targetR[], int targetZ[], double toolX[], double toolY[], int sakuP[], int offsetZup[], int offsetZdn[])
{
    int i, j, k;
    double theta;
    static double P2x[TPATH_LEN],P2y[TPATH_LEN];		// P2 レンズ中心を原点としたときの切削ポイントの座標
    static double P3x[TPATH_LEN],P3y[TPATH_LEN];		// P3 レンズ中心を原点としたときの侵入ポイントの座標
    static double P4x[TPATH_LEN],P4y[TPATH_LEN];		// P4 レンズ中心を原点としたときの脱出ポイントの座標
    static double Pmatx[TPATH_LEN],Pmaty[TPATH_LEN];	// Pmat マテリアルのX,Y座標
    static double Pfinx[TPATH_LEN],Pfiny[TPATH_LEN];    // Pfin 切削予定のX,Y座標
    double T_Rad = (double)_toolRadius / 1000.0;    //砥石の半径(mm)
    static int pointP3[TPATH_LEN];		// ポイントP3 侵入ポイント（マテリアル外接部と刃物が当たっている点）
    static int pointP4[TPATH_LEN];		// ポイントP4 脱出ポイント
    static double P2t[TPATH_LEN][2];	// Toolを中心としたときのP2の座標
    static double P3t[TPATH_LEN][2];	// Toolを中心としたときのP2の座標
    static double P4t[TPATH_LEN][2];	// Toolを中心としたときのP2の座標

    //切削前形状とターゲット形状XYを求める
    for (i = 0; i < TPATH_LEN; i++)
    {
        theta = 2.0 * PI * (double)(i) / (double)TPATH_LEN;
        //マテリアルのX,Y座標
        Pmatx[i] = (double)materialR[i] * sin(theta) / 1000.0;
        Pmaty[i] = (double)materialR[i] * cos(theta) / 1000.0;
        //ターゲットのX,Y座標とR
        Pfinx[i] = (double)targetR[i] * sin(theta) / 1000.0;
        Pfiny[i] = (double)targetR[i] * cos(theta) / 1000.0;
    }
    //加工ポイントP2の座標
    for (i = 0; i < TPATH_LEN; i++)
    {   //P2座標をP2ポイント、ターゲット座標から求める
        P2x[i] = Pfinx[sakuP[i]];
        P2y[i] = Pfiny[sakuP[i]];
    }

    //侵入点のポイントと座標を探します
    double xa, ya, xb, yb, xc, yc;
    int inp3, inp4;
    for (i = 0; i < TPATH_LEN; ++i)
    {
        inp3 = -1;  inp4 = +1;
        //各ポイントのツール中心を原点に
        xa = toolX[i];
        ya = toolY[i];
        //---侵入点(P3)を求める---------------------//
        for (j = sakuP[i]; ; ++j) //削点より先にある
        {
            if (j >= TPATH_LEN)
            {
                j -= TPATH_LEN;
            }
            //加工前のX,Y座標
            xb = Pmatx[j];
            yb = Pmaty[j];
            //マテリアルの点をツール中心からの座標に変換して
            xc = xa - xb;
            yc = ya - yb;
            //マテリアルの点がツール円の内部なら次のポイントへ
            // ★砥石が傾いている場合★
            // 楕円の公式 X^2 / a^2 + Y^2 / b^2 < 1  を満たせば楕円の内部
            double tool_angle = STONE_ANGLE * PI / 180.0;
            double toolr = (T_Rad);
            //楕円の長径と短径を求める
            double toolrA;
            double toolrB;
            //傾いた楕円の計算が難しいのでとりあえずA,Bで行く ( ﾉД`)ｼｸｼｸ…
            toolrB = toolr * cos(tool_angle);   //傾き18度の想定 X方向
            toolrA = toolr * cos(tool_angle);   //傾き18度の想定 Y方向
            if (((xc * xc) / (toolrA * toolrA) + (yc * yc) / (toolrB * toolrB)) < 1.0)
            {   //ツールの内部
                inp3 = j;
            }
            //マテリアルの点がツール円の外部になったらそこが侵入点です(P3はマテリアル外形ポイントとイコール）
            else
            {   //ツールの外部
                if (inp3 == -1)
                {
                    break;
                }
                P3x[i] = xb;  //マテリアル上の侵入ポイント X (P3はマテリアル外形ポイントとイコール）
                P3y[i] = yb;  //マテリアル上の侵入ポイント y (P3はマテリアル外形ポイントとイコール）
                pointP3[i] = j; //侵入ポイント( P3)
                break;
            }
        }
        //---脱出点(P4)を求める---------------------//
        for (k = sakuP[i]; ; --k)//削点より前にある
        {
            if (k < 0) k = TPATH_LEN - 1 + k;
            //加工前形状のX,Y座標
            xb = Pmatx[k];
            yb = Pmaty[k];
            //加工前形状の点をツール中心からの座標に変換して
            xc = xa - xb;
            yc = ya - yb;
            //加工前の点がツール円の内部なら次のポイントへ
            // ★砥石が傾いている場合★ 楕円の公式 X^2 / a^2 + Y^2 / b^2 < 1  を満たせば楕円の内部
            double tool_angle = STONE_ANGLE * PI / 180.0;
            double toolr = (T_Rad);
            //楕円の長径と短径を求める
            double toolrA;
            double toolrB;
            //傾いた楕円の計算が難しいのでとりあえずA,Bで行く ( ﾉД`)ｼｸｼｸ…
            toolrB = toolr * cos(tool_angle);   //傾き18度の想定 X方向
            toolrA = toolr * cos(tool_angle);   //傾き18度の想定 Y方向
            if (((xc * xc) / (toolrA * toolrA) + (yc * yc) / (toolrB * toolrB)) < 1.0)
            {   //ツールの内部
                inp4 = -1;
            }
            //マテリアルの点がツール円の外部になったらそこが脱出点です(P4はマテリアル外形ポイントとイコール）
            else
            {   //ツールの外部
                if (inp4 == +1)
                {
                    break;
                }
                P4x[i] = xb;  //マテリアル上の侵入ポイント X (P4はマテリアル外形ポイントとイコール）
                P4y[i] = yb;  //マテリアル上の侵入ポイント y (P4はマテリアル外形ポイントとイコール）
                pointP4[i] = k; //脱出ポイント( P4)
                break;
            }
        }
    }
    //---Loop 終わり----------------------
    //★P2,P3,P4を砥石中心の座標に変更する★
    for (i = 0; i < TPATH_LEN; i++) {
        P2t[i][0] = toolX[i] - P2x[i];
        P2t[i][1] = toolY[i] - P2y[i];
        P3t[i][0] = toolX[i] - P3x[i];
        P3t[i][1] = toolY[i] - P3y[i];
        P4t[i][0] = toolX[i] - P4x[i];
        P4t[i][1] = toolY[i] - P4y[i];
    }
    //砥石の短径(mm)
    double toolR = T_Rad * cos(STONE_ANGLE * PI / 180.0);

    //メカの変数に書き込まれたかを確認するためにファイルに書き込む(2)
    QFile fileW("glooveAlgoFile.csv");
    // ファイル書き込みモードで開く
    if (!fileW.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qDebug() << "\n!!! Can not Open glooveAlgoFile.csv !!!!\n";
        return;
    }
    //ファイルオープン成功
    QTextStream out(&fileW);
    //ヘッダ書き込み
    out << "mixUp,mixDown,P2tX,P2tY,P3tX,P3tY,P4tX,P4tY,TP3Hd,TP4Hd,GT3d,GT4d,offsetZup,offsetZdn,sakiP,P3P,P4P,materialR,targetR" << "\n";
    //ループ開始
    for (int i = 0; i < TPATH_LEN ; i++)
    {
        //【レンズ側】のP2,P3,P4ポイントの高さ
        int G2h, G3h, G4h;
#if false //
        //===仮のカーブで作ったZデータ===
        double Curve_f = 3.0f;
        double Curve_r = 5.0f;
        calcLensHeightS((Curve_f + Curve_r) / 2.0, targetR[sakuP[i]]  , &G2h);
        calcLensHeightS((Curve_f + Curve_r) / 2.0, targetR[pointP3[i]], &G3h);
        calcLensHeightS((Curve_f + Curve_r) / 2.0, targetR[pointP4[i]], &G4h);
        //★★★上方向がプラス、下方向がマイナスになります★★★
#else
        G2h = targetZ[sakuP[i]];
        G3h = targetZ[pointP3[i]];
        G4h = targetZ[pointP4[i]];
#endif
        //【レンズ側】G3h,G4hのG2hとの差を求める (P3とP4の高さがP2の高さに対してどれだけブレているか)
        int G3hd = G3h - G2h;
        int G4hd = G4h - G2h;

        //【砥石側】 P2t,P3t,P4tの点のX,Y座標から角度(ラジアン)を求める
        double P2tT = atan2(P2t[i][1], P2t[i][0]);
        double P3tT = atan2(P3t[i][1], P3t[i][0]);
        double P4tT = atan2(P4t[i][1], P4t[i][0]);

        //【砥石側】 P2tT,P3tT,P4tTを補正 0～2PI(ラジアン)になるように補正
        double tmp1 = P2tT - (PI / 2.0) + 2 * PI / 1000.0 * (double)i;
        if (tmp1 < PI) P2tT = tmp1;
        else          P2tT = tmp1 - 2 * PI;
        double tmp2 = P3tT - (PI / 2.0) + 2 * PI / 1000.0 * (double)i;
        if (tmp2 < PI) P3tT = tmp2;
        else          P3tT = tmp2 - 2 * PI;
        double tmp3 = P4tT - (PI / 2.0) + 2 * PI / 1000.0 * (double)i;
        if (tmp3 < PI) P4tT = tmp3;
        else          P4tT = tmp3 - 2 * PI;

        //【砥石側】 P2tT,P3tT,P4tTの砥石の中心からのY距離を求める
        double P2tTy = cos(P2tT) * toolR;
        double P3tTy = cos(P3tT) * toolR;
        double P4tTy = cos(P4tT) * toolR;
        //【砥石側】 18度傾いている砥石側のP2,P3,P4の高さを求める
        double toolRadian = STONE_ANGLE * PI / 180.0; // 36.0 まで角度をきつくするとカーブに沿うようだ
        int TP2H = (int)(P2tTy * sin(toolRadian) * 1000.0);
        int TP3H = (int)(P3tTy * sin(toolRadian) * 1000.0);
        int TP4H = (int)(P4tTy * sin(toolRadian) * 1000.0);
        //【砥石側】 上記TP3H,TP4HのTP2Hとの差を求める(P3とP4の高さがP2の高さに対してどれだけブレているか)  ※逆相になるので注意
        int TP3Hd = TP2H - TP3H;	//値が（＋）=P2の方が下、P3が上方
        int TP4Hd = TP2H - TP4H;	//値が（＋）=P2の方が下、P4が上方

        //【レンズと砥石側の差】 溝のブレと砥石のブレの差を求める
        int GT3d = G3hd - TP3Hd;
        int GT4d = G4hd - TP4Hd;
        //上側 ////
        //【レンズと砥石側の差】 P3GT3d,GT4d補正の低い方を採用
        int P3P4mixUp;
        if (GT3d <= GT4d) P3P4mixUp = GT3d;
        else              P3P4mixUp = GT4d;
        //オフセットZを出力(プラスのデータは0にする)
        if(P3P4mixUp > 0) offsetZup[i] = 0;
        else              offsetZup[i] = P3P4mixUp;
        //下側 ////
        //【レンズと砥石側の差】 P3GT3d,GT4d補正の大きい方を採用
        int P3P4mixDn;
        if (GT3d >= GT4d) P3P4mixDn = GT3d;
        else              P3P4mixDn = GT4d;
        //オフセットZを出力(マイナスのデータは0にする)
        if(P3P4mixDn < 0) offsetZdn[i] = 0;
        else              offsetZdn[i] = P3P4mixDn;
        //ファイル書き込み
        out <<
            QString::number(P3P4mixUp) << "," <<
            QString::number(P3P4mixDn) << "," <<
            QString::number(P2t[i][0],'f',2) << ","  <<
            QString::number(P2t[i][1],'f',2) << ","  <<
            QString::number(P3t[i][0],'f',2) << ","  <<
            QString::number(P3t[i][1],'f',2) << ","  <<
            QString::number(P4t[i][0],'f',2) << ","  <<
            QString::number(P4t[i][1],'f',2) << ","  <<
            QString::number(TP3Hd) << ","  <<
            QString::number(TP4Hd) << ","  <<
            QString::number(GT3d) << ","  <<
            QString::number(GT4d) << ","  <<
            QString::number(offsetZup[i]) << ","  <<
            QString::number(offsetZdn[i]) << ","  <<
            //ここから追加
            QString::number(sakuP[i],'f',2) << ","  <<
            QString::number(pointP3[i]) << ","  <<
            QString::number(pointP4[i]) << ","  <<
            QString::number(materialR[i]) << ","  <<
            QString::number(targetR[i]) << ","  <<
            "\n";
    }
    fileW.close();
}


void toolPath::testest()
{
    qDebug() << "Do Work =======toolPath::testest()=======";
}


//
//逆行列を求める 4 X 4
//
void toolPath::_minverse4_4(double a[][4],double inv_a[][4])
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

///
/// \brief 球面の端面データ(1000ポイント固定)から球の原点と半径を求める
/// \param xdata_cc 極座標X
/// \param ydata_cc 極座標Y
/// \param zdata_cc 極座標Z
/// \param xg 仮想球の原点X
/// \param yg 仮想球の原点Y
/// \param zg 仮想球の原点Z
/// \param r  仮想球の半径
///
void toolPath::_CalcCurve(int xdata_cc[],int ydata_cc[],int zdata_cc[],int *xg,int *yg,int *zg,int *r)
{
    const int dataLen = 1000;
    int	i,j;
    long long e1=0,e2=0,e3=0,e4=0;
    long long f1=0,f2=0,f3=0,f4=0;
    long long g1=0,g2=0,g3=0,g4=0;
    long long i1=0,i2=0,i3=0,i4=0;
    double matrix_i[4];
    double matrix_j[4];
    double tbla[4][4];
    double tblb[4][4];
    double	xx,yy,zz,rr_tmp,rr;
    static long long sumsq[dataLen];

    for(i = 0; i < dataLen; ++i){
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
    _minverse4_4(tbla,tblb);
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

///
/// \brief ツールパス計算する前の準備 （必ずこれを呼ぶこと）
/// \return
///
bool toolPath::Initial()
{
    //砥石選択
    if(Global::WheelSelect == 0) Global::WheelSelect = 1; //暴走対策
    int wheel = Global::WheelSelect - 1; //1から始まるので(-1)する
    //仕上しろ
    _finishMargin = ReadValueData(Finish_Depth);  //1000um
    //粗1砥石半径(um)
    _toolRadius = ReadValueData(Wheel1_Radius + wheel) * 1000.0;
    //qDebug() << "\t////////_toolRadius:" << _toolRadius << " /////////////";
    //マテリアルサイズ
    _materialSize = DATA_3D->material_diameter;
    //中心厚み(um)
    _centerThickness = DATA_3D->centerThickness;
    //前カーブ
    _frontCurve = DATA_3D->frontCurve;
    //後ろカーブ
    _rearCurve = DATA_3D->rearCurve;

    //テーブル設定値をUIから読み出す////
    _roughIntoTimeEffect = g_mainWindow->settingWidget->getRoughIntoTimeEffect();
    _setRoughCutCount = g_mainWindow->settingWidget->getRoughCount();
    _roughCutTimeEffect = (int)g_mainWindow->settingWidget->getRoughCutTimeEffect();
    _roughCutTimeEffect2 = (double)g_mainWindow->settingWidget->getRoughCutTimeEffect2();
    _roughCut1Amount = (double)g_mainWindow->settingWidget->getRough1CutAmount();
    _roughCutTimeThre = (double)g_mainWindow->settingWidget->getRoughCutTimeThreshold(); //粗削り回数の閾値
    //1周の最短/最長時間(ms) 0=制限なし。ツール画面（粗のダイアログ）の Lap time min/max(秒)、ソフトは Soft: max
    _roughLapMinMs = 0;
    _roughLapMaxMs = 0;
    if (Global::WheelSelect == WheelPlaRough || Global::WheelSelect == WheelGlassRough)
        toolCutRoughLapLimits(Global::WheelSelect, Global::materialType, _roughLapMinMs, _roughLapMaxMs);
    if (_roughLapMinMs < 0) _roughLapMinMs = 0;
    if (_roughLapMaxMs < 0) _roughLapMaxMs = 0;
    if (_roughLapMaxMs > 0 && _roughLapMinMs > _roughLapMaxMs) {
        qDebug() << "Rough Lap Time Min > Max !!" << _roughLapMinMs << _roughLapMaxMs;
        return false;
    }
    if(_setRoughCutCount > ROUGH_COUNT_MAX || _setRoughCutCount < 0){
        //QMessageBox::critical(nullptr, "設定エラー","粗削り回数がおかしい!!", QMessageBox::Ok);
        qDebug() << "Rough Cut Count Over:" << _setRoughCutCount;
        return false;
    }
    if(_roughIntoTimeEffect <= 0 ||_roughCutTimeEffect <= 0 || _roughCutTimeThre <= 0){
        //QMessageBox::critical(nullptr, "設定エラー","速度係数がおかしい!!", QMessageBox::Ok);
        qDebug() << "ToolPath Initial Error";
        return false;
    }
    _finishCutTime = (double)g_mainWindow->settingWidget->getFinishCutTime();
    //B軸速度の式: 材質ごと。a=0 なら設定画面の速度係数(A)(B)から（今までと同じ速さ）
    _roughSpeed = { 10, 0.0, 1.0, 0.0 };
    if (Global::WheelSelect == WheelPlaRough || Global::WheelSelect == WheelGlassRough)
        toolCutRoughSpeed(Global::WheelSelect, Global::materialType, _roughSpeed);
    _roughSpeedABase = (_roughSpeed.a > 0) ? _roughSpeed.a
                     : 0.245 * 100.0 * pow((double)_roughCutTimeEffect / 100.0, _roughCutTimeEffect2);
    _roughSpeedA = _roughSpeedABase * pow(ROUGH_SPEED_STEP, 10 - _roughSpeed.level);

    qDebug() << "\n-------------------------------------\n";
    qDebug().noquote()
             << "Wheel No(1-9):" << Global::WheelSelect << "[" <<
                stoneName[Global::WheelSelect] << "]";          //砥石番号(1-9)と名前
    qDebug() << "finishMargin(mm):"<< _finishMargin;            //仕上しろ
    qDebug() << "Tool Radius(um):"<< _toolRadius;               //砥石半径
    qDebug() << "MaterialDiameter(mm):"<< _materialSize;        //マテリアルサイズ
    qDebug() << "centerThickness(um):" << _centerThickness;     //中心厚み
    qDebug() << "frontCurve(D):"<< _frontCurve;                 //前カーブ
    qDebug() << "rearCurve(D):"<< _rearCurve;                   //後カーブ
    //パステーブル設定値
    qDebug() << "Rough Cut Count(SET):"<< _setRoughCutCount;        //粗削り回数
    qDebug() << "Rough Int Time Effect:"<< _roughIntoTimeEffect;    //粗削り侵入速度係数(%)
    qDebug() << "Rough Cut Time EffectA:"<< _roughCutTimeEffect;    //粗削り速度係数(A) (%)
    qDebug() << "Rough Cut Time EffectB:"<< _roughCutTimeEffect2;   //粗削り速度係数(B) (%)
    qDebug() << "Rough Cut1 Amount:"<< _roughCut1Amount;            //粗１切込み量(um)
    qDebug() << "Rough Cut Time Threshold:"<< _roughCutTimeThre;    //粗削り回数の閾値(Vm)
    qDebug() << "Rough Lap Time Min/Max(ms):" << _roughLapMinMs << "/" << _roughLapMaxMs
             << "wheel:" << Global::WheelSelect << "material:" << Global::materialType << "soft:" << Global::softType; //1周の時間の範囲
    qDebug() << "Rough Speed level:" << _roughSpeed.level << "a(set):" << _roughSpeed.a
             << "b:" << _roughSpeed.b << "m:" << _roughSpeed.m
             << "-> a(level10):" << _roughSpeedABase << "a(used):" << _roughSpeedA << "ms/mm3"; //B軸速度の式
    qDebug() << "Finish Cut Time:"<< _finishCutTime;                //仕上げ速度(ms)
    qDebug() << "-------------------------------------\n";
    return true;
}

///============================================================
/// \brief ★★★粗削り用★★★ ツールパス計算＆切削体積計算 ////////
/// これを参考に移植した C:\Users\VAIO\Documents\Visual Studio 2012\Projects\CuttingAlgorithm
/// \param msgbox
/// \return OK/NG
///============================================================
//===== 粗削りAuto用: 「コバ厚み × 半径（モーメントの腕）× 削る深さ」で削る量を決める =====
// 半径 r から内側へ、その量 areaUm2 だけ削ったときの半径を返す（floorR より内側にはしない）
// 厚みは半径ごとに calcLensHhicknessBaseR で求める
//  マイナスレンズ: 外側ほど厚く、腕も長い → 外側はかなり浅く削る
//  プラスレンズ  : 中心ほど厚いが腕が短い → 中心付近は深く削っても負担が小さい
// ※単位は um*um*mm（半径は mm で掛ける）。同じ関数どうしで比べるだけなので絶対値に意味はない
static int roughRadiusAfterArea(double frontCurve, double rearCurve, int centerThickness,
                                int r, int floorR, double areaUm2)
{
    const int step = 50;    //um
    double acc = 0.0;
    while (r > floorR) {
        int dr = (r - floorR < step) ? (r - floorR) : step;
        int t = 1;
        calcLensHhicknessBaseR(frontCurve, rearCurve, centerThickness, r - dr / 2, &t);
        if (t < 1) t = 1;
        double w = (double)t * ((double)(r - dr / 2) / 1000.0);   //厚み × 腕(mm)
        if (w < 1.0) w = 1.0;
        if (acc + w * dr >= areaUm2) {
            return r - (int)((areaUm2 - acc) / w);
        }
        acc += w * dr;
        r -= dr;
    }
    return floorR;
}
// 半径 r から floorR までの「厚み × 腕 × 深さ」の合計
static double roughAreaBetween(double frontCurve, double rearCurve, int centerThickness, int r, int floorR)
{
    const int step = 50;    //um
    double acc = 0.0;
    while (r > floorR) {
        int dr = (r - floorR < step) ? (r - floorR) : step;
        int t = 1;
        calcLensHhicknessBaseR(frontCurve, rearCurve, centerThickness, r - dr / 2, &t);
        if (t < 1) t = 1;
        double w = (double)t * ((double)(r - dr / 2) / 1000.0);   //厚み × 腕(mm)
        if (w < 1.0) w = 1.0;
        acc += w * dr;
        r -= dr;
    }
    return acc;
}

bool toolPath::CalcToolPathAndCutAmount(bool msgbox)
{
    qint64 timer1;
    QElapsedTimer timer;
    int roughIntoTime;
    double vmMax = 0.0;
    Side lens_side = Global::lensSide;  //どっちのレンズ？
    //設定値初期化
    if(!Initial()) return false; //これを実行すると下記が決まる
    // Global::WheelSelect 砥石番号(1-9)
    // _finishMargin       仕上しろ
    // _roughCut1Amount;   粗１切込み量(um)
    // _toolRadius         砥石半径
    // _materialSize       マテリアルサイズ
    // _centerThickness    中心厚み
    // _frontCurve         前カーブ
    // _rearCurve          後カーブ

    //ツールパス バッファクリア
    memset(toolpath1_b, 0, sizeof(int) * (TPATH_LEN + 1));
    memset(toolpath1_x, 0, sizeof(int) * (TPATH_LEN + 1));
    memset(toolpath1_z, 0, sizeof(int) * (TPATH_LEN + 1));
    memset(toolpath1_t, 0, sizeof(int) * (TPATH_LEN + 1));
    memset(toolpath2_b, 0, sizeof(int) * (TPATH_LEN + 1));
    memset(toolpath2_x, 0, sizeof(int) * (TPATH_LEN + 1));
    memset(toolpath2_z, 0, sizeof(int) * (TPATH_LEN + 1));
    memset(toolpath2_t, 0, sizeof(int) * (TPATH_LEN + 1));

    timer.start(); // 計測開始
    int* in_rrOrg = new int[ORGN_LEN];
    int* rrOrg = new int[ORGN_LEN];
    int* xxOrg = new int[ORGN_LEN];
    int* yyOrg = new int[ORGN_LEN];
    //描画データからターゲットのRを取り出す（オリジナルなので変更しないこと） >>in_rrOrg
    // for (int i = 0; i < ORGN_LEN; ++i) {  //★10倍してumにする
    //     in_rrOrg[i] = DATA_2D->orgPolarCoords[lens_side][i] * 10;
    // }
    // //VCA配列を 逆転&位相変換 する
    // DataReverse(in_rrOrg); // um なので注意

    //サイズ調整後の形状
    QPair<QVector<double>, QVector<double>> modifiedPoints = DATA_2D->getModifiedPoints(lens_side);
    DataReverse(modifiedPoints); //VCAからFUJI形式に変換
    //X,YからRを求める ここでRは10倍している
    Calc_R_From_XY(modifiedPoints, in_rrOrg);

#if false
    //サイズ調整画面の検証=====================
    //オリジナルShape
    for (int i = 0; i < ORGN_LEN; ++i){
        rrOrg[i] = DATA_2D->orgPolarCoords[lens_side][i] * 10; //10倍してumにする
    }
    DataReverse(rrOrg); //VCAからFUJI形式に変換
    for ( int i = 0; i < TPATH_LEN; ++i) {
        double theta = 2.0 * PI * (double)(i) / (double)TPATH_LEN;
        xxOrg[i] = (int)((double)rrOrg[i] * sin(theta));
        yyOrg[i] = (int)((double)rrOrg[i] * cos(theta));
    }
    //サイズ調整画面の検証用 ////
    QFile fileQ("SIZEADJUST_TEST.csv");
    // ファイル書き込みモードで開く
    if (fileQ.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&fileQ);
        out << "R_org,X_org,Y_org,R_mod,X_mod,Y_mod\n";
        for (int i = 0; i < TPATH_LEN ; i++)
            out << QString::number(rrOrg[i]) << ","
                << QString::number(xxOrg[i]) << ","
                << QString::number(yyOrg[i]) << ","
                << QString::number(in_rrOrg[i]) << ","
                << QString::number((int)modifiedPoints.first[i]  * 10) << ","
                << QString::number((int)modifiedPoints.second[i] * 10) << "\n";
    }
    fileQ.close();
    //=======ここまで=================================================
#endif
    //マテリアルデータ
    int *material_rr = new int[TPATH_LEN];
     if(Global::MaterialTraceFlg){
        //マテリアルを測定している場合
         memcpy(material_rr, material_data,  sizeof(int) * TPATH_LEN);
     }
     else{
         //非実測のマテリアルデータを作る（ SLENGTHポイントの直径=MaterialSizeの円 単位um）
         for (int i = 0; i < TPATH_LEN; i++) {
             material_rr[i] = (int)(_materialSize / 2.0 * 1000.0);  // um
         }
     }
    ///////レイアウト情報をチェック/////
    // DBL
    int dbl   = DATA_2D->DBL * 1000;
    //ΔDT
    int dep = (int)(DATA_2D->epHeights[lens_side] * 1000);
    //HBOX
    int hvox = DATA_2D->lensOrgArea[lens_side].width() * 10;
    //ΔPD
    int dpd = (hvox / 2) + (dbl / 2) - (DATA_2D->pupilDistances[lens_side] * 1000);
    {
        //デバッグ
        // int pDistR = DATA_2D->pupilDistances[Side::Right] * 1000;   //R側PD
        // int pDistL = DATA_2D->pupilDistances[Side::Left] * 1000;    //L側PD
        // int pDistT = DATA_2D->pupilDistances[Side::RightAndLeft] * 1000; //両眼PD
        // qDebug() << "////////\nDBL:"  << dbl
        //                     << "\nHBOX:" << hvox
        //                     << "\npDistR:" << pDistR
        //                     << "\npDistL:" << pDistL
        //                     << "\npDistT:" << pDistT
        //                     << "\nPD:" << dpd
        //                     << "\nEP:" << dep
        //                     << " \n\\\\\\\\\\\\";
    }

    ///枠芯・光芯対応 start /////
    //中心点移動のための符号変換 （LRによって中心点移動のX側の符号が違うので）
    if(lens_side == Side::Right){
        dpd = -dpd;
        dep = -dep;
    }
    else{
        dpd = +dpd;
        dep = -dep;
    }
    //枠芯の場合
    if(Global::isFrameCenterMode == false){ //false=枠芯、true=光芯
        //マテリアルの中心点移動をする
        toolPath::shiftCenterPoint(dpd, dep, material_rr, material_r);
        //元データの中心点移動をしない
        ; // in_rrOrg() のままなにもしない
    }
    //光芯の場合
    else{
        //マテリアルの中心点移動はしない →コピーするだけ
        memcpy(material_r, material_rr,  sizeof(int) * TPATH_LEN);
        //元データの中心点移動をする
        toolPath::shiftCenterPoint(dpd, dep, in_rrOrg, in_rrOrg);
    }
    ///枠芯光芯 end ////////////
    ///
    //粗削りのときは仕上代をプラスする
    for (int i = 0; i < TPATH_LEN; i++)  {
        in_rrOrg[i] = in_rrOrg[i] + _finishMargin;
    }

    //===== ツール画面（砥石・材質ごと）の周回条件 =====
    //  設定されていれば、行数 = 周回数（設定画面の粗削り回数より優先）
    //  行ごと: Feed(mm/周) / Volume max(mm3, 1点=B軸1/1000回転で削る体積の上限)。0 = 今まで通り
    //  B軸の速さは周回ごとではなく、材質ごとの式（_roughSpeed）で決める
    std::vector<RoughLapParam> toolLaps;
    const bool toolRough = toolCutRoughLaps(Global::WheelSelect, Global::materialType, toolLaps);
    if (toolRough) {
        if ((int)toolLaps.size() > ROUGH_COUNT_MAX) toolLaps.resize(ROUGH_COUNT_MAX);
        _setRoughCutCount = (int)toolLaps.size();
        qDebug() << "Tool screen rough laps:" << _setRoughCutCount << "material:" << Global::materialType;
        for (size_t k = 0; k < toolLaps.size(); ++k) {
            qDebug() << "  lap" << k + 1 << "feed(mm):" << toolLaps[k].feedMm
                     << "volMax(mm3):" << toolLaps[k].volMax;
        }
    }
    //回数Auto で 1周の最長時間が設定されていれば、1周の時間で回数を決める（下の試行ループ）
    const bool autoByLap = (_setRoughCutCount == 0 && _roughLapMaxMs > 0);

    //最大負荷計算ここから=========================================//
    int* in_rr = new int[ORGN_LEN];
    int* in_xx = new int[ORGN_LEN];
    int* in_yy = new int[ORGN_LEN];
    //回数自動の時だけここを実行する（1周時間で決める場合は不要）
    if(_setRoughCutCount == 0 && !autoByLap)
    {
        //パス計算用のデータ用意
        for ( int i = 0; i < TPATH_LEN; ++i)
        {
            double theta = 2.0 * PI * (double)(i) / (double)TPATH_LEN;
            in_rr[i] = in_rrOrg[i];
            in_xx[i] = (int)((double)in_rr[i] * sin(theta));
            in_yy[i] = (int)((double)in_rr[i] * cos(theta));
        }
        // ★★ツールパス計算(1)★★  ☆☆☆最大 VmMax 計算して粗削り回数を1回もしくは2回にするだけ☆☆☆
        if( toolPath::calcToolPath(_toolRadius, in_rr, in_xx, in_yy, out_x, out_z, saku_p))
        {
            //砥石の切削軌跡をX,Y座標にする
            for (int i = 0; i < TPATH_LEN; i++)
            {
                double theta = 2.0 * PI * (double)(i) / (double)TPATH_LEN;
                int xx = (int)((in_rr[i] + out_x[i] + (double)_toolRadius * cos(TOOL_ANGLE)) * sin(theta));
                int yy = (int)((in_rr[i] + out_x[i] + (double)_toolRadius * cos(TOOL_ANGLE)) * cos(theta));
                toolX[i] = (double)xx / 1000.0; //um
                tooly[i] = (double)yy / 1000.0; //um
            }
            //★★切削体積計算★★
            toolPath::calcCutAmount(material_r, in_rr, toolX, tooly, saku_p, vm_out, false);
            //vmMaxを決める
            vmMax = 0.0;
            for (int i = 0; i < TPATH_LEN; ++i) {
                if(vmMax < vm_out[i]) vmMax = vm_out[i];
            }
            //デバッグのためにファイルに書き込む(1)
            QFile fileW("Debug最大負荷計算.csv");
            if (fileW.open(QIODevice::WriteOnly | QIODevice::Text)) {
                QTextStream out(&fileW);
                out << "Vm" << "\n";
                for (int i = 0; i < TPATH_LEN; ++i) {
                    out << QString::number(vm_out[i]) << "\n"; //改行
                }
                out << QString::number(vmMax) << "\n";
                fileW.close();
            }
            else{
                qDebug() << "File Not Open!!";
            }
        }
        else
        {
            qDebug() << "CalcToolPathAndCutAmount Error!!";
            QMessageBox::critical(nullptr, "Error","CalcToolPathAndCutAmount Error!!", QMessageBox::Ok);
            return false;
        }
        //最大負荷より大きければ粗削り回数を２回にする
        if(vmMax < _roughCutTimeThre) {
            Global::RoughCutCount = 1;
        }
        else{
            Global::RoughCutCount = 2;
        }
    }
    //最大負荷計算ここまで=========================================//
    else
    {   //粗削り回数が"Auto"以外の場合はそれに従う。1周時間のAutoは1回から試す
        Global::RoughCutCount = autoByLap ? 1 : _setRoughCutCount;
    }
    qDebug() << "Global::RoughCutCount:" << Global::RoughCutCount;

    //★粗削りN回のときは、粗1切込み量を (N-1) 等分して、最後の周回以外で少しずつ削る★
    //  （N=2 なら今まで通り切込み量そのまま、N=3 なら今まで通り半分）
    int roughN = Global::RoughCutCount;
    if (roughN < 1 || roughN > ROUGH_COUNT_MAX) {
        qDebug() << "Rough Cut Count Error:" << roughN;
        return false;
    }
    const int roughCut1AmountOrg = _roughCut1Amount;
    //元のマテリアル（回数を変えて計算し直すときに戻す）
    std::vector<int> material0(material_r, material_r + TPATH_LEN);

    //（中心点移動する前の）マテリアルの０ポイント最外周の厚みを求める
    int thick_at_PointZero;
    if (!calcLensHhicknessBaseR(_frontCurve, _rearCurve, _centerThickness, material_rr[0], &thick_at_PointZero)){
        qDebug() << "Worning calcLensHhickness is Munus !";
        //return false;
    }
    qDebug() << "thick_at_PointZero:" << thick_at_PointZero;
    //粗削り侵入速度を決める(ms) → nsからmsにした
    double intoT = 0.937 * _roughIntoTimeEffect * qPow((double)(thick_at_PointZero / 1000.0),2.018); //us  例) 5mm厚なら 2,787ms
    //最小時間を設定 2.5s -> 3.0s
    if(intoT <= 3000)
        roughIntoTime = 3000;
    else
        roughIntoTime = (int)intoT;

    ///パスの回数 切削回数分だけ まわるまわる ////////////////////////////////////////////
     int *pathB = NULL;
     int *pathX = NULL;
     int *pathZ = NULL;
     int *pathT = NULL;
    int rCnt = 0;   //切削回数： 0=1回切削、1=2回切削、、2=3回切削
    bool shallowStart = false; //最初は浅く

    //周回ごとのツールパス（周回数に上限なし）
    std::vector<std::vector<int>> passB, passX, passZ, passT;
    std::vector<int> passTime;      //1周の時間(ms) 範囲制限後
    std::vector<int> passTimeRaw;   //1周の時間(ms) 負荷計算のまま（Autoの判定用）
    //===== 回数の試行ループ（回数固定なら1回だけ）=====
    for (int trial = 0; ; ++trial)
    {
    memcpy(material_r, material0.data(), sizeof(int) * TPATH_LEN);
    //手動N回: 粗1切込み量を (N-1) 等分して最後の周回以外で少しずつ削る（N=2 は今まで通り、N=3 は半分）
    _roughCut1Amount = (roughN >= 2) ? roughCut1AmountOrg / (roughN - 1) : roughCut1AmountOrg;
    //Auto(1周時間): 1周で削る「コバ厚み × 半径(モーメントの腕) × 深さ」を全角度・全周回で同じ A にする
    //  A = いちばん大きい角度の値 ÷ N
    //  → マイナスレンズの外周(厚くて腕が長い)は浅く、中心寄りや薄い所は深く削る。削り代の少ない角度は早く終わる
    double roughAreaPerPass = 0.0;
    if (autoByLap) {
        double maxArea = 0.0;
        for (int i = 0; i < TPATH_LEN; ++i) {
            double a = roughAreaBetween(_frontCurve, _rearCurve, _centerThickness,
                                        material0[i], in_rrOrg[i] + _finishMargin);
            if (maxArea < a) maxArea = a;
        }
        roughAreaPerPass = maxArea / roughN;
        qDebug() << "Auto(lap) N =" << roughN << "moment-area per pass:" << roughAreaPerPass / 1.0e6
                 << "max:" << maxArea / 1.0e6;
    }
    cuttingTime[0] = cuttingTime[1] = cuttingTime[2] = cuttingTime[3] = cuttingTime[4] = 0;
    passB.assign(roughN, std::vector<int>(TPATH_LEN + 1, 0));
    passX.assign(roughN, std::vector<int>(TPATH_LEN + 1, 0));
    passZ.assign(roughN, std::vector<int>(TPATH_LEN + 1, 0));
    passT.assign(roughN, std::vector<int>(TPATH_LEN + 1, 0));
    passTime.assign(roughN, 0);
    passTimeRaw.assign(roughN, 0);
    qDebug() << "=== Rough trial" << trial + 1 << ": N =" << roughN << "===";
    for(rCnt = 0; rCnt < roughN; ++ rCnt)
    {
        //int cutMargine = _finishMargin * 2; //なるべく大きいほうが滑らかになる
        //切削回数によってターゲットとマテリアルのサイズを調整
        //2周目以降は、マテリアル = 前の周回のターゲット
        //（今までの3回削りの2周目は元のマテリアルのまま負荷計算していた → 前の周回の形にそろえた）
        if (rCnt >= 1) {
            memcpy(material_r, material_rr, sizeof(int) * TPATH_LEN);
        }
        for ( int i = 0; i < TPATH_LEN; ++i)
        {
#if true    //粗N回（汎用）
            //1回削り: ターゲット=オリジナル形状
            if (roughN == 1) {
                in_rr[i] = in_rrOrg[i];
                shallowStart = false;
            }
            //N回削りの 1..N-1 周目: マテリアルから切込み量だけ削る（だんだん切込み）
            else if (rCnt < roughN - 1) {
                shallowStart = true;
                //ツール画面の条件: Feed と Volume max（両方あれば浅い方）。最終形状＋仕上げしろより内側にはしない
                const RoughLapParam *tl = toolRough ? &toolLaps[rCnt] : nullptr;
                if (tl && (tl->feedMm > 0 || tl->volMax > 0)) {
                    const int floorR = in_rrOrg[i] + _finishMargin;
                    int r = floorR;
                    if (tl->feedMm > 0) {
                        r = qMax(r, material_r[i] - (int)(tl->feedMm * 1000.0));
                    }
                    if (tl->volMax > 0) {
                        //体積(mm3) = 厚み × 半径 × (2π/1000) × 深さ → 「厚み(um) × 腕(mm) × 深さ(um)」に換算
                        const double area = tl->volMax * 1.0e9 / (2.0 * PI);
                        r = qMax(r, roughRadiusAfterArea(_frontCurve, _rearCurve, _centerThickness,
                                                         material_r[i], floorR, area));
                    }
                    in_rr[i] = (r > material_r[i]) ? material_r[i] : r;
                }
                //Auto(1周時間): 前の周回の形から断面積 A だけ削る（最終形状＋仕上げしろより内側にはしない）
                else if (autoByLap) {
                    in_rr[i] = roughRadiusAfterArea(_frontCurve, _rearCurve, _centerThickness,
                                                    material_r[i], in_rrOrg[i] + _finishMargin, roughAreaPerPass);
                }
                //粗切込み量削っても、最終形状より余裕がある（大きくなる）場合は、切込み量削る
                else if (material_r[i] - (_roughCut1Amount + _finishMargin) > in_rrOrg[i]) {
                    in_rr[i] = material_r[i] - _roughCut1Amount;
                }
                //粗切込み量削ると、最終形状より小さくなる場合は最終形状とイコールにする
                else {
                    in_rr[i] = in_rrOrg[i] + _finishMargin;
                }
                //次の周回のマテリアルサイズを保存しておく
                material_rr[i] = in_rr[i];
            }
            //N回削りの最後の周回: ターゲット=オリジナル形状
            else {
                shallowStart = false;
                in_rr[i] = in_rrOrg[i];
            }
#else       //旧: 3回まで
            //切削1回削りの1回目
            if(Global::RoughCutCount == 1){
                // 切削ターゲット=オリジナル形状
                in_rr[i] = in_rrOrg[i];
                shallowStart = false;
            }
            //切削2回削り、または3回削り の１回目
            else if((Global::RoughCutCount == 2 || Global::RoughCutCount == 3) && rCnt == 0){
                shallowStart = true;
                //粗切込み量削っても、最終形状より余裕がある（大きくなる）場合は、切込み量削る（マテリアルサイズー切込み量>切削ターゲットサイズ）
                if(material_r[i] - (_roughCut1Amount + _finishMargin) > in_rrOrg[i]){
                    in_rr[i] = material_r[i] - _roughCut1Amount; //切削ターゲットサイズ＝マテリアルサイズー切込み量
                }
                //粗切込み量削ると、最終形状より小さくなる場合は最終形状とイコールにする（マテリアルサイズ ー 切込み量 <= ターゲットサイズ）
                else{
                    in_rr[i] = in_rrOrg[i] + _finishMargin;  //切削ターゲットサイズ＝最終形状
                }
                //次の(2回目)のマテリアルサイズを保存しておく
                material_rr[i] = in_rr[i];
                //qDebug() << in_rr[i] << "," << in_rrOrg[i]; //
            }
            //切削2回削りの2回目
            else if(Global::RoughCutCount == 2 && rCnt == 1){
                shallowStart = false;
                //ターゲットサイズは、オリジナルのターゲット…
                in_rr[i] = in_rrOrg[i];
                //マテリアルサイズは１回目のターゲットサイズ
                material_r[i] = material_rr[i];
            }
            //切削3回削りの2回目
            else if(Global::RoughCutCount == 3 && rCnt == 1){
                shallowStart = true;
                //2回目マテリアルサイズ ー 切込み量 ＞ ターゲットサイズ なら・・・
                if(material_rr[i] - (_roughCut1Amount  + _finishMargin) > in_rrOrg[i]){
                    in_rr[i] = material_rr[i] - _roughCut1Amount; //ターゲットサイズは 2回目マテリアルサイズ ー 切込み量
                }
                //マテリアルサイズ ー 切込み量 ＞ ターゲットサイズ なら・・・
                else{
                    in_rr[i] = in_rrOrg[i] + _finishMargin;  //切削ターゲットサイズ＝最終形状
                }
                //次の(3回目)のマテリアルサイズを保存しておく
                material_rr[i] = in_rr[i];
            }
            //切削3回削りの3回目
            else if(Global::RoughCutCount == 3 && rCnt == 2){
                shallowStart = false;
                //ターゲットサイズは、オリジナルのターゲット…
                in_rr[i] = in_rrOrg[i];
                //マテリアルサイズは2回目のターゲットサイズ
                material_r[i] = material_rr[i];
            }
#endif
        }
        //凹形状がないかチェックして修正
        if(ConcaveCheckAndUpdate(in_rr)){
            //結果がtrueなら本来はmaterial_rrを置き換えなければならないが微小なのでとりあえず無視
        }
        //移動平均するとしたらここだ
        intLPF(TPATH_LEN, in_rr, in_rr, 16); //32->16
        //X,Yを計算しとく
        for ( int i = 0; i < TPATH_LEN; ++i) {
            double theta = 2.0 * PI * (double)(i) / (double)TPATH_LEN;
            in_xx[i] = (int)((double)in_rr[i] * sin(theta));
            in_yy[i] = (int)((double)in_rr[i] * cos(theta));
        }

        // ★★ツールパス計算(2)★★
        // ☆☆☆ここで出力した out_x[] が toolpath1_x[] になる ☆☆☆ /////
        if( toolPath::calcToolPath(_toolRadius, in_rr, in_xx, in_yy, out_x, out_z, saku_p))
        {
            //ツールパス計算した後にも移動平均しておく
            intLPF(TPATH_LEN, out_x, out_x, 16);   //32->16

            //だんだん切込みする場合は、形をモディファイする 20261130
            if(shallowStart){
                //★★侵入から第一象限でShapeと接触する場所までを変更する★★
                //ターゲット情報をモディファイしたものに書き換え
                int startTarget = 0;
                if(rCnt == 0){
                    //１回目のマテリアルの０ポイントのR
                    startTarget = material_r[0];
                }
                //それ以外
                else{
                    startTarget = (autoByLap || toolRough) ? material_r[0]     //前の周回のターゲット
                                            : in_rr[0] + _roughCut1Amount;
                }
                //始点 (X=0, Y0) からShapeの第一象限に線を引いたとき、接線のポイントは?
                int maxPinFirstQuadrant;
#if false
                maxPinFirstQuadrant = getRRmax(in_rr, TPATH_LEN);
#else
                generate_tangent_points_cw(in_xx, in_yy, TPATH_LEN, startTarget, &maxPinFirstQuadrant);
#endif
                qDebug() << "maxPinFirstQuadrant:" << maxPinFirstQuadrant;

                int finisTarget = in_rr[maxPinFirstQuadrant];
                int stepT = (int)((double)(startTarget - finisTarget) / (double)maxPinFirstQuadrant);
                for (int i = 0; i < maxPinFirstQuadrant; i++) {
                    in_rr[i] = startTarget - stepT* i;
                    double theta = 2.0 * PI * (double)(i) / (double)TPATH_LEN;
                    //X,Yを再度作成
                    in_xx[i] = (int)((double)in_rr[i] * sin(theta));
                    in_yy[i] = (int)((double)in_rr[i] * cos(theta));
                    //接触Pまでは頂点で当たっている
                    out_x[i] = 0;
                    //削点は頂点なのでインデックスと同じ
                    saku_p[i] = i;
                }
            }
            // else{
            // }

            //砥石の切削軌跡をX,Y座標にする
            for (int i = 0; i < TPATH_LEN; i++)
            {
                double theta = 2.0 * PI * (double)(i) / (double)TPATH_LEN;
                int xx = (int)((in_rr[i] + out_x[i] + (double)_toolRadius * cos(TOOL_ANGLE)) * sin(theta));
                int yy = (int)((in_rr[i] + out_x[i] + (double)_toolRadius * cos(TOOL_ANGLE)) * cos(theta));
                toolX[i] = (double)xx / 1000.0; //um
                tooly[i] = (double)yy / 1000.0; //um
            }
            //★★切削体積計算★★ ☆☆☆ここで toolpath1_t が決定する☆☆☆
            toolPath::calcCutAmount(material_r, in_rr, toolX, tooly, saku_p, vm_out, shallowStart);

            timer1 = timer.elapsed();
            qDebug() << "calcToolPath and calcCutAmount:" << timer1 << "(ms)";

            ///メカ用のデータを作成する////
            /// Vmは、B軸の割込み時間（値が小さいほど高速、値が大きいほど低速）に置き換える。
            /// 最高速は10(ms)、最低速は1000(ms)のレンジとする
            /// 必要に応じて、数値の範囲を別の範囲に変換が必要、線形補間（マッピング）の公式ともいう
            int* zTmp = new int[TPATH_LEN];  //toolpath1_z[]
            int* tTmp = new int[TPATH_LEN];  //toolpath1_t[]
            for (int i = 0; i < TPATH_LEN; i++) {
#ifdef WITH_MOMENT
                //B軸の割込み周期は Vmだが10未満の場合は10にする
                int _bms = (int)vm_out[i];
                if (_bms >= 10)
                {
                    tTmp[i] = _bms;
                }
                else
                {
                    tTmp[i] = 10;
                }
#else
                tTmp[i] = (int)(vm_out[i] * 100.0);
#endif
                //Z値の計算 ☆★☆粗削りが対象なので、ターゲットターゲット前面とマテリアルの後面の中間をZにしている☆★☆
                int fh, rh;
                //ターゲットの前面の高さ
                calcLensHeightS(_frontCurve, in_rr[i], &fh);
                //マテリアルの後面の高さ
                calcLensHeightS(_rearCurve, material_r[i], &rh);
                rh += _centerThickness;
                zTmp[i] = (fh + rh) / 2;   //真ん中狙いなので1/2
            }
            //速度係数(A) ☆値が小さいほど速度が早くなる☆
            //速度係数(B) ☆1.0なら変化なし、小さいほど高負荷で遅くなる、大きいほど高負荷で早くなる
            double speedFactor = (double)_roughCutTimeEffect / 100.0; // 7～10 (0.07-0.10) くらいが適正限界らしい
            int tMax = 0; //時間の最大をはかる
            //速度の調整用ログ: 周回ごとに RoughSpeed_lap<k>.csv（i, 距離r(mm), 体積vm(mm3), 負荷L, 式の時間T(ms), 下限後の時間(ms)）
            std::ofstream speedLog(QString("RoughSpeed_lap%1.csv").arg(rCnt + 1).toStdString());
            if (speedLog.is_open()) {
                speedLog << "# level=" << _roughSpeed.level << " a(level10)=" << _roughSpeedABase << " a(used)=" << _roughSpeedA
                         << " b=" << _roughSpeed.b << " m=" << _roughSpeed.m << " material=" << Global::materialType.toStdString() << "\n";
                speedLog << "i,r_mm,vm_mm3,load,T_ms,T_final_ms\n";
            }
            for (int i = 0; i < TPATH_LEN; i++)  {
#ifdef WITH_MOMENT
                tTmp[i] = (int)((double)tTmp[i] * 0.7 * pow(speedFactor,_roughCutTimeEffect2) * 1000); //usなので1000倍
#else
                //負荷 L = vm × (r/25mm)^m → 1点の時間 T = a' × L^b (ms)  2026-12-09
                //  a'=24.5×(A/100)^B, b=1, m=0 なら今までの式 vm×100×0.245×(A/100)^B と同じ
                {
                    //今までと同じく 0.01mm3 単位に切り捨て（(int)(vm×100)）
                    double vm = (double)(int)(vm_out[i] * 100.0) / 100.0;
                    if (vm < 0.0) vm = 0.0;
                    double load = vm;
                    double rMm = (double)(material_r[i] + in_rr[i]) / 2.0 / 1000.0; //削る所の距離(mm)
                    if (_roughSpeed.m > 0.0 && rMm > 0.0) load = vm * pow(rMm / ROUGH_SPEED_R0_MM, _roughSpeed.m);
                    double tMs = _roughSpeedA * ((_roughSpeed.b == 1.0) ? load : pow(load, _roughSpeed.b));
                    tTmp[i] = (int)(tMs * 1000.0); //usなので1000倍
                    if (speedLog.is_open()) {
                        speedLog << i << "," << rMm << "," << vm << "," << load << "," << tMs;
                    }
                }
                Q_UNUSED(speedFactor);
                if(tMax < tTmp[i]) tMax = tTmp[i];
                //分厚いレンズで軸ズレ、B軸脱調するので最低時間を最大Tの1/5 usにする
                int minTime = tMax / 5;
                if(tTmp[i] < minTime) tTmp[i] = minTime;
                if (speedLog.is_open()) speedLog << "," << tTmp[i] / 1000.0 << "\n";
#endif
                passTime[rCnt] += tTmp[i];
            }
            //===== 1周の時間の範囲 [最短, 最長] =====
            //  最短より短い → 全点を同じ倍率で遅くする（B軸の回転を遅くする）
            //  最長より長い → 速くはしない（2026-12-09）。Auto なら回数を増やして最長以下にする（下の試行ループ）
            passTimeRaw[rCnt] = passTime[rCnt] / 1000;
            {
                long long sumUs = passTime[rCnt];
                double scale = 1.0;
                //B-axis speed(rpm) で1周の時間をそろえる処理は廃止（負荷の限界を超えるため）2026-12-09
                if (_roughLapMinMs > 0 && sumUs > 0 && sumUs < (long long)_roughLapMinMs * 1000) {
                    scale = (double)_roughLapMinMs * 1000.0 / (double)sumUs;
                }
                else if (_roughLapMaxMs > 0 && sumUs > (long long)_roughLapMaxMs * 1000) {
                    //最長を超えても速くはしない（軸ズレするので）。Auto なら回数を増やして収める
                    qDebug() << "!! Rough pass" << rCnt + 1 << "lap time" << sumUs / 1000 << "ms > max"
                             << _roughLapMaxMs << "ms (not speeded up)";
                }
                if (scale != 1.0) {
                    passTime[rCnt] = 0;
                    for (int i = 0; i < TPATH_LEN; i++) {
                        tTmp[i] = (int)((double)tTmp[i] * scale);
                        passTime[rCnt] += tTmp[i];
                    }
                }
            }
            passTime[rCnt] = passTime[rCnt] / 1000;
            if (rCnt < 5) cuttingTime[rCnt] = passTime[rCnt];
             qDebug() << "cuttingTime[" << rCnt + 1 << "]:" << passTime[rCnt];
            ////★周回のバッファを使う★
            pathB = passB[rCnt].data();
            pathX = passX[rCnt].data();
            pathZ = passZ[rCnt].data();
            pathT = passT[rCnt].data();
            /// インデックスから1000個B,X,Z,Tをコピーする
            // テーブルの最初は切込み位置を設定
            pathB[0] = -1;  //意味ないけど
            //切削１回目・・・
             if(rCnt == 0){
                pathX[0] = material_r[0] + _toolRadius * cos(TOOL_ANGLE) + 1000;  //マテリアル半径＋砥石半径＋砥石あたるまでのマージン1mm
            }
             //だんだん切込みの2周目以降（N回削りの 2..N-1 周目）
             else if(shallowStart && rCnt >= 1) {
                 pathX[0] = in_rr[0] + out_x[0] + _toolRadius * cos(TOOL_ANGLE); //pathX[1]と同じ
             }
             //それ以外・・・
             else {
                 pathX[0] = material_r[0] + _toolRadius * cos(TOOL_ANGLE);  //マテリアル半径＋砥石半径 マージンは不要
             }
            pathX[0] -= TOOL_PATH_ADJ;
            pathZ[0] = zTmp[0];     //最初のZ
            //★★★だんだん切込みのときは切込み時間は不要★★★
            if(shallowStart){
                pathT[0] = 1000; //とりあえず
            }
            else{
                pathT[0] = roughIntoTime; //★切削の最初の時間は切込み時間★
            }
            pathTableIndex = 1; //テーブルインデックス 最初は1
            // [1]-[1000]は切削データ
            for (int i = 0 ; i < TPATH_LEN; i++, ++pathTableIndex) {
                pathB[pathTableIndex] = i;
                pathX[pathTableIndex] = in_rr[i] + out_x[i] + _toolRadius * cos(TOOL_ANGLE); //砥石を含む
                pathX[pathTableIndex] -= TOOL_PATH_ADJ;
                pathZ[pathTableIndex] = zTmp[i];
                pathT[pathTableIndex] = tTmp[i];
            }
            // ///////玉すり機用のデータを作成する。ここまで /////////

            //削点をポイントとの差にして平均化する方法 20260703
            for (int i = 0; i < TPATH_LEN; i++) {
                int diff = saku_p[i] - i;
                //最後の数ポイントがひっくり返ったら
                if(abs(diff) > 500) diff = 999 + saku_p[i] - i;
                saku_p[i] = diff;
            }
            intLPF(TPATH_LEN, saku_p, saku_p, 16);  //それから平均化する  32->16

            //デバッグのためにファイルに書き込む(1)
            QString debugFname1 = QString("DebugToolPass_%1.csv").arg(rCnt + 1);
            QFile fileW(debugFname1);
            // ファイル書き込みモードで開く (既存の内容は消える)
            if (fileW.open(QIODevice::WriteOnly | QIODevice::Text)) {
                QTextStream out(&fileW);
                out << "in_rr, in_xx, in_yy, out_x, outR, outX, outY, saku_p, out_z, Vm" << "\n";
                for (int i = 0; i < TPATH_LEN; ++i) {
                    double	theta= 2.0 * PI * i / TPATH_LEN;
                    //砥石を含まない場合
                    //int outR = in_rr[i] + out_x[i];
                    //砥石を含む場合
                    int outR = in_rr[i] + out_x[i] + _toolRadius * cos(TOOL_ANGLE);
                    // X,Yを計算
                    int outX = (int)((double)(outR) * sin( theta ));
                    int outY = (int)((double)(outR) * cos( theta ));
                    // データをカンマで区切って書き込む
                    out //<< QString::number(material_r[i]) << ","
                        << QString::number(in_rr[i]) << "," << QString::number(in_xx[i]) << "," << QString::number(in_yy[i]) << ","
                        << QString::number(out_x[i]) << ","<< QString::number(outR) << "," << QString::number(outX) << "," << QString::number(outY) << ","
                        << QString::number(saku_p[i]) << "," << QString::number(out_z[i]) << "," << QString::number(vm_out[i]) << "\n"; // 改行を追加
                }
                fileW.close();
            }
            else{
                qDebug() << "File Not Open!!";
            }
            delete[] zTmp;
            delete[] tTmp;
        }
        else
        {
            qDebug() << "CalcToolPathAndCutAmount Error!!";
            return false;
        }
    }
    //===== Auto(1周時間): いちばん長い周回が最長を超えていたら回数を増やして計算し直す =====
    {
        int maxRaw = 0;
        for (int r = 0; r < roughN; ++r) if (maxRaw < passTimeRaw[r]) maxRaw = passTimeRaw[r];
        qDebug() << "Rough N =" << roughN << "max lap(raw):" << maxRaw << "ms";
        if (autoByLap && maxRaw > _roughLapMaxMs && roughN < ROUGH_COUNT_MAX) {
            int next = roughN + 1;
            //1回目の結果から見当をつける（1周の負荷はおおよそ 1/N になる）
            if (trial == 0) {
                int est = (maxRaw + _roughLapMaxMs - 1) / _roughLapMaxMs;
                if (est > next) next = est;
            }
            if (next > ROUGH_COUNT_MAX) next = ROUGH_COUNT_MAX;
            roughN = next;
            continue;
        }
        if (autoByLap && maxRaw > _roughLapMaxMs) {
            qDebug() << "!! Rough count reached max" << ROUGH_COUNT_MAX << "but lap time still over max";
        }
    }
    break;
    }   //===== 試行ループここまで =====
    Global::RoughCutCount = roughN;
    qDebug() << "Global::RoughCutCount(final):" << Global::RoughCutCount;
    ////ここまで///////////////////////////////////////////////

    //メカの変数に書き込まれたかを確認するためにファイルに書き込む(2)  ★周回数に関係なく全周回を横に並べる★
    QFile fileW("MechaArrayRaugh.csv");
    // ファイル書き込みモードで開く (既存の内容は消える)
    if (fileW.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&fileW);
        for (int r = 0; r < roughN; ++r) {
            out << (r ? "," : "") << "B" << r + 1 << ",X" << r + 1 << ",Z" << r + 1 << ",T" << r + 1;
        }
        out << "\n";
        for (int i = 0; i <= TPATH_LEN ; i++) {
            for (int r = 0; r < roughN; ++r) {
                out << (r ? "," : "")
                    << QString::number(passB[r][i]) << ","
                    << QString::number(passX[r][i]) << ","
                    << QString::number(passZ[r][i]) << ","
                    << QString::number(passT[r][i]);
            }
            out << "\n";
        }
    }
    else{
        qDebug() << "\nCan not Open File  [MechaArrayRaugh.csv]\n";
        return false;
    }
    fileW.close();

    //今までの toolpath1/2/3 も残しておく（他で参照していた場合のため、最初の3周分だけ）
    for (int i = 0; i <= TPATH_LEN; ++i) {
        if (roughN >= 1) { toolpath1_b[i] = passB[0][i]; toolpath1_x[i] = passX[0][i]; toolpath1_z[i] = passZ[0][i]; toolpath1_t[i] = passT[0][i]; }
        if (roughN >= 2) { toolpath2_b[i] = passB[1][i]; toolpath2_x[i] = passX[1][i]; toolpath2_z[i] = passZ[1][i]; toolpath2_t[i] = passT[1][i]; }
        if (roughN >= 3) { toolpath3_b[i] = passB[2][i]; toolpath3_x[i] = passX[2][i]; toolpath3_z[i] = passZ[2][i]; toolpath3_t[i] = passT[2][i]; }
    }

    //ここで使ったアプリ変数をシステムに保存 ///////////////
    QSettings lensSetting("Fujipixi", "LensEdger");
    lensSetting.setValue("MaterialDiameter", DATA_3D->material_diameter);
    lensSetting.setValue("CenterThickness", DATA_3D->centerThickness);
    lensSetting.setValue("FrontCurve", DATA_3D->frontCurve);
    lensSetting.setValue("RearCurve", DATA_3D->rearCurve);

    timer1 = timer.elapsed();
    qDebug() << "All calcuration Time:" << timer1 << "(ms)";

    //ツールパスデータをグローバル変数に格納しておく
    //  1周目          : ToolPathAryR1 [S,X,Z,T]   （1回削りは "R1"、N回削りは "RM" で送る）
    //  2周目..N周目   : ToolPathAryRN [X,Z,T]     （"RN" で、メカから TPATH_NEXT が来たら1周ずつ送る）
    //  T は1行目(アプローチ)だけ ms のまま、それ以外は 1/10 にする（今までと同じ）
    auto tEnc = [](int i, int t) -> uint16_t { return (i == 0) ? (uint16_t)t : (uint16_t)(t / 10); };
    for (int i = 0; i < TPATH_LEN + 1; ++i) {
        Global::ToolPathAryR1[i][0] = (uint16_t)in_rrOrg[i]; //Shapeデータを送信用グローバル変数に格納
        Global::ToolPathAryR1[i][1] = (uint16_t)passX[0][i];
        Global::ToolPathAryR1[i][2] = (uint16_t)passZ[0][i];
        Global::ToolPathAryR1[i][3] = tEnc(i, passT[0][i]);
    }
    Global::ToolPathAryRN.assign(roughN - 1, std::vector<uint16_t>((TPATH_LEN + 1) * 3, 0));
    for (int r = 1; r < roughN; ++r) {
        std::vector<uint16_t> &ary = Global::ToolPathAryRN[r - 1];
        for (int i = 0; i < TPATH_LEN + 1; ++i) {
            ary[i * 3 + 0] = (uint16_t)passX[r][i];
            ary[i * 3 + 1] = (uint16_t)passZ[r][i];
            ary[i * 3 + 2] = tEnc(i, passT[r][i]);
        }
    }
    //粗削り回数でデータタイプを設定する
    Global::ToolPathType = (roughN == 1) ? toolPathType::Rough1st : toolPathType::RoughMulti;
    Global::RoughPassSending = 1;   //最初に送るのは1周目
    Global::LapCount = roughN;
    Global::LapNoShape = false;

    //=====メッセージを出す======//
    QString timeText;
    for (int r = 0; r < roughN; ++r) {
        timeText += "切削時間(" + QString::number(r + 1) + "): " + QString::number(passTime[r] / 1000.0, 'f', 1) + " (s)\n";
    }
    if(msgbox) {
        //ループで toast() するとハングするので使えない
        qDebug() << "Tool Path Calculation Done";
        qDebug() << ">>>>>>>   Thinking time:" << QString::number(timer1) << "(ms)";
        for (int r = 0; r < roughN; ++r) {
            qDebug() << ">>>>>>> Cut time" << r + 1 << ":" << QString::number(passTime[r] / 1000.0, 'f', 1) << "(s)";
        }
    }
    else{
         QMessageBox::information(nullptr, "設定値",
              "パス計算時間 :" + QString::number(timer1) + " (ms)\n" +
              "侵入部厚み  : " + QString::number(thick_at_PointZero) + " (um)\n" +
              "最大負荷   : " + QString::number(vmMax,'f', 0) + " (Vm) Auto時のみ表示\n" +
              "侵入時間   : " + QString::number(roughIntoTime) + " (ms)\n" +
              "切削回数   : " + QString::number(roughN) + " (回)" + (autoByLap ? " Auto(1周時間)" : "") + "\n" +
              "1周時間範囲: " + QString::number(_roughLapMinMs / 1000.0, 'f', 1) + "～" + QString::number(_roughLapMaxMs / 1000.0, 'f', 1) + " (s) 0=制限なし\n" +
              "速度    : 段階 " + QString::number(_roughSpeed.level) + "  a=" + QString::number(_roughSpeedA, 'g', 4) +
                  " (段階10: " + QString::number(_roughSpeedABase, 'g', 4) + ")  b=" + QString::number(_roughSpeed.b) +
                  "  m=" + QString::number(_roughSpeed.m) + "\n" +
              timeText
         , QMessageBox::Ok);
    }
    delete[] in_rrOrg;
    delete[] rrOrg;
    delete[] xxOrg;
    delete[] yyOrg;
    delete[] in_xx;
    delete[] in_yy;
    delete[] in_rr;
    delete[] material_rr;
    return true;
}

///=====================================================
/// \brief 一般ツールパス計算
/// \param Global::WheelSelect
/// \return
///=====================================================
bool toolPath::CalcToolPathGeneral()
{
    /* ---フレームタイプの知り方---------------------------
    /// select_lens_frame_type_btn
    /// Bevel-PLA, Bevel-Metal, Flat, Groove
    if (Global::frameType == "Bevel-Metal" || Global::frameType == "Bevel-PLA") {
        if(Global::polishType == "Polish-On"){       }
        else{        }
    } else if (Global::frameType == "Flat") {
        if(Global::polishType == "Polish-On"){    }
        else{     }
    } else if (Global::frameType == "Groove") {   }
    ------------------------------------------ */
    int intoTime;
    //設定値初期化
    if(!Initial()) return false;
    /*
    上記を実行すると下記変数が決まる
    Global::WheelSelect 砥石番号(1-9)
    _finishMargin       仕上しろ
    _toolRadius         砥石半径
    _materialSize       マテリアルサイズ(ここでは使わない)
    _centerThickness    中心厚み
    _frontCurve         前カーブ
    _rearCurve          後カーブ
    */
    //timer.start(); // 計測開始
    //どっちのレンズ？
    Side lens_side = Global::lensSide;
    //ツールパスバッファクリア
    memset(toolpath1_b, 0, sizeof(int) * (TPATH_LEN + 10));
    memset(toolpath1_x, 0, sizeof(int) * (TPATH_LEN + 10));
    memset(toolpath1_z, 0, sizeof(int) * (TPATH_LEN + 10));
    memset(toolpath1_t, 0, sizeof(int) * (TPATH_LEN + 10));

    //描画データからターゲットのRを取り出す -> in_rr
    int* in_rr = new int[ORGN_LEN];
    // for (int i = 0; i < ORGN_LEN; ++i) {   //★10倍してumにする
    //     in_rr[i] = DATA_2D->orgPolarCoords[lens_side][i] * 10;
    // }
    // DataReverse(in_rr);

    //サイズ調整後の形状
    QPair<QVector<double>, QVector<double>> modifiedPoints = DATA_2D->getModifiedPoints(lens_side);
    DataReverse(modifiedPoints); //VCAからFUJI形式に変換
    //X,YからRを求める
    Calc_R_From_XY(modifiedPoints, in_rr);
    //レイアウト情報をチェック/
    // DBL
    int dbl = DATA_2D->DBL * 1000;
    //ΔDT
    int dep = (int)(DATA_2D->epHeights[lens_side] * 1000);
    //HBOX
    int hvox = DATA_2D->lensOrgArea[lens_side].width() * 10;
    //ΔPD
    int dpd = (hvox / 2) + (dbl / 2) - (DATA_2D->pupilDistances[lens_side] * 1000);
    //デバッグ///
    {
        int pDistR = DATA_2D->pupilDistances[Side::Right] * 1000;   //R側PD
        int pDistL = DATA_2D->pupilDistances[Side::Left] * 1000;    //L側PD
        int pDistT = DATA_2D->pupilDistances[Side::RightAndLeft] * 1000; //両眼PD
        qDebug() << "////////\nDBL:"  << dbl
                            << "\nHBOX:" << hvox
                            << "\npDistR:" << pDistR
                            << "\npDistL:" << pDistL
                            << "\npDistT:" << pDistT
                            << "\nPD:" << dpd
                            << "\nEP:" << dep
                            << " \n\\\\\\\\\\\\";
    }
    ///枠芯・光芯対応 start /////
    //枠芯は対応していない    false=枠芯、true=光芯
    if(Global::isFrameCenterMode == false){ //false=枠芯、true=光芯
        qDebug() << "Not support Frame Center Mode";
        ; // in_rrTmp() のままなにもしない
    }
    //光芯の場合
    else{
        //元データの中心点移動する  方向によって中心点移動のX側の符号が違うので・・・
        if(lens_side == Side::Right){
            toolPath::shiftCenterPoint(-dpd, -dep, in_rr, in_rr); // R
        }
        else{
            toolPath::shiftCenterPoint(+dpd, -dep, in_rr, in_rr); // L
        }
    }
    ///枠芯光芯 end ////////////

    //ツールパス計算する前に１回、移動平均しておく
    intLPF(TPATH_LEN, in_rr, in_rr, 8); //32->8
    //ツールパス計算用のデータ用意
    int* in_xx = new int[ORGN_LEN];
    int* in_yy = new int[ORGN_LEN];
    for ( int i = 0; i < TPATH_LEN; ++i) {
        double theta = 2.0 * PI * (double)(i) / (double)TPATH_LEN;
        in_xx[i] = (int)((double)in_rr[i] * sin(theta));
        in_yy[i] = (int)((double)in_rr[i] * cos(theta));
    }
    // ★★ツールパス計算★★ ☆ここから out_x から toolpath1_x が決定する☆
    if( !toolPath::calcToolPath(_toolRadius, in_rr, in_xx, in_yy, out_x, out_z, saku_p)){
        qDebug() << "General CalcToolPath() Error!";
        return false;
    }
    //ツールパス計算した後にも移動平均しておく
    intLPF(TPATH_LEN, out_x, out_x, 8); //X方向 32->8

    //============================
    //=== ツールパスデータ作成 ==========
    //============================
    //*****Zデータを作る***
    int* zData = new int[TPATH_LEN];  //toolpath1_z[]
    //削点をポイントとのズレにして平均化する ★Zデータのスタイラス補正用★
    int *sakuDiff = new int[TPATH_LEN]; //ズレ用バッファを用意
    for (int i = 0; i < TPATH_LEN; ++i) {
        int diff = saku_p[i] - i;
        //最後の数ポイントがひっくり返ったら
        if(abs(diff) > 500) diff = 999 + saku_p[i] - i;
        sakuDiff[i] = diff;
    }
    //削点の移動平均
    intLPF(TPATH_LEN, sakuDiff, sakuDiff, 16); //

#ifdef DEFAULT_BEVEL_POSITION  //デフォルト設定で算出されたZ位置を使う(これが正規)
    //コピーするだけで
    memcpy(zData, DATA_3D->bevelZ, sizeof(int) * TPATH_LEN);
    qDebug() << "On General. DEFAULT_BEVEL_POSITION  MaxEdgeThic:" << Global::MaxEdgeThickness;
#else
    int *allayFH;  //単位はum
    int *allayRH;  //単位はum
    qDebug() << "On Gloove. NO DEFAULT_BEVEL_POSITION";
    //========厚みデータがある場合========
    if(Global::ThicknessTraceFlg){
        qDebug() << "ThicknessTraceFlg is TRUE\n";
        //RLでバッファが違うので・・・
        if(Global::lensSide == Side::Right){
            allayFH = thickness_data_rf_height;     //1000ポイント、単位um
            allayRH = thickness_data_rr_height;
        } else if(Global::lensSide == Side::Left){
            allayFH = thickness_data_lf_height;
            allayRH = thickness_data_lr_height;
        } else {
            // QMessageBox()は使えないみたい
            qDebug() << "CalcToolPathGeneral() Error!! lensSide was Unkown";
            return false;
        }
        //実際の厚みの真ん中狙いをする場合
        //★★★ツールパスデータはマイナスを許さないのでマイナスがあれば押し上げる★★★
        int min = 0;
        //フロントの最小値を探る
        for (int i = 0; i < TPATH_LEN; i++) {
            if(allayFH[i] < min) min = allayFH[i];
        }
        //マイナスがあれば全体がマイナスにならないように押し上げる
        if(min < 0){
            for (int i = 0; i < TPATH_LEN; i++) {
                allayFH[i] = allayFH[i] - min;
                allayRH[i] = allayRH[i] - min;
            }
        }
        //厚みデータの移動平均
        intLPF(TPATH_LEN, allayFH, allayFH, 8);
        intLPF(TPATH_LEN, allayRH, allayRH, 8);
        //前面と後ろ高さの中点をZデータにする ★とりあえずなので変更すること★
        for (int i = 0; i < TPATH_LEN; ++i) {
            int fh, rh;
            fh = allayFH[i];
            rh = allayRH[i];
            zData[i] = (fh + rh) / 2;   //真ん中狙いなので1/2
        }
        ////ここまで////
    }
    //========厚みデータがない場合======== if(!Global::ThicknessTraceFlg)
    else{
        qDebug() << "On General. Thickness data as 'Not Available'";
        //allayF,HallayRHをnewするのと同じ （これがないと例外発生する）
        if(Global::lensSide == Side::Right){
            allayFH = thickness_data_rf_height;     //1000ポイント、単位um
            allayRH = thickness_data_rr_height;
        } else if(Global::lensSide == Side::Left){
            allayFH = thickness_data_lf_height;
            allayRH = thickness_data_lr_height;
        } else {
            qDebug() << "CalcToolPathGloove() Error!! lensSide was Unkown";
            return false;
        }
        //----表示されているレイアウトで計算して前面と後面の中間にヤゲンを立てる
        for (int i = 0; i < TPATH_LEN; i++) {
            int fh, rh;
            //ターゲットの前面の高さ
            calcLensHeightS(_frontCurve, in_rr[i], &fh);
            allayFH[i] = fh;
            //ターゲットの後面の高さ
            calcLensHeightS(_rearCurve, in_rr[i], &rh);
            rh += _centerThickness;
            allayRH[i] = rh;
            zData[i] = (fh + rh) / 2;   //真ん中狙は1/2
        }
        //逆に zData を DATA_3D->bevelZ にコピーする
        memcpy(DATA_3D->bevelZ, zData, sizeof(int) * TPATH_LEN);
    }
#endif
    //★★★最後にすべてのケースでZのスタイラス補正★★★
    //Zデータの移動平均
    int *adjstZ = new int[TPATH_LEN];
    intLPF(TPATH_LEN, adjstZ, zData, 16); //zData を adjstZ に展開 移動平均込み
    //削点のズレで砥石の位置を補正したZデータを作る
    for (int i = 0; i < TPATH_LEN; i++) {
        int ii = i + sakuDiff[i];
        if     (ii < 0)   ii = 999 + ii; //バグ (-) > (+)
        else if(ii > 999) ii = ii - 999;
        zData[i] = adjstZ[ii];
    }
    //Zデータ作成はここまで============

    //ファイルかきこみ-------------
    {
        QFile fileWt("ToolPathThickAndBevel_General.csv");
        // ファイル書き込みモードで開く (既存の内容は消える)
        if (fileWt.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream out(&fileWt);
            out << "FRONT,REAR,Bevel, saku_p, sakuDiff\n" ;
            for (int i = 0; i < TPATH_LEN; ++i) {
#ifdef DEFAULT_BEVEL_POSITION
                out <<  DATA_3D->frontZ[i] << ',' << DATA_3D->rearZ[i] << ',' << zData[i] << ',' << saku_p[i] << ',' << sakuDiff[i] << "\n";
#else
                out <<  allayFH[i] << ',' << allayRH[i] << ',' << zData[i] << "\n";
#endif
            }
        }
        else{
            qDebug() << "\nCan not Open [ToolPathThickAndBevelGeneral.csv] \n";
        }
        fileWt.close();
    }

    //T(時間)のデータを作る
    int* tTmp = new int[TPATH_LEN];  //toolpath1_t[]
    int tBase = _finishCutTime; //システム設定値から
    int cuttMargin; //切込み開始のスタート位置（レンズに当たるまでの遊び距離）
    //砥石が仕上げヤゲン、平なら・・・
    if(Global::WheelSelect == WheelFinishBevel || Global::WheelSelect == WheelFinishFlat){
        //コバの最大厚みがXXXum以上のときはツールパスデータタイプを2回削り(4)にして切削時間も1.5倍にする
        qDebug() << "MaxEdgeThicknes:" << Global::MaxEdgeThickness << "Fiinsh2Threshold:" << ReadValueData(Fiinsh2Threshold);
        if(Global::MaxEdgeThickness > ReadValueData(Fiinsh2Threshold)){
            Global::ToolPathType = toolPathType::Finish2nd;
            tBase = (int)((double)tBase * 1.5);
        }
        //それ以外は1回削り
        else{
            Global::ToolPathType = toolPathType::Finish1st;
        }
        cuttMargin = _finishMargin + 500; //切込み開始のスタート位置（レンズに当たるまでの遊び距離）
    }
    //砥石がポリッシュヤゲン、ポリッシュ平なら・・・
    else { //WheelPolishBevel/WheelPolishFlat
        tBase = (int)((double)tBase * 1.5); //とりあえず、システム設定の1.5倍
        Global::ToolPathType = toolPathType::Polish;
        cuttMargin = 0 + 500; //ポリッシュは切込み量なし
    }
    //===== 仕上げ平/V・鏡面平/V の N回（粗と同じ「1周ずつ送る」方式。RPiが全周回を決める）=====
    //  k周目(1..N)は 形 + (N-k)*d を削る。仕上げは d = 仕上げしろ ÷ N、鏡面は設定値
    //  仕上げの回数が Auto なら今まで通りの回数（上で決めた Finish1st=1回 / Finish2nd=2回）
    bool lapStream = false;
    std::vector<int> lapOff;    //k周目の形からの残し量(um)。最後は0（鏡面を残す仕上げは鏡面のAllowance）
    double lapRpm = 0.0;        //B軸回転速度(rpm) 0=今の速度計算
    if (Global::WheelSelect == WheelFinishBevel || Global::WheelSelect == WheelFinishFlat ||
        Global::WheelSelect == WheelPolishBevel || Global::WheelSelect == WheelPolishFlat) {
        const bool polish = (Global::WheelSelect == WheelPolishBevel || Global::WheelSelect == WheelPolishFlat);
        lapOff.clear();
        //仕上げのあとに鏡面砥石があれば、その Allowance（鏡面で削る量）を仕上げで残す
        int polishAllowUm = 0;
        if (!polish) {
            for (int w = Global::CurrentWheelIndex + 1; w < Global::CurrentWheelList.size(); ++w) {
                const int wn = Global::CurrentWheelList.at(w);
                FinishToolParam pp;
                if ((wn == WheelPolishBevel || wn == WheelPolishFlat) &&
                    toolCutFinishParam(wn, Global::materialType, pp)) {
                    polishAllowUm = (int)(pp.allowanceMm * 1000.0);
                    break;
                }
            }
            if (polishAllowUm > (int)_finishMargin) polishAllowUm = (int)_finishMargin;
        }
        FinishToolParam tp;
        const bool toolSet = toolCutFinishParam(Global::WheelSelect, Global::materialType, tp);
        if (toolSet && !polish && tp.feedMm > 0) {
            //仕上げ: 仕上げしろ(−鏡面のAllowance)を Feed ずつ削る
            const int total = (int)_finishMargin - polishAllowUm;
            const int feed = (int)(tp.feedMm * 1000.0);
            int n = (total + feed - 1) / feed;
            if (n < 1) n = 1;
            if (n > ROUGH_COUNT_MAX) n = ROUGH_COUNT_MAX;
            for (int k = 1; k <= n; ++k) lapOff.push_back(polishAllowUm + qMax(total - k * feed, 0));
        }
        else if (toolSet && polish) {
            //鏡面: Allowance を Feed ずつ削り、そのあと形どおりの位置で Times 回（スパークアウト）
            const int allow = (int)(tp.allowanceMm * 1000.0);
            const int feed = (int)(tp.feedMm * 1000.0);
            int m = 0;
            if (allow > 0) m = (feed > 0) ? (allow + feed - 1) / feed : 1;
            for (int k = 1; k <= m; ++k) lapOff.push_back((feed > 0) ? qMax(allow - k * feed, 0) : 0);
            for (int k = 0; k < tp.times; ++k) lapOff.push_back(0);
            if (lapOff.empty()) lapOff.push_back(0);
            if ((int)lapOff.size() > ROUGH_COUNT_MAX) lapOff.erase(lapOff.begin(), lapOff.end() - ROUGH_COUNT_MAX);
        }
        else {
            //ツール画面が未設定: 設定画面の回数（今までの動き）
            int n = g_mainWindow->settingWidget->getWheelPassCount(Global::WheelSelect);
            if (n <= 0) n = (Global::ToolPathType == toolPathType::Finish2nd) ? 2 : 1;   //Auto
            if (n > ROUGH_COUNT_MAX) n = ROUGH_COUNT_MAX;
            int d = polish ? g_mainWindow->settingWidget->getPolishStepUm()
                           : (int)((_finishMargin - polishAllowUm) / n);
            if (d < 0) d = 0;
            for (int k = 1; k <= n; ++k) lapOff.push_back(polishAllowUm + (n - k) * d);
        }
        //仕上げの B-Axis Speed(rpm): 1周 = 60/rpm 秒
        if (toolSet && !polish && tp.rpm > 0) lapRpm = tp.rpm;
        Global::FinishPassCount = (int)lapOff.size();
        Global::FinishPassStepUm = 0;
        lapStream = true;
        QString offs;
        for (int o : lapOff) offs += QString::number(o) + " ";
        qDebug() << "Finish/Polish laps wheel:" << Global::WheelSelect << "N:" << lapOff.size()
                 << "offset(um):" << offs << "tool screen:" << toolSet << "polishAllow(um):" << polishAllowUm
                 << "rpm:" << lapRpm;
    }
    //周速を考慮して時間を作成
    for (int i = 0; i < TPATH_LEN; i++) {
        double tdif = (double)in_rr[0] / (double)in_rr[i];
        tTmp[i] = (int)((double)tBase * tdif);
    }
    //B-Axis Speed(rpm) の指定があれば1周の時間をそろえる（角度ごとの比率はそのまま）
    if (lapStream && lapRpm > 0) {
        long long sumUs = 0;
        for (int i = 0; i < TPATH_LEN; i++) sumUs += tTmp[i];
        if (sumUs > 0) {
            const double scale = (60.0e6 / lapRpm) / (double)sumUs;
            for (int i = 0; i < TPATH_LEN; i++) tTmp[i] = (int)((double)tTmp[i] * scale);
            qDebug() << "Finish lap time:" << sumUs / 1000 << "ms ->" << 60000.0 / lapRpm << "ms (" << lapRpm << "rpm)";
        }
    }
    intoTime = 3000; //侵入時間 とりあえず 4.5s->3s

    /// インデックスから1000個B,X,Z,Tをコピーする
    // テーブルの最初は切込み位置を設定
    toolpath1_b[0] = -1;  //意味ないけど
    toolpath1_x[0] = in_rr[0] + out_x[0] + _toolRadius * cos(TOOL_ANGLE) + cuttMargin;  //ターゲット半径＋砥石半径＋切込み量
    toolpath1_x[0] -= TOOL_PATH_ADJ;
    toolpath1_z[0] = zData[0];     //最初のZ
    toolpath1_t[0] = intoTime; //★切削の最初の時間は切込み時間(ms)★
    // [1]-[1000]は切削データ
    for (int i = 0 ; i < TPATH_LEN; i++) {
        toolpath1_b[i + 1] = i;
        toolpath1_x[i + 1] = in_rr[i] + out_x[i] + _toolRadius * cos(TOOL_ANGLE); //砥石を含む
        toolpath1_x[i + 1] -= TOOL_PATH_ADJ;
        toolpath1_z[i + 1] = zData[i];
        toolpath1_t[i + 1] = tTmp[i];
    }

#if true
    //デバッグのためにファイルに書き込む(1)
    QFile fileW( "DebugToolPassGeneral.csv");
    // ファイル書き込みモードで開く
    if (fileW.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&fileW);
        out << "in_rr, in_xx, in_yy, out_x, outR, outX, outY, sakuP" << "\n";
        for (int i = 0; i < TPATH_LEN; ++i) {
            double	theta= 2.0 * PI * i / TPATH_LEN;
            //砥石を含む場合
            int outR = in_rr[i] + out_x[i] + _toolRadius * cos(TOOL_ANGLE);
            // X,Yを計算
            int outX = (int)((double)(outR) * sin( theta ));
            int outY = (int)((double)(outR) * cos( theta ));
            // データをカンマで区切って書き込む
            out << QString::number(in_rr[i]) << ","
                << QString::number(in_xx[i]) << ","
                << QString::number(in_yy[i]) << ","
                << QString::number(out_x[i]) << ","
                << QString::number(outR)     << ","
                << QString::number(outX)     << ","
                << QString::number(outY)     << ","
                << QString::number(saku_p[i])<< "\n";
        }
        fileW.close();
    }
    else{
        qDebug() << "\nCan not Open File  [DebugToolPassGeneral.csv]\n";
        return false;
    }
    //メカの変数に書き込まれたかを確認するためにファイルに書き込む(2)
    QFile fileW2("MechaArrayFinish.csv");
    // ファイル書き込みモードで開く
    if (fileW2.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&fileW2);
        out << "B,X,Z,T,Front,Rear" << "\n";
        //frontZ/rearZ/offsetZ は TPATH_LEN(1000)個なので i % TPATH_LEN（i=1000 で範囲外を読むと、gcc -O2 がループの終わりを消して無限ループ→例外になる。ラズパイで発生 2026-12-10）
        for (int i = 0; i <= TPATH_LEN ; i++)
            out <<  QString::number(toolpath1_b[i]) << "," <<
                    QString::number(toolpath1_x[i]) << "," <<
                    QString::number(toolpath1_z[i]) << "," <<
                    QString::number(toolpath1_t[i]) << "," <<
                    DATA_3D->frontZ[i % TPATH_LEN] << "," <<
                    DATA_3D->rearZ[i % TPATH_LEN] << "\n";
    }
    else{
        qDebug() << "\nCan not Open File  [MechaArrayFinish.csv]\n";
        return false;
    }
    fileW2.close();
#endif

    //====ToolPathデータをグローバル変数に格納する=====
    //ツールパスデータをグローバル変数に格納しておく
    for(int i = 0; i < TPATH_LEN + 1; ++i){
        Global::ToolPathAryFn[i][0] = (uint16_t)toolpath1_x[i];
        Global::ToolPathAryFn[i][1] = (uint16_t)toolpath1_z[i];
        if(i == 0){
            Global::ToolPathAryFn[i][2] = (uint16_t)toolpath1_t[i]; //アプローチ速度はそのまま(um)
        }
        else{
            Global::ToolPathAryFn[i][2] = (uint16_t)(toolpath1_t[i] / 10); //それ以外は精度を1/10
        }
    }
    //1周ずつ送る: 全周回のX,Z,TをRPiで作る
    //  k周目 = 形 + lapOff[k-1]
    //  1周目: ToolPathAryFn、"RL"で送る。1行目は今まで通りの切込み位置・時間（1周目の始点より外側に 0.5mm 以上）
    //  k周目: ToolPathAryRN[k-2]、"RN"で送る。1行目X = 前の周回の始点 → 周回間にその差だけ寄せる、時間 1s
    if (lapStream) {
        const int n = (int)lapOff.size();
        for (int i = 1; i < TPATH_LEN + 1; ++i) {
            Global::ToolPathAryFn[i][0] = (uint16_t)(toolpath1_x[i] + lapOff[0]);
        }
        Global::ToolPathAryFn[0][0] = (uint16_t)qMax(toolpath1_x[0], toolpath1_x[1] + lapOff[0] + 500);
        Global::ToolPathAryRN.assign(n - 1, std::vector<uint16_t>((TPATH_LEN + 1) * 3, 0));
        for (int k = 2; k <= n; ++k) {
            std::vector<uint16_t> &ary = Global::ToolPathAryRN[k - 2];
            for (int i = 0; i < TPATH_LEN + 1; ++i) {
                int x = (i == 0) ? (toolpath1_x[1] + lapOff[k - 2]) : (toolpath1_x[i] + lapOff[k - 1]);
                ary[i * 3 + 0] = (uint16_t)x;
                ary[i * 3 + 1] = (uint16_t)toolpath1_z[(i == 0) ? 1 : i];
                ary[i * 3 + 2] = (i == 0) ? (uint16_t)1000 : (uint16_t)(toolpath1_t[i] / 10);
            }
        }
        Global::ToolPathType = toolPathType::RoughMulti;   //1周ずつ送る方式
        Global::LapCount = n;
        Global::LapNoShape = true;
        Global::RoughPassSending = 1;
    }
    qDebug() << "Tool Path GENERAL Calculation Done";
    delete[] in_xx;
    delete[] in_yy;
    delete[] adjstZ;
    delete[] tTmp;
    return true;
}

///
/// \brief  溝用ツールパス計算
/// \param  溝砥石:Global::WheelSelect == WheelGroove, R/L:Global::lensSide
/// \return 成功／失敗
/// double DATA_3D->grooveWidth;  溝幅(um)
/// double DATA_3D->grooveDepth;  溝深(um)
///
bool toolPath::CalcToolPathGloove()
{
    //設定値初期化 → _toolRadius に選択されている砥石半径が入る
    if(!Initial()) return false;//これを実行すると下記が決まる
    // Global::WheelSelect 砥石番号(1-9)
    // _finishMargin       仕上しろ
    // _toolRadius         砥石半径
    // _materialSize       マテリアルサイズ
    // _centerThickness    中心厚み
    // _frontCurve         前カーブ
    // _rearCurve          後カーブ

     _toolRadius = ReadValueData(Wheel7_Radius) * 1000.0; // 溝砥石 ex)51225
    //溝砥石の厚みの半分(um)
    const int toolThickHalf = (380 / 2); //★溝砥石の図面から★
    //溝幅、溝深さ (um)
    int gWidth = (int)(DATA_3D->grooveWidth); //um
    int gDepth = (int)(DATA_3D->grooveDepth); //um
    qDebug() << "GlooveWidth(um):" << gWidth << " GlooveDepth(um):" << gDepth;

    //ツールパスバッファクリア
    memset(toolpath1_b, 0, sizeof(int) * (TPATH_LEN + 10));
    memset(toolpath1_x, 0, sizeof(int) * (TPATH_LEN + 10));
    memset(toolpath1_z, 0, sizeof(int) * (TPATH_LEN + 10));
    memset(toolpath1_t, 0, sizeof(int) * (TPATH_LEN + 10));
    memset(toolpath2_z, 0, sizeof(int) * (TPATH_LEN + 10)); //溝2周目

    int *targetR = new int[ORGN_LEN];       //ターゲットR
    int *materialR = new int[ORGN_LEN];     //マテリアルR（溝太り防止アルゴリズムで使う）
#if false
    //描画データからターゲットのRを取り出す -> targetR
    for (int i = 0; i < ORGN_LEN; ++i)
    {   //★10倍してumにする                       どっちのレンズ？
        targetR[i] = DATA_2D->orgPolarCoords[Global::lensSide][i] * 10;
        //マテリアルを作る
        materialR[i] = targetR[i];
        //溝深さをマイナスしてターゲットを作る
        targetR[i] -= gDepth; //
    }
#else
    //サイズ調整後の形状
    QPair<QVector<double>, QVector<double>> modifiedPoints = DATA_2D->getModifiedPoints(Global::lensSide);
    DataReverse(modifiedPoints); //VCAからFUJI形式に変換
    //X,YからRを求める ここでRは10倍している ★データの並びはFUJI形式でないとデータが壊れるので注意★
    Calc_R_From_XY(modifiedPoints, targetR);
    for (int i = 0; i < ORGN_LEN; ++i){
        //マテリアルShapeを作る
        materialR[i] = targetR[i];
        // //溝深さをマイナスしてターゲットを作る
        // targetR[i] -= gDepth; //
    }
    //オフセット関数で溝深さをマイナスした形状を作る
    ShapeOffset(targetR, targetR, -gDepth);
    // //デバッグ
    // qDebug() << "materialR, targetR";
    // for (int i = 0; i < ORGN_LEN; ++i){
    //     qDebug() << materialR[i] << "," << targetR[i];
    // }

#endif
    //レイアウト情報をチェック/
    // DBL
    int dbl = DATA_2D->DBL * 1000;
    //ΔDT
    int dep = (int)(DATA_2D->epHeights[Global::lensSide] * 1000);
    //HBOX
    int hvox = DATA_2D->lensOrgArea[Global::lensSide].width() * 10;
    //ΔPD
    int dpd = (hvox / 2) + (dbl / 2) - (DATA_2D->pupilDistances[Global::lensSide] * 1000);
    /* //デバッグ///
    {
        int pDistR = DATA_2D->pupilDistances[Side::Right] * 1000;   //R側PD
        int pDistL = DATA_2D->pupilDistances[Side::Left] * 1000;    //L側PD
        int pDistT = DATA_2D->pupilDistances[Side::RightAndLeft] * 1000; //両眼PD
        qDebug() << "////////\nDBL:"  << dbl
                 << "\nHBOX:" << hvox
                 << "\npDistR:" << pDistR
                 << "\npDistL:" << pDistL
                 << "\npDistT:" << pDistT
                 << "\nPD:" << dpd
                 << "\nEP:" << dep
                 << " \n\\\\\\\\\\\\";
    }
    */
    ///枠芯・光芯対応 start /////
    //中心点移動のための符号変換 （LRによって中心点移動のX側の符号が違うので）
    if(Global::lensSide == Side::Right){
        dpd = -dpd;
        dep = -dep;
    }
    else{
        dpd = +dpd;
        dep = -dep;
    }
    //枠芯の場合
    if(Global::isFrameCenterMode == false){ //false=枠芯、true=光芯
        ; // targetR() のままなにもしない
    }
    //光芯の場合
    else{
        //元データの中心点移動はする
        toolPath::shiftCenterPoint(dpd, dep, targetR, targetR);
    }
    ///枠芯光芯 end ////////////

    //ツールパス計算する前に１回、移動平均しておく
    intLPF(TPATH_LEN, targetR, targetR, 8); //32->8
    //ツールパス計算用のデータ用意
    int* target_xx = new int[ORGN_LEN];
    int* target_yy = new int[ORGN_LEN];
    for ( int i = 0; i < TPATH_LEN; ++i) {
        double theta = 2.0 * PI * (double)(i) / (double)TPATH_LEN;
        target_xx[i] = (int)((double)targetR[i] * sin(theta));
        target_yy[i] = (int)((double)targetR[i] * cos(theta));
    }
    // ★★ツールパス計算★★ ☆ここから out_x から toolpath1_x が決定する☆
    if( !toolPath::calcToolPath(_toolRadius, targetR, target_xx, target_yy, out_x, out_z, saku_p)){
        qDebug() << "Gloove CalcToolPath() Error!";
        return false;
    }
    //ツールパス計算した後にも移動平均しておく
    intLPF(TPATH_LEN, out_x, out_x, 8);  //X方向  32->8

    //============================
    //=== ツールパスデータ作成 ==========
    //============================
    //Zデータを作る===
    int *zData = new int[TPATH_LEN];
    //削点をポイントとのズレにして平均化する ★Zデータのスタイラス補正用★
    int *sakuDiff = new int[TPATH_LEN]; //ズレ用バッファを用意
    for (int i = 0; i < TPATH_LEN; ++i) {
        int diff = saku_p[i] - i;
        //最後の数ポイントがひっくり返ったら
        if(abs(diff) > 500) diff = 999 + saku_p[i] - i;
        sakuDiff[i] = diff;
    }
    //削点の移動平均
    intLPF(TPATH_LEN, sakuDiff, sakuDiff, 16); //

#ifdef DEFAULT_BEVEL_POSITION  //デフォルト設定で算出されたZ位置を使う(これが正規)
    //コピーするだけで
    memcpy(zData, DATA_3D->bevelZ, sizeof(int) * TPATH_LEN);
    qDebug() << "On Gloove. DEFAULT_BEVEL_POSITION";
#else
    qDebug() << "On Gloove. NO DEFAULT_BEVEL_POSITION";
    int *allayFH;  //単位はum
    int *allayRH;  //単位はum
    //========厚みデータがある場合========
    if(Global::ThicknessTraceFlg) {
        qDebug() << "ThicknessTraceFlg is TRUE\n";
        //RLでバッファが違うので・・・
        if(Global::lensSide == Side::Right){
            allayFH = thickness_data_rf_height;     //1000ポイント、単位um
            allayRH = thickness_data_rr_height;
        } else if(Global::lensSide == Side::Left){
            allayFH = thickness_data_lf_height;
            allayRH = thickness_data_lr_height;
        } else {
            qDebug() << "CalcToolPathGloove() Error!! lensSide was Unkown";
            return false;
        }
        //実際の厚みの真ん中狙いをする場合
        //★★★ツールパスデータはマイナスを許さないのでマイナスがあれば押し上げる★★★
        int min = 0;
        //フロントの最小値を探る
        for (int i = 0; i < TPATH_LEN; i++) {
            if(allayFH[i] < min) min = allayFH[i];
        }
        //マイナスがあれば全体がマイナスにならないように押し上げる
        if(min < 0){
            for (int i = 0; i < TPATH_LEN; i++) {
                allayFH[i] = allayFH[i] - min;
                allayRH[i] = allayRH[i] - min;
            }
        }
        // //厚みデータの移動平均
        // intLPF(TPATH_LEN, allayFH, allayFH, 8);
        // intLPF(TPATH_LEN, allayRH, allayRH, 8);
        //前面と後ろ高さの中点をZデータにする ★とりあえずなので変更すること★
        for (int i = 0; i < TPATH_LEN; ++i) {
            int fh, rh;
            fh = allayFH[i];
            rh = allayRH[i];
            zData[i] = (fh + rh) / 2;   //真ん中狙で1/2
        }
    }
    //========厚みデータがない場合======== if(!Global::ThicknessTraceFlg)
    else {
        qDebug() << "On Gloove. Thickness data as 'Not Available'";
        //allayF,HallayRHをnewするのと同じ （これがないと例外発生する）
        if(Global::lensSide == Side::Right){
            allayFH = thickness_data_rf_height;     //1000ポイント、単位um
            allayRH = thickness_data_rr_height;
        } else if(Global::lensSide == Side::Left){
            allayFH = thickness_data_lf_height;
            allayRH = thickness_data_lr_height;
        } else {
            qDebug() << "CalcToolPathGloove() Error!! lensSide was Unkown";
            return false;
        }
        //----表示されているレイアウトで計算して前面と後面の中間にヤゲンを立てる
        for (int i = 0; i < TPATH_LEN; i++) {
            int fh, rh;
            //ターゲットの前面の高さ
            calcLensHeightS(_frontCurve, targetR[i], &fh);
            allayFH[i] = fh;
            //ターゲットの後面の高さ
            calcLensHeightS(_rearCurve, targetR[i], &rh);
            rh += _centerThickness;
            allayRH[i] = rh;
            zData[i] = (fh + rh) / 2;   //真ん中狙は1/2
        }
        //逆に zData を DATA_3D->bevelZ にコピーする
        memcpy(DATA_3D->bevelZ, zData, sizeof(int) * TPATH_LEN);
    }
#endif 
    //===ここから「溝太り防止アルゴリズム」======
    //砥石の切削軌跡をX,Y座標にする
    for (int i = 0; i < TPATH_LEN; i++) {
        double theta = 2.0 * PI * (double)(i) / (double)TPATH_LEN;
        int xx = (int)((targetR[i] + out_x[i] + (double)_toolRadius * cos(TOOL_ANGLE)) * sin(theta));
        int yy = (int)((targetR[i] + out_x[i] + (double)_toolRadius * cos(TOOL_ANGLE)) * cos(theta));
        toolX[i] = (double)xx / 1000.0; //um
        tooly[i] = (double)yy / 1000.0; //um
    }
    int *offsetZup = new int[TPATH_LEN]; //上側
    int *offsetZdn = new int[TPATH_LEN]; //下側
    //★溝太り防止Z補正アルゴリズム★
    toolPath::glooveAlgo(materialR, targetR, zData, toolX, tooly, saku_p, offsetZup, offsetZdn);
    //上側Z補正のマイナス最大値以上にならないように
    for (int i = 0; i < TPATH_LEN; i++) {
        const int min = -(gWidth - toolThickHalf * 2); // -(600-380)= -220
        if(offsetZup[i] < min) offsetZup[i] = min;
    }
    //下側Z補正のプラス最大値以上にならないように
    for (int i = 0; i < TPATH_LEN; i++) {
        const int max = +(gWidth - toolThickHalf * 2); // (600-380)= 220
        if(offsetZdn[i] > max) offsetZdn[i] = max;
    }
    // //溝太り防止Zの移動平均
    // intLPF(TPATH_LEN, offsetZup, offsetZup, 16); // 削除20261116
    // intLPF(TPATH_LEN, offsetZdn, offsetZdn, 16); // 削除20261116
    //===ここまで=====================

    int *ZdataUp = new int[TPATH_LEN]; //上側
    int *ZdataDn = new int[TPATH_LEN]; //下側
    //元のZにオフセットする
    for (int i = 0; i < TPATH_LEN; i++) {
#ifdef  WITHOUT_GLOOVE_ADJUST
        offsetZup[i] = offsetZdn[i] = 0;
#endif
        ZdataUp[i] = zData[i] + offsetZup[i] + gWidth - toolThickHalf; //+600-190=410
        ZdataDn[i] = zData[i] + offsetZdn[i] + toolThickHalf;
    }
    //★★★最後にすべてのケースでZのスタイラス補正★★★
    int *adjstZup = new int[TPATH_LEN];
    int *adjstZdn = new int[TPATH_LEN];
    memcpy(adjstZup, ZdataUp, sizeof(int) * TPATH_LEN);  //adjstZ に展開
    memcpy(adjstZdn, ZdataDn, sizeof(int) * TPATH_LEN);  //adjstZ に展開
    //削点のズレを砥石補正したZデータを作る
    for (int i = 0; i < TPATH_LEN; i++) {
        int ii = i + sakuDiff[i];
        if     (ii < 0)   ii = 999 + ii; //バグ (-) > (+)
        else if(ii > 999) ii = ii - 999;
        ZdataUp[i] = adjstZup[ii];
        ZdataDn[i] = adjstZdn[ii];
    }
    // //デバッグ表示するために 移動平均する前のデータを保存しておく
    // QVector<int> orgUP(ZdataUp, ZdataUp + TPATH_LEN);
    // QVector<int> orgDOWN(ZdataDn,  ZdataDn  + TPATH_LEN);

    //Zデータの最後の移動平均
    intLPF(TPATH_LEN, ZdataUp, ZdataUp, 16); //
    intLPF(TPATH_LEN, ZdataDn, ZdataDn, 16); //

    //===== 幅方向の列（Z の位置）=====
    //  列数 M = 溝幅 ÷ 砥石厚さ の切り上げ（最低2）。隣どうしが必ず重なる
    //  列0 = 下側（ZdataDn）、列M-1 = 上側（ZdataUp）は溝太り防止の補正つき
    //  真ん中の列は壁に当たらないので補正なし。下側と上側の中心の間を均等に分ける
    const int toolThick = toolThickHalf * 2;
    int laneM = (gWidth + toolThick - 1) / toolThick;
    if (laneM < 2) laneM = 2;
    std::vector<std::vector<int>> laneZ(laneM, std::vector<int>(TPATH_LEN, 0));
    memcpy(laneZ[0].data(), ZdataDn, sizeof(int) * TPATH_LEN);
    memcpy(laneZ[laneM - 1].data(), ZdataUp, sizeof(int) * TPATH_LEN);
    for (int m = 1; m < laneM - 1; ++m) {
        std::vector<int> base(TPATH_LEN);
        const int zc = toolThickHalf + (int)((double)(gWidth - toolThick) * m / (laneM - 1));
        for (int i = 0; i < TPATH_LEN; i++) base[i] = zData[i] + zc;
        //上下と同じスタイラス補正（削点のズレ）と移動平均
        for (int i = 0; i < TPATH_LEN; i++) {
            int ii = i + sakuDiff[i];
            if     (ii < 0)   ii = 999 + ii;
            else if(ii > 999) ii = ii - 999;
            laneZ[m][i] = base[ii];
        }
        intLPF(TPATH_LEN, laneZ[m].data(), laneZ[m].data(), 16);
    }
    qDebug() << "Groove width(um):" << gWidth << "lanes M:" << laneM;
    //Zデータ作成はここまで============

    //ファイルかきこみ-------------
    {
        QFile fileWt("ToolPathThickAndBevel_Gloove.csv");
        // ファイル書き込みモードで開く (既存の内容は消える)
        if (fileWt.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream out(&fileWt);
            out << "Vebel,orgZ1up,orgZ1down,ZUP,ZDOWN\n" ;
            for (int i = 0; i < TPATH_LEN; ++i) {
#ifdef DEFAULT_BEVEL_POSITION
                out <<  zData[i] << ','
                    << adjstZup[i] << ',' << adjstZdn[i] << ','
                //  << orgUP[i]    << ',' <<  orgDOWN[i] << ','
                    << ZdataUp[i]  << ',' << ZdataDn[i]  << "\n";
#else
                //要調整 out <<  allayFH[i] << ',' << allayRH[i] << ',' << ZdataUp[i] << ',' << ZdataDn[i] <<"\n";
#endif
            }
        }
        else{
            qDebug() << "\nCan not Open !!! [ToolPathThickAndBevelGloove.csv] \n";
        }
        fileWt.close();
    }

    //T(時間)のデータを作る
    int* tTmp = new int[TPATH_LEN];  //toolpath1_t[]
    int tBase = _finishCutTime; //システム設定値から (sm)
    for (int i = 0; i < TPATH_LEN; i++) {
        double tdif = (double)targetR[0] / (double)targetR[i];
        tTmp[i] = (int)((double)tBase * tdif);
    }
    //ツール画面の B-Axis Speed(rpm): 1周 = 60/rpm 秒（全部の周回に効く）
    {
        FinishToolParam gp;
        if (toolCutFinishParam(WheelGroove, Global::materialType, gp) && gp.rpm > 0) {
            long long sumUs = 0;
            for (int i = 0; i < TPATH_LEN; i++) sumUs += tTmp[i];
            if (sumUs > 0) {
                const double scale = (60.0e6 / gp.rpm) / (double)sumUs;
                for (int i = 0; i < TPATH_LEN; i++) tTmp[i] = (int)((double)tTmp[i] * scale);
                qDebug() << "Groove lap time:" << sumUs / 1000 << "ms ->" << 60000.0 / gp.rpm << "ms (" << gp.rpm << "rpm)";
            }
        }
    }
    int intoTime = 2000; //侵入時間 とりあえず 2.0s
    int cuttMargin = 500; //切込み開始のスタート位置（レンズに当たるまでの遊び距離）

    /// インデックスから1000個B,X,Z,Tをコピーする
    // テーブルの最初は切込み位置を設定
    toolpath1_b[0] = -1;  //意味ないけど
    toolpath1_x[0] = targetR[0] +  + out_x[0] + _toolRadius * cos(TOOL_ANGLE) + cuttMargin; //ターゲット半径 ＋ 砥石半径 + 1mm
    toolpath1_x[0] -= TOOL_PATH_ADJ;
 // toolpath1_z[0] = あとで
 // toolpath2_z[0] = あとで
    toolpath1_t[0] = intoTime; //★切削の最初の時間は切込み時間(ms)★
    //pathTableIndex = 1; //テーブルインデックス 最初は1
    // [1]-[1000]は切削データ
    for (int i = 0 ; i < TPATH_LEN; i++) {
        toolpath1_b[i + 1] = i;
        toolpath1_x[i + 1] = targetR[i] + out_x[i] + _toolRadius * cos(TOOL_ANGLE); //ターゲット半径 + 砥石半径
        toolpath1_x[i + 1] -= TOOL_PATH_ADJ;
        //溝の上側
        toolpath1_z[i + 1] = ZdataUp[i]; //zData[i] + gWidth - toolThickHalf; //+600-190=410
        //溝の下側（がヤゲンラインになるようにする）
        toolpath2_z[i + 1] = ZdataDn[i]; //zData[i] + toolThickHalf;          //+190  -> 上側と下側の振り量：600-380=220
        toolpath1_t[i + 1] = tTmp[i];
    }
    toolpath1_z[0] = toolpath1_z[1];  //最初のZup
    toolpath2_z[0] = toolpath2_z[1];  //最初のZdn

#if true
    //デバッグのためにファイルに書き込む(1)
    QFile fileW( "DebugToolPassGloove.csv");
    // ファイル書き込みモードで開く
    if (fileW.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&fileW);
        out << "targetR, target_xx, target_yy, out_x, outR, outX, outY, sakuP" << "\n";
        for (int i = 0; i < TPATH_LEN; ++i) {
            double	theta= 2.0 * PI * i / TPATH_LEN;
            //砥石を含む場合
            int outR = targetR[i] + out_x[i] + _toolRadius * cos(TOOL_ANGLE);
            // X,Yを計算
            int outX = (int)((double)(outR) * sin( theta ));
            int outY = (int)((double)(outR) * cos( theta ));
            // データをカンマで区切って書き込む
            out << QString::number(targetR[i]) << ","
                << QString::number(target_xx[i]) << ","
                << QString::number(target_yy[i]) << ","
                << QString::number(out_x[i]) << ","
                << QString::number(outR)     << ","
                << QString::number(outX)     << ","
                << QString::number(outY)     << ","
                << QString::number(saku_p[i]) //<< ","
                << "\n";
        }
        fileW.close();
    }
    else{
        qDebug() << "\nCan not Open File !!! [DebugToolPassGloove.csv]\n";
        return false;
    }
    //メカの変数に書き込まれたかを確認するためにファイルに書き込む(2)
    QFile fileW2("MechaArrayGloove.csv");
    // ファイル書き込みモードで開く
    if (fileW2.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&fileW2);
        out << "B,X,Zup,Zdn,ZupOff,ZdnOff,T,Front,Rear" << "\n";
        //frontZ/rearZ/offsetZ は TPATH_LEN(1000)個なので i % TPATH_LEN（i=1000 で範囲外を読むと、gcc -O2 がループの終わりを消して無限ループ→例外になる。ラズパイで発生 2026-12-10）
        for (int i = 0; i <= TPATH_LEN ; i++) {
            out << QString::number(toolpath1_b[i]) << ","
                << QString::number(toolpath1_x[i]) << ","
                << QString::number(toolpath1_z[i]) << ","
                << QString::number(toolpath2_z[i]) << ","
                << QString::number(offsetZup[i % TPATH_LEN])   << ","
                << QString::number(offsetZdn[i % TPATH_LEN])   << ","
                << QString::number(toolpath1_t[i]) << ","
                << DATA_3D->frontZ[i % TPATH_LEN] << ","
                << DATA_3D->rearZ[i % TPATH_LEN] << "\n";
        }
    }
    else{
        qDebug() << "\nCan not Open File [MechaArrayGloove.csv]\n";
        return false;
    }
    fileW2.close();
#endif
    //====ToolPathデータをグローバル変数に格納する=====
    //ツールパスデータをグローバル変数に格納しておく
    for(int i = 0; i < TPATH_LEN + 1; ++i){
        Global::ToolPathAryGr[i][0] = (uint16_t)toolpath1_x[i];
        Global::ToolPathAryGr[i][1] = (uint16_t)toolpath1_z[i];   //Zデータ 上側
        Global::ToolPathAryGr[i][3] = (uint16_t)toolpath2_z[i];   //Zデータ 下側
        if(i == 0){
            Global::ToolPathAryGr[i][2] = (uint16_t)toolpath1_t[i]; //アプローチ速度はそのまま(um)
        }
        else{
            Global::ToolPathAryGr[i][2] = (uint16_t)(toolpath1_t[i] / 10); //それ以外は精度を1/10
        }
    }
    //===== 1周ずつ送る: 深さK段 × 幅M列 の全周回を作る =====
    //  深さの段数 K = 溝深さ ÷ Feed の切り上げ（Feed 0 なら1段）。段ごとに 下 → 真ん中 → 上 を削って次の深さへ
    //  j段目の X = 最終の溝の X + (溝深さ − j段目の深さ)
    //  1周目: ToolPathAryFn（"RL"）。1行目は今まで通りの切込み位置・時間
    //  k周目: ToolPathAryRN[k-2]（"RN"）。1行目X = 前の周回の始点 → 周回間に X(深さの差) と Z(列の差) を寄せる、時間 1s
    {
        FinishToolParam gp;
        double feedMm = 0.0;
        if (toolCutFinishParam(WheelGroove, Global::materialType, gp)) feedMm = gp.feedMm;
        const int feedUm = (int)(feedMm * 1000.0);
        int depthK = (feedUm > 0 && gDepth > 0) ? (gDepth + feedUm - 1) / feedUm : 1;
        if (laneM * depthK > ROUGH_COUNT_MAX) {
            int k2 = ROUGH_COUNT_MAX / laneM;
            if (k2 < 1) k2 = 1;
            qDebug() << "!! Groove laps" << laneM * depthK << "> max" << ROUGH_COUNT_MAX
                     << "-> depth steps" << depthK << "->" << k2 << "(1段が Feed より深くなる)";
            depthK = k2;
        }
        if (laneM > ROUGH_COUNT_MAX) {
            qDebug() << "!! Groove lanes" << laneM << "> max" << ROUGH_COUNT_MAX << "Groove too wide";
            return false;
        }
        const int n = laneM * depthK;
        std::vector<int> lapXoff(n), lapLane(n);
        for (int j = 1, L = 0; j <= depthK; ++j) {
            //最後の段は必ず溝深さ。それ以外は Feed ずつ（Feed で割り切れないときは均等割り）
            const int depthJ = (j == depthK) ? gDepth : (int)((long long)gDepth * j / depthK);
            for (int m = 0; m < laneM; ++m, ++L) {
                lapXoff[L] = gDepth - depthJ;
                lapLane[L] = m;
            }
        }
        auto lapX = [&](int L, int i) { return toolpath1_x[i] + lapXoff[L]; };          //i = 1..1000
        auto lapZ = [&](int L, int i) { return laneZ[lapLane[L]][i - 1]; };            //i = 1..1000
        //1周目
        Global::ToolPathAryFn[0][0] = (uint16_t)(toolpath1_x[0] + lapXoff[0]);
        Global::ToolPathAryFn[0][1] = (uint16_t)lapZ(0, 1);
        Global::ToolPathAryFn[0][2] = (uint16_t)toolpath1_t[0];
        for (int i = 1; i < TPATH_LEN + 1; ++i) {
            Global::ToolPathAryFn[i][0] = (uint16_t)lapX(0, i);
            Global::ToolPathAryFn[i][1] = (uint16_t)lapZ(0, i);
            Global::ToolPathAryFn[i][2] = (uint16_t)(toolpath1_t[i] / 10);
        }
        //2周目以降
        Global::ToolPathAryRN.assign(n - 1, std::vector<uint16_t>((TPATH_LEN + 1) * 3, 0));
        for (int L = 1; L < n; ++L) {
            std::vector<uint16_t> &ary = Global::ToolPathAryRN[L - 1];
            ary[0] = (uint16_t)lapX(L - 1, 1);   //前の周回の始点X
            ary[1] = (uint16_t)lapZ(L, 1);
            ary[2] = (uint16_t)1000;             //周回間の寄せ時間(ms)
            for (int i = 1; i < TPATH_LEN + 1; ++i) {
                ary[i * 3 + 0] = (uint16_t)lapX(L, i);
                ary[i * 3 + 1] = (uint16_t)lapZ(L, i);
                ary[i * 3 + 2] = (uint16_t)(toolpath1_t[i] / 10);
            }
        }
        Global::ToolPathType = toolPathType::RoughMulti;   //1周ずつ送る方式
        Global::LapCount = n;
        Global::LapNoShape = true;
        Global::RoughPassSending = 1;
        Global::FinishPassCount = n;
        qDebug() << "Groove laps: lanes" << laneM << "x depth steps" << depthK << "=" << n
                 << "feed(um):" << feedUm << "depth(um):" << gDepth;
    }
    qDebug() << "Tool Path GLOOVE Calculation Done";
    delete[] targetR;
    delete[] materialR;
    delete[] target_xx;
    delete[] target_yy;
    delete[] zData;
    delete[] sakuDiff;
    delete[] offsetZup;
    delete[] offsetZdn;
    delete[] ZdataUp;
    delete[] ZdataDn;
    delete[] adjstZup;
    delete[] adjstZdn;
    delete[] tTmp;
    return true;
}


///
/// ★★★★データの16ビット化はまだななので注意★★★★
/// \brief
/// 資料はここ C:\Users\VAIO\Documents\0_作業フォルダ\Y_新案件\新加工機\_切削速度の検討\加工速度の検討(新)の新.xlsm
///         の「面取り」タブ
/// \return


///
/// \brief 面取りのツールパス計算
/// 資料はここ C:\Users\VAIO\Documents\0_作業フォルダ\Y_新案件\新加工機\_切削速度の検討\加工速度の検討(新)の新.xlsm の「面取り」タブ
/// wheelSelect:  WheelSafetyLower(Front面) or WheelSafetyUpper(Rear面)
/// \return
///
bool toolPath::CalcToolPathSafetyBevel()
{
    int wheelSelect = Global::WheelSelect;
    //設定値初期化
    if(!Initial()) return false;//これを実行すると下記が決まる
    // Global::WheelSelect 砥石番号(1-9)
    // _finishMargin       仕上しろ
    // _toolRadius         砥石半径
    // _materialSize       マテリアルサイズ
    // _centerThickness    中心厚み
    // _frontCurve         前カーブ
    // _rearCurve          後カーブ

    //ツールパスバッファクリア
    memset(safetyPath_b, 0, sizeof(int) * (TPATH_LEN + 1));
    memset(safetyPath_x, 0, sizeof(int) * (TPATH_LEN + 1));
    memset(safetyPath_z, 0, sizeof(int) * (TPATH_LEN + 1));
    memset(safetyPath_t, 0, sizeof(int) * (TPATH_LEN + 1));

    //面取りのサイズ
//  int jigThickness = 750; //ジグ先端の厚み/2 = 1.5mm/2 ☆ジグ厚みはメカが補正しているので使わない
    int chamferSize = 0; //面取りサイズ
    if(DATA_3D->frontSafetyBevelType == 1)
        chamferSize = (int)ReadValueData(SafetyB_SizeS); //面取り小(um)
    else //if(DATA_3D->frontSafetyBevelType == 2)
        chamferSize = (int)ReadValueData(SafetyB_SizeL); //面取り大(um)

//      int z_depth = 0;
    // //どっちの面取り////
//     if(wheelSelect == WheelSafetyLower){ //Front
//         //Front面取り
//         z_depth += chamferSize;
//     }
//     else if(wheelSelect == WheelSafetyUpper){ //Rear
//         //Rear面取り
//         z_depth -= chamferSize;
//     }
//     else{
//         qDebug() << "The choice of Wheel is wrong!";
//         return false;
//     }
    qDebug() << "chamferSize:" << chamferSize;

    //どっちのレンズ？
    Side lens_side = Global::lensSide;

    //描画データからターゲットのRを取り出す
    int* in_rr = new int[ORGN_LEN];   //削る前の形状
    int *targetR = new int[ORGN_LEN]; //砥石の先が削る形状

    //面取りだけしたいとき ★厚みデータとShapeデータがあるのが大前提★
    if(ReadValueData(SafetyFrontOnly) || ReadValueData(SafetyRearOnly)){
        for (int i = 0; i < ORGN_LEN; ++i) {
            in_rr[i] = ShapeDataFromMecha[i];
        }
        //面取りだけのときは位相変換しない
    }
    //通常はサイズ調整後データからGet
    else {
        QPair<QVector<double>, QVector<double>> modifiedPoints = DATA_2D->getModifiedPoints(lens_side);
        //通常は位相変換する
        DataReverse(modifiedPoints); //VCAからFUJI形式に変換
        //X,YからRを求める ここでRは10倍している
        Calc_R_From_XY(modifiedPoints, in_rr);
    }
    // //面取りだけのときは
    // if(ReadValueData(SafetyFrontOnly) || ReadValueData(SafetyRearOnly)){
    //     ; //位相変換しない
    // }
    // //通常は位相変換する
    // else{
    //     DataReverse(in_rr);  //"orgPolarCoords"はVCA配列なので 逆転&位相変換する
    // }

    //レイアウト情報をチェック 中心点移動////
    // DBL
    int dbl   = DATA_2D->DBL * 1000;
    //ΔDT
    int dep = (int)(DATA_2D->epHeights[lens_side] * 1000);
    //HBOX
    int hvox = DATA_2D->lensOrgArea[lens_side].width() * 10;
    //ΔPD
    int dpd = (hvox / 2) + (dbl / 2) - (DATA_2D->pupilDistances[lens_side] * 1000);

    ///枠芯・光芯対応 start /////
    //枠芯は対応していない    false=枠芯、true=光芯
    if(Global::isFrameCenterMode == false){
        qDebug() << "Not support Frame Center Mode";
        ; // in_rr() のままなにもしない
    }
    //光芯の場合
    else{
        //方向によって中心点移動のX側の符号が違うので・・・
        if(lens_side == Side::Right){
            toolPath::shiftCenterPoint(-dpd, -dep, in_rr, in_rr); // R
        }
        else{
            toolPath::shiftCenterPoint(+dpd, -dep, in_rr, in_rr); // L
        }
    }
  ///枠芯光芯 end ////////////

    //面取りサイズをオフセット関数でマイナス
    ShapeOffset(in_rr, targetR, -chamferSize);

    //ツールパス計算する前に１回、移動平均しておく
    intLPF(TPATH_LEN, targetR, targetR, 8); //32->16->8
    //ツールパス計算用のデータ用意
    int* target_xx = new int[ORGN_LEN];
    int* target_yy = new int[ORGN_LEN];
    for ( int i = 0; i < TPATH_LEN; ++i)  {
        double theta = 2.0 * PI * (double)(i) / (double)TPATH_LEN;
        target_xx[i] = (int)((double)targetR[i] * sin(theta));
        target_yy[i] = (int)((double)targetR[i] * cos(theta));
    }
    // ★★ツールパス計算★★ ☆ここで toolpath1_x が決定する☆
    if( !toolPath::calcToolPath(_toolRadius, targetR, target_xx, target_yy, out_x, out_z, saku_p)){
        qDebug() << "SafetyBevel CalcToolPath() Error!";
        return false;
    }
    //ツールパス計算した後にも移動平均しておく
    intLPF(TPATH_LEN, out_x, out_x, 8); //X方向 32->16->8

    //厚み測定の補正（切削する場所より内側の厚みを測定しているので補正）
    const int edgeWidth = 2500; //仕上げ前にShapeを測定した場合 仕上げ代(1mm)+マージン(1.5mm)
//  const int edgeWidth = 500;  //仕上げ後にShapeを測定した場合
    int *thiAdjust = new int[TPATH_LEN];
    double curve;
    if(wheelSelect == WheelSafetyLower){ //Front
        curve = _frontCurve;
    }
    else if(wheelSelect == WheelSafetyUpper){ //Rear
        curve = _rearCurve;
    }
    //全周で補正値を求める
    for (int i = 0; i < TPATH_LEN; ++i) {
        int h1, h2, dif;
        calcLensHeightS(curve, in_rr[i], &h1);
        calcLensHeightS(curve, in_rr[i] + edgeWidth, &h2);
        dif = h2 - h1;
        thiAdjust[i] = dif; //下に凸ならプラス（マイナスレンズ）、上に凸ならマイナス（プラスレンズ）
        if(i % 20 == 0) qDebug() << "thiAdjust:" << i << thiAdjust[i];
    }
    //============================
    //=== ツールパスデータ作成 ==========
    //============================
    //Zデータを作る
    int *zData = new int[TPATH_LEN];
    //削点をポイントとのズレにして平均化する ★Zデータのスタイラス補正用★
    int *sakuDiff = new int[TPATH_LEN]; //ズレ用バッファを用意
    for (int i = 0; i < TPATH_LEN; ++i) {
        int diff = saku_p[i] - i;
        //最後の数ポイントがひっくり返ったら
        if(abs(diff) > 500) diff = 999 + saku_p[i] - i;
        sakuDiff[i] = diff;
    }
    //削点の移動平均
    intLPF(TPATH_LEN, sakuDiff, sakuDiff, 8);  //32->16->8

    //========厚みデータ================
    int *allayFH = new int[TPATH_LEN];
    int *allayRH = new int[TPATH_LEN];
    //===厚みデータがある場合====
    if(Global::ThicknessTraceFlg) {
        int *allayFH1;  //単位はum これは開放しなくてOK
        int *allayRH1;  //単位はum これは開放しなくてOK
        qDebug() << "ThicknessTraceFlg is TRUE\n";
        //RLでバッファが違うので・・・
        if(Global::lensSide == Side::Right){
            allayFH1 = thickness_data_rf_height;     //1000ポイント、単位um
            allayRH1 = thickness_data_rr_height;
        } else if(Global::lensSide == Side::Left){
            allayFH1 = thickness_data_lf_height;
            allayRH1 = thickness_data_lr_height;
        } else {
            qDebug() << "CalcToolPath Safety Error!! lensSide was Unkown";
            return false;
        }
        //実際の厚みの真ん中狙いをする場合
        //★★★ツールパスデータはマイナスを許さないのでマイナスがあれば押し上げる★★★
        int min = 0;
        //フロントの最小値を探る
        for (int i = 0; i < TPATH_LEN; i++) {
            if(allayFH1[i] < min) min = allayFH1[i];
        }
        //マイナスがあれば全体がマイナスにならないように押し上げる
        if(min < 0){
            for (int i = 0; i < TPATH_LEN; i++) {
                allayFH1[i] = allayFH1[i] - min;
                allayRH1[i] = allayRH1[i] - min;
            }
        }
        //★厚みデータをそのままZデータにする★
        //どっちの面取り////
        if(wheelSelect == WheelSafetyLower){
            //Front面取り
            for (int i = 0; i < TPATH_LEN; ++i) {
                zData[i] = allayFH1[i];
            }
        }
        else { //if(wheelSelect == WheelSafetyUpper){
            //Rear面取り
            for (int i = 0; i < TPATH_LEN; ++i) {
                zData[i] = allayRH1[i];
            }
        }
        memcpy(allayFH, allayFH1, sizeof(int) * TPATH_LEN);
        memcpy(allayRH, allayRH1, sizeof(int) * TPATH_LEN);
    }
    //===厚みデータがない場合=== if(!Global::ThicknessTraceFlg)
    else {
        qDebug() << "Safety Bevel. Thickness data is 'Not Available'";
        int *allayFH2 = new int[TPATH_LEN];
        int *allayRH2 = new int[TPATH_LEN];
        //----表示されているレイアウトで計算して前面と後面の中間にヤゲンを立てる
        for (int i = 0; i < TPATH_LEN; i++) {
            //★とりあえず高さデータをそのままZデータにする★
            int fh, rh;
            //ターゲットの前面の高さ
            calcLensHeightS(_frontCurve, in_rr[i], &fh);
            allayFH2[i] = fh;
            //ターゲットの後面の高さ
            calcLensHeightS(_rearCurve, in_rr[i], &rh);
            rh += _centerThickness;
            allayRH2[i] = rh;
            //どっちの面取り?
            if(wheelSelect == WheelSafetyLower){
                //Front面取り
                zData[i] = allayFH2[i] + thiAdjust[i];
            }
            else { //wheelSelect == WheelSafetyUpper
                //Rear面取り
                zData[i] = allayRH2[i] + thiAdjust[i];;
            }
        }
        memcpy(allayFH, allayFH2, sizeof(int) * TPATH_LEN);
        memcpy(allayRH, allayRH2, sizeof(int) * TPATH_LEN);
        delete[] allayFH2;
        delete[] allayRH2;
    }

    //===ここから「溝太り防止アルゴリズム」======
//  int *targetR = new int[TPATH_LEN]; //ターゲット（砥石が侵入する深さ?）
    //砥石の切削軌跡をX,Y座標にする
    for (int i = 0; i < TPATH_LEN; i++) {
        double theta = 2.0 * PI * (double)(i) / (double)TPATH_LEN;
        int xx = (int)((in_rr[i] + out_x[i] + (double)_toolRadius * cos(TOOL_ANGLE)) * sin(theta));
        int yy = (int)((in_rr[i] + out_x[i] + (double)_toolRadius * cos(TOOL_ANGLE)) * cos(theta));
        toolX[i] = (double)xx / 1000.0; //um
        tooly[i] = (double)yy / 1000.0; //um
        //targetR[i] = in_rr[i] - 2000; //とりあえず2mm
    }
    int *offsetZup = new int[TPATH_LEN]; //上側 ☆こっちは使わない☆
    int *offsetZdn = new int[TPATH_LEN]; //下側 裏面取り用
    //★溝太り防止Z補正アルゴリズム★
    toolPath::glooveAlgo(in_rr, targetR, zData, toolX, tooly, saku_p, offsetZup, offsetZdn);

    //裏面取り用Z補正は面取りサイズの半分以上にならないようにする
    int adj_max = chamferSize / 2;
    for (int i = 0; i < TPATH_LEN; i++) {
        if(offsetZdn[i] > adj_max) offsetZdn[i] = adj_max;
    }
    //補正Zの移動平均
    intLPF(TPATH_LEN, offsetZdn, offsetZdn, 8); //16->8
    int *newZ = new int[TPATH_LEN]; //補正後のZ= newZ
    for (int i = 0; i < TPATH_LEN; i++) {
#ifdef  WITHOUT_GLOOVE_ADJUST
        offsetZdn[i] = 0;
#endif
        newZ[i] = zData[i] + offsetZdn[i];
    }
    //===ここまで=====================

    //★★★最後にZのスタイラス補正★★★
    //Zデータの移動平均
    int *adjstZ = new int[TPATH_LEN];
    memcpy(adjstZ, newZ, sizeof(int) * TPATH_LEN);  //adjstZ に展開
    //削点のズレを砥石補正したZデータを作る
    for (int i = 0; i < TPATH_LEN; i++) {
        int ii = i + sakuDiff[i];
        if     (ii < 0)   ii = 999 + ii; //バグ (-) > (+)
        else if(ii > 999) ii = ii - 999;
        newZ[i] = adjstZ[ii];
    }
    //Zデータの最後の移動平均
    intLPF(TPATH_LEN, newZ, newZ, 8); //16->8
    //Zデータ作成はここまで============

    //ファイルかきこみ-------------
    {
        QString fname;
        //どっちの面取り?
        if(wheelSelect == WheelSafetyLower){ //Front面取り
            fname = "ToolPathThickAndBevel_SafetyFront.csv";
        }
        else { //wheelSelect == WheelSafetyUpper Rear面取り
            fname = "ToolPathThickAndBevel_SafetyRear.csv";
        }
        QFile fileWt(fname);
        // ファイル書き込みモードで開く (既存の内容は消える)
        if (fileWt.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream out(&fileWt);
            out << "RR,FRONT,REAR,Bevel\n" ;
            for (int i = 0; i < TPATH_LEN; ++i) {
                out << targetR[i] << ',' << allayFH[i] << ',' << allayRH[i] << ',' << newZ[i] << "\n";
            }
        }
        else{
            qDebug() << "Can not Open File" << fname;
        }
        fileWt.close();
    }

    //T(時間)のデータを作る
    int* tTmp = new int[TPATH_LEN];  //toolpath1_t[]
    int tBase = _finishCutTime; //システム設定値から (sm)
    for (int i = 0; i < TPATH_LEN; i++) {
        double tdif = (double)targetR[0] / (double)targetR[i];
        tTmp[i] = (int)((double)tBase * tdif);
    }
    //ツール画面の B-Axis Speed(rpm): 1周 = 60/rpm 秒（Feed は面取りの周回分けが未対応なので今は使わない）
    {
        FinishToolParam sp;
        if (toolCutFinishParam(Global::WheelSelect, Global::materialType, sp) && sp.rpm > 0) {
            long long sumUs = 0;
            for (int i = 0; i < TPATH_LEN; i++) sumUs += tTmp[i];
            if (sumUs > 0) {
                const double scale = (60.0e6 / sp.rpm) / (double)sumUs;
                for (int i = 0; i < TPATH_LEN; i++) tTmp[i] = (int)((double)tTmp[i] * scale);
                qDebug() << "Safety lap time:" << sumUs / 1000 << "ms ->" << 60000.0 / sp.rpm << "ms (" << sp.rpm << "rpm)";
            }
        }
    }
    int intoTime = 2000; //侵入時間 とりあえず 2.0s
    int cuttMargin = 500; //切込み開始のスタート位置（レンズに当たるまでの遊び距離）

    /// ツールパス配列[1～1000] までB,X,Z,Tをコピーする
    //テーブルの最初は切込み位置を設定
    safetyPath_b[0] = -1;  //意味ないけど
    safetyPath_x[0] = targetR[0] + out_x[0] + _toolRadius * cos(TOOL_ANGLE)+ cuttMargin;   //切削開始位置のX＋３mm
    safetyPath_x[0] -= TOOL_PATH_ADJ;
    safetyPath_z[0] = newZ[0];      //切削開始位置のZ
    safetyPath_t[0] = intoTime; //★切削の最初の時間は切込み時間(ms)★
    // [1]-[1000]は切削データ
    for (int i = 0 ; i < TPATH_LEN; ++i) {
        safetyPath_b[i + 1] = i;
        safetyPath_x[i + 1] = targetR[i] + out_x[i] + _toolRadius * cos(TOOL_ANGLE); //砥石を含む
        safetyPath_x[i + 1] -= TOOL_PATH_ADJ;
        safetyPath_z[i + 1] = newZ[i];
        safetyPath_t[i + 1] = tTmp[i];
    }

    ////以下はデバッグ用のファイル書き込み/////
    {
        //デバッグのためにファイルに書き込む(1)
        QString fname1,fname2;
        //どっちの面取り?
        if(wheelSelect == WheelSafetyLower){ //Front面取り
            fname1 = "DebugToolPassSafetyFront.csv";
            fname2 = "MechaArraySafetyFront.csv";
        }
        else { //wheelSelect == WheelSafetyUpper Rear面取り
            fname1 = "DebugToolPassSafetyRear.csv";
            fname2 = "MechaArraySafetyRear.csv";
        }
        QFile fileW(fname1);
        // ファイル書き込みモードで開く
        if (fileW.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream out(&fileW);
            out << "targetR, target_xx, target_yy, out_x, outR, outX, outY" << "\n";
            for (int i = 0; i < TPATH_LEN; ++i) {
                double	theta= 2.0 * PI * i / TPATH_LEN;
                //砥石を含む場合
                int outR = targetR[i] + out_x[i] + _toolRadius * cos(TOOL_ANGLE);
                // X,Yを計算
                int outX = (int)((double)(outR) * sin( theta ));
                int outY = (int)((double)(outR) * cos( theta ));
                // データをカンマで区切って書き込む
                out << QString::number(targetR[i]) << ","
                    << QString::number(target_xx[i]) << ","
                    << QString::number(target_yy[i]) << ","
                    << QString::number(out_x[i]) << ","
                    << QString::number(outR)     << ","
                    << QString::number(outX)     << ","
                    << QString::number(outY)     << "\n";
            }
            fileW.close();
        }
        else{
            qDebug() << "Can not Open File" << fname1;
            return false;
        }
        //メカの変数に書き込まれたかを確認するためにファイルに書き込む(2)
        QFile fileW2(fname2);
        // ファイル書き込みモードで開く
        if (fileW2.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream out(&fileW2);
            out << "B,X,Z,T,Front,Rear" << "\n";
            //frontZ/rearZ/offsetZ は TPATH_LEN(1000)個なので i % TPATH_LEN（i=1000 で範囲外を読むと、gcc -O2 がループの終わりを消して無限ループ→例外になる。ラズパイで発生 2026-12-10）
            for (int i = 0; i <= TPATH_LEN ; i++)
                out << QString::number(safetyPath_b[i])  << ","
                    << QString::number(safetyPath_x[i]) << ","
                    << QString::number(safetyPath_z[i]) << ","
                    << QString::number(safetyPath_t[i]) << ","
                    << DATA_3D->frontZ[i % TPATH_LEN] << ","
                    << DATA_3D->rearZ[i % TPATH_LEN] << "\n";
        }
        else{
            qDebug() << "Can not Open File" << fname2;
            return false;
        }
        fileW2.close();
    }
    //====ToolPathデータをグローバル変数に格納する=====
    //ツールパスデータをグローバル変数に格納しておく
    for(int i = 0; i < TPATH_LEN + 1; ++i){
        Global::ToolPathAryFn[i][0] = (uint16_t)safetyPath_x[i];
        Global::ToolPathAryFn[i][1] = (uint16_t)safetyPath_z[i];
        if(i == 0)
            Global::ToolPathAryFn[i][2] = (uint16_t)safetyPath_t[i];        //アプローチ速度はそのまま(um)
        else
            Global::ToolPathAryFn[i][2] = (uint16_t)(safetyPath_t[i] / 10); //それ以外は精度を1/10
    }
    qDebug() << "Tool Path SAFETY Calculation Done";
    //面取りも1周ずつ送る方式で送る（1周だけ: TPATH,RL,砥石,1,(X,Z,T)。データは今の F1 と同じ並び）
    Global::ToolPathAryRN.clear();
    Global::ToolPathType = toolPathType::RoughMulti;
    Global::LapCount = 1;
    Global::LapNoShape = true;
    Global::RoughPassSending = 1;
    delete[] in_rr;
    delete[] target_xx;
    delete[] target_yy;
    delete[] thiAdjust;
    delete[] zData;
    delete[] sakuDiff;
    delete[] targetR;
    delete[] offsetZup;
    delete[] offsetZdn;
    delete[] newZ;
    delete[] adjstZ;
    delete[] tTmp;
    delete[] allayFH;
    delete[] allayRH;
    return true;
}

//コネクトで実行するためのスタブ
void toolPath::CalcToolPathSafetyBevelFront()
{
    Global::WheelSelect = WheelSafetyLower; //(Front面)
    CalcToolPathSafetyBevel();
}

//コネクトで実行するためのスタブ
void toolPath::CalcToolPathSafetyBevelRear()
{
    Global::WheelSelect = WheelSafetyUpper; //(Rear面)
    CalcToolPathSafetyBevel();
}
