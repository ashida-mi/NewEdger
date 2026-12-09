#ifndef UTOOLPATH_H
#define UTOOLPATH_H

#include <QMainWindow>
#include <QObject>
#include <QWidget>
#include <vector>
//#include "../mecha/cmif.h"
#define TPATH_LEN 1000
//#define WITH_MOMENT //モーメントを考慮する／しない

//テスト用の定義
   #define DEFAULT_BEVEL_POSITION    //デフォルト設定されたヤゲン位置を使う場合は有効にする(onが正規)
// #define GLOOVE_ONLY               //溝だけで終わる
// #define ROUGH_ONLY                //粗削りだけで終わる
// #define CALC_TPATH_BUTTO_GENERAL  //ツールパスボタンを押したとき一般ツールパス計算する
// #define CALC_TPATH_BUTTO_GLOOVE   //ツールパスボタンを押したとき溝ツールパス計算する
// #define CALC_TPATH_BUTTO_FAFETY_F //ツールパスボタンを押したときFront面取りツールパスを計算する
// #define CALC_TPATH_BUTTO_FAFETY_R //ツールパスボタンを押したときRear 面取りツールパスを計算する
// #define WITHOUT_GLOOVE_ADJUST   //溝太り、面取り太り対策なしの時有効にする
// マテリアル測定しないとき有効にする     ★パラメータ EnableMTrace
// 厚み測定しないで計算した厚みを使うとき ★パラメータ EnableTTrace
// #define SAFETY_F_ONLY  面取りLower(Front)だけ ★パラメータにした SafetyFrontOnly
// #define SAFETY_R_ONLY  面取りUpper(Rear)だけ  ★パラメータにした SafetyRearOnly
class toolPath : public QObject
{
    Q_OBJECT

    //切削負荷条件///////
    int _toolRadius = 0;            //砥石半径(um)  パラメータを読み出すこと
    double _materialSize = 75.0;	//マテリアルサイズ(mm)
    double STONE_ANGLE = 18.0;		//傘型砥石の角度(18)
    double _frontCurve = 2.0f;		//レンズ前面カーブ
    double _rearCurve = 4.0f;		//レンズ後面カーブ
    int _centerThickness = 1500;	//レンズ中心部の厚み(um)
    int _finishMargin = 1000;       //仕上しろ(um)
    int _setRoughCutCount;          //粗削り回数 AUTO=0, 1回=1, 2回=2

    typedef struct {
        double x, y, r;
    } Circle;


public: //他クラスから呼ばれる
    toolPath();
    void InitSinCosTable(); // SIN,COSテーブル初期化関数
    static float mySin(int); //static 関数の宣言
    static float myCos(int); //static 関数の宣言
    static void testest();
    static void _CalcCurve(int xdata_cc[],int ydata_cc[],int zdata_cc[],int *xg,int *yg,int *zg,int *r);

    bool CalcToolPathGeneral(); //一般ツールパス計算
    bool CalcToolPathSafetyBevel(); //面取りツールパス計算

    static void intLPF(int len, int dst[], int src[], int with);

    bool CheckMaterialSize(bool);  //マテリアルサイズをチェック
    static const int PrcsCaseByCondition[][4];
    static const int WheelOrderByCase[][6];
    static void DataReverse(QPair<QVector<double>, QVector<double>> &points );
    static void DataReverse(int *array );
    static void Calc_R_From_XY(QPair<QVector<double>, QVector<double>> &points, int *outR);

public slots:   //他クラスからconnect で呼ばれるためにはslotsにする
    bool CalcToolPathAndCutAmount(bool); //粗削りツールパス＆負荷計算
    bool CalcToolPathGloove();  //溝用ツールパス計算
    void CalcToolPathSafetyBevelFront(); //面取りツールパス計算Frontを実行するスタブ
    void CalcToolPathSafetyBevelRear(); //面取りツールパス計算Rearを実行するスタブ

private:
    static void _minverse4_4(double a[][4],double inv_a[][4]);

    //粗削りツールパス
     int toolpath1_b[1000 + 1];
     int toolpath1_x[1000 + 1];
     int toolpath1_z[1000 + 1]; //zTmp[]を参照
     int toolpath1_t[1000 + 1]; //単位は1us
     int toolpath2_b[1000 + 1];
     int toolpath2_x[1000 + 1];
     int toolpath2_z[1000 + 1];
     int toolpath2_t[1000 + 1]; //単位は1us
     int toolpath3_b[1000 + 1];
     int toolpath3_x[1000 + 1];
     int toolpath3_z[1000 + 1];
     int toolpath3_t[1000 + 1]; //単位は1us
     //面取りツールパス
     int safetyPath_b[1000 + 1]; //面取りB
     int safetyPath_x[1000 + 1]; //面取りX
     int safetyPath_z[1000 + 1]; //面取りZ
     int safetyPath_t[1000 + 1]; //面取りT

//    int in_rr[TPATH_LEN];
//    int in_xx[TPATH_LEN];
//    int in_yy[TPATH_LEN];
//    int in_rrTmp[TPATH_LEN]; //いったんここに保存
    int out_x[TPATH_LEN];
    int saku_p[TPATH_LEN];
    int out_z[TPATH_LEN];
    int material_r[TPATH_LEN];
//  int material_rTmp[TPATH_LEN];
    double toolX[TPATH_LEN];
    double tooly[TPATH_LEN];
    double vm_out[TPATH_LEN];

    /// 処理：ツールパスを計算作成
    /// in : toolr  砥石の半径(um)
    /// in : inR[]  ターゲットの半径(um)
    /// in : inX[]  ターゲットのX座標(um)
    /// in : inY[]  ターゲットのY座標(um)
    ///	out: outX[] X補正値（＋レンズ中心からの距離＋砥石半径＝レンズ中心から砥石中心までの距離）
    /// out: outZ[] Z値（一番低い値を0とした時の各ポイントのZ値）
    /// out: sakuP[]削点のポイント
    int calcToolPath(int toolr, int inR[], int inX[], int inY[], int outX[], int outZ[], int outP[] );

    /// 処理：加工体積を求める
    /// in : material_r 素材の形状[1000] 中心からの距離
    /// in : target_r   目標の形状[1000] 中心からの距離
    /// in : toolX      ツール中心のX座標
    /// in : toolY      ツール中心のY座標
    /// in : sakuP      ポイントP2 切削ポイント（ターゲットと刃物が接触している点
    /// in : ss         だんだん切込みするとき:true
    /// out: vm_out 単位角度あたりの切削体積（モーメント重み付き）
    ///
    void calcCutAmount(int material_r[], int target_r[], double toolX[], double toolY[], int sakuP[],double vm_out[], bool ss);
//  void calcCutAmount(int material_r[], int target_r[], double toolX[], double toolY[], int sakuP[],double vm_out[]);

    void glooveAlgo(int material_r[], int target_r[], int target_z[], double toolX[], double toolY[], int sakuP[], int offsetZup[],int offsetZdn[]);

    //中心点移動
    void shiftCenterPoint(int xsft, int ysft, int *inR, int *outR);

    // C言語 円と円の交点
    int getIntersection(Circle c1, Circle c2, double* x1, double* y1, double* x2, double* y2);
    //データ等の初期化
    bool Initial();

    //砥石名
    QList<QString> stoneName {
        "",
        "Plastic Roughing",
        "Glass Roughing",
        "Finish:V bevel",
        "Finish:Flat",
        "Polish:V bevel",
        "Polish:Flat",
        "Groove",
        "Safety:Lower(Front)",
        "Safety:Upper(Rear)",
    };
};

#endif // UTOOLPATH_H
