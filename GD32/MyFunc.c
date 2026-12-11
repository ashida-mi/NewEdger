#include "board.h"
#include "MyFunc.h"
#include "mecha.h"
#include <math.h>

///====タイマー仕様状況=====
///タイマーは0～13まである
//TIMER0	基本割込み
//TIMER1	ENC_R
//TIMER2	ENC_L
//TIMER3	スピンドル回転計測
//TIMER4	JOGダイヤル ※使わないらしい
//TIMER5	未使用
//TIMER6	Xモータ割込み
//TIMER7	チャックPWM ※実際はフルで使っているので不要
//TIMER8	未使用
//TIMER9	未使用
//TIMER10	Zモータ割込み
//TIMER11	Bモータ割込み
//TIMER12	照明LEDのPWM
//TIMER13	未使用

volatile int common_timer;
volatile int common_timer6;
volatile int common_timer10;
volatile int common_timer11;


/// TIMER0（基本割込み）の割り込み周期を設定する
void timer0_SetValue(uint32_t period)
{
	TIM0->ARR = period;
}

/// TIMER6（Xモータ割込み）の割り込み周期を設定する
void timer6_SetValue(uint32_t period)
{
	TIM6->ARR = period;
}

/// TIMER10（Zモータ割込み）の割り込み周期を設定する
void timer10_SetValue(uint32_t period)
{
	TIM10->ARR = period;
}

/// TIMER11（Bモータ割込み）の割り込み周期を設定する
void timer11_SetValue(uint32_t period)
{
	TIM11->ARR = period;
}


/// TIMER0（基本割込み）の値を読み出す
uint32_t timer0_RradValue()
{
	return TIM0->ARR;
}

/// TIMER6（Xモータ割込み）の値を読み出す
uint32_t timer6_RradValue()
{
	return TIM6->ARR;
}

/// TIMER10（Zモータ割込み）の値を読み出す
uint32_t timer10_RradValue()
{
	return TIM10->ARR;
}

/// TIMER11（Bモータ割込み）の値を読み出す
uint32_t timer11_RradValue()
{
	return TIM11->ARR;
}

/// <summary>
/// タイマー関係初期化
/// </summary>
/// <param name=""></param>
void TimerInitial(void)
{
	timer_parameter_struct timer_initpara;

	uint32_t prescaler = (SystemCoreClock / 1000000) - 1;
	fprintf(stdout, "prescaler:%d\n", prescaler);

	//TIMER0初期化
	rcu_periph_clock_enable(RCU_TIMER0);
	timer_initpara.prescaler = prescaler; //168MHzを168Hzまで落とす	
	timer_initpara.alignedmode = TIMER_COUNTER_EDGE;
	timer_initpara.counterdirection = TIMER_COUNTER_UP;
	timer_initpara.period = 999;	//さらに1/1000に分周する
	timer_initpara.clockdivision = TIMER_CKDIV_DIV1;
	timer_initpara.repetitioncounter = 0;
	timer_init(TIMER0, &timer_initpara);
	//タイマー周期を設定 ★これを先にしておく★
	timer0_interval = 168;	//1Hzタイマー
	/* 自動再ロードプリロードを有効*/
	TIM0->CR1 |= TIM_CR1_ARPE;
	/* enable IRQ */
	nvic_irq_enable(TIMER0_UP_TIMER9_IRQn, 2, 0);
	timer_interrupt_enable(TIMER0, TIMER_INT_UP);
	/* turn on timer */
	timer_enable(TIMER0);

	//TIMER6(Xモーター)初期化
	rcu_periph_clock_enable(RCU_TIMER6);
	timer_initpara.prescaler = prescaler; //168MHzを168Hzまで落とす
	timer_initpara.alignedmode = TIMER_COUNTER_EDGE;
	timer_initpara.counterdirection = TIMER_COUNTER_UP;
	timer_initpara.period = 1000 - 1;
	timer_initpara.clockdivision = TIMER_CKDIV_DIV1;
	timer_initpara.repetitioncounter = 0;
	timer_init(TIMER6, &timer_initpara);
	//タイマー周期を設定 ★これを先にしておく★
	timer6_interval = 168;	//16 / 16 = 1Hzタイマー
	/* 自動再ロードプリロードを有効*/
	TIM6->CR1 |= TIM_CR1_ARPE;
	/* enable IRQ */
	nvic_irq_enable(TIMER6_IRQn, 2, 0);
	timer_interrupt_enable(TIMER6, TIMER_INT_UP);
	/* turn on timer */
	timer_enable(TIMER6);

	//TIMER10(Zモーター)初期化
	rcu_periph_clock_enable(RCU_TIMER10);
	timer_initpara.prescaler = prescaler; //168MHzを168Hzまで落とす
	timer_initpara.alignedmode = TIMER_COUNTER_EDGE;
	timer_initpara.counterdirection = TIMER_COUNTER_UP;
	timer_initpara.period = 1000 - 1;
	timer_initpara.clockdivision = TIMER_CKDIV_DIV1;
	timer_initpara.repetitioncounter = 0;
	timer_init(TIMER10, &timer_initpara);
	//タイマー周期を設定 ★これを先にしておく★
	timer10_interval = 168;	//16 / 16 = 1Hzタイマー
	/* 自動再ロードプリロードを有効*/
	TIM10->CR1 |= TIM_CR1_ARPE;
	/* enable IRQ */
	nvic_irq_enable(TIMER0_TRG_CMT_TIMER10_IRQn, 2, 0);
	timer_interrupt_enable(TIMER10, TIMER_INT_UP);
	/* turn on timer */
	timer_enable(TIMER10);

	//TIMER11(Bモーター)初期化
	rcu_periph_clock_enable(RCU_TIMER11);
	timer_initpara.prescaler = prescaler; //168MHzを168Hzまで落とす
	timer_initpara.alignedmode = TIMER_COUNTER_EDGE;
	timer_initpara.counterdirection = TIMER_COUNTER_UP;
	timer_initpara.period = 1000 - 1;
	timer_initpara.clockdivision = TIMER_CKDIV_DIV1;
	timer_initpara.repetitioncounter = 0;
	timer_init(TIMER11, &timer_initpara);
	//タイマー周期を設定 ★これを先にしておく★
	timer11_interval = 168;	//16 / 16 = 1Hzタイマー
	/* 自動再ロードプリロードを有効*/
	TIM11->CR1 |= TIM_CR1_ARPE;
	/* enable IRQ */
	nvic_irq_enable(TIMER7_BRK_TIMER11_IRQn, 2, 0);
	timer_interrupt_enable(TIMER11, TIMER_INT_UP);
	/* turn on timer */
	timer_enable(TIMER11);

}

//
//	common initialize
//
void common_initial(void)
{
	common_timer = 0;
	common_timer6 = 0;
	common_timer10 = 0;
	common_timer11 = 0;
}


/// <summary>
/// TIMER0 基本メカ割り込み
/// </summary>
void TIMER0_UP_TIMER9_IRQHandler(void)
{
	if (timer_interrupt_flag_get(TIMER0, TIMER_INT_FLAG_UP) != RESET)
	{
		timer_interrupt_flag_clear(TIMER0, TIMER_INT_FLAG_UP);

		//タイマー更新
		common_timer += timer0_RradValue();
		timer0_SetValue(timer0_interval);

		mecha_time0();
	}
}

/// <summary>
/// TIMER6 Xモータ割込み
/// </summary>
void TIMER6_IRQHandler(void)
{
	if (timer_interrupt_flag_get(TIMER6, TIMER_INT_FLAG_UP) != RESET)
	{
		timer_interrupt_flag_clear(TIMER6, TIMER_INT_FLAG_UP);
		mecha_time6();
		//テスト
		common_timer6 += timer6_RradValue();
		timer6_SetValue(timer6_interval);
	}
}

/// <summary>
/// TIMER10 Zモータ割り込み
/// </summary>
void TIMER0_TRG_CMT_TIMER10_IRQHandler(void)
{
	if (timer_interrupt_flag_get(TIMER10, TIMER_INT_FLAG_UP) != RESET)
	{
		timer_interrupt_flag_clear(TIMER10, TIMER_INT_FLAG_UP);
		mecha_time10();
		//テスト
		common_timer10 += timer10_RradValue();
		timer10_SetValue(timer10_interval);
	}
}

/// <summary>
/// TIMER11 Bモータ割り込み
/// </summary>
void TIMER7_BRK_TIMER11_IRQHandler(void)
{
	if (timer_interrupt_flag_get(TIMER11, TIMER_INT_FLAG_UP) != RESET)
	{
		timer_interrupt_flag_clear(TIMER11, TIMER_INT_FLAG_UP);
		mecha_time11();
		//テスト
		common_timer11 += timer11_RradValue();
		timer11_SetValue(timer11_interval);
	}
}

//////以下、2次関数フィッティングの実装例////////////////////
//#define N 6 // データ点の数

bool QuadraticFitting(double *xTable, double* yTable, int N, double *xx, double *yy)
{
	// サンプルデータ（頂点が (2.0, 5.0) 付近になるような粗いデータ）
	//double xTable[N] = { 0.5, 1.2, 1.8, 2.5, 3.1, 3.8 };
	//double yTable[N] = { 2.8, 4.3, 4.9, 4.8, 3.9, 1.7 };

	// 最小二乗法の行列（正規方程式）の初期化
	// 3元1次連立方程式 [A][c] = [B] を解くための拡張行列 mat[3][4]
	double mat[3][4] = { 0 };

	// 行列の要素を計算するための総和（Σ）の計算
	for (int i = 0; i < N; i++) {
		double x1 = xTable[i];
		double x2 = x1 * x1;
		double x3 = x2 * x1;
		double x4 = x3 * x1;

		mat[0][0] += x4;
		mat[0][1] += x3;
		mat[0][2] += x2;
		mat[0][3] += x2 * yTable[i];

		mat[1][0] += x3;
		mat[1][1] += x2;
		mat[1][2] += x1;
		mat[1][3] += x1 * yTable[i];

		mat[2][0] += x2;
		mat[2][1] += x1;
		mat[2][2] += 1.0;
		mat[2][3] += yTable[i];
	}

	// ガウスの消去法（掃き出し法）による連立方程式の求解
	int n = 3;
	for (int i = 0; i < n; i++) {
		// ピボット選択（簡易版：ゼロ除算を避けるため絶対値が大きい行を探す）
		int max_row = i;
		for (int j = i + 1; j < n; j++) {
			if (fabs(mat[j][i]) > fabs(mat[max_row][i])) {
				max_row = j;
			}
		}
		// 行の入れ替え
		if (max_row != i) {
			for (int j = 0; j <= n; j++) {
				double temp = mat[i][j];
				mat[i][j] = mat[max_row][j];
				mat[max_row][j] = temp;
			}
		}

		// 主成分を1にする
		double pivot = mat[i][i];
		if (fabs(pivot) < 1e-9) {
			fprintf(stdout,"Error 2\n");
			return false;
		}
		for (int j = i; j <= n; j++) {
			mat[i][j] /= pivot;
		}

		// 他の行の要素を0にする
		for (int j = 0; j < n; j++) {
			if (i != j) {
				double factor = mat[j][i];
				for (int k = i; k <= n; k++) {
					mat[j][k] -= factor * mat[i][k];
				}
			}
		}
	}

	// 係数の抽出 (yTable = ax^2 + bx + c)
	double a = mat[0][3];
	double b = mat[1][3];
	double c = mat[2][3];

	fprintf(stdout,"Fitting equation:\n");
	fprintf(stdout,"yTable = (%f)xTable^2 + (%0.2f)xTable + (%0.2f)\n\n", a, b, c);

	// 頂点の計算
	if (fabs(a) < 1e-9) {
		fprintf(stdout,"Error 1\n");
		return 1;
	}

	double vertex_x = -b / (2.0 * a);
	double vertex_y = c - (b * b) / (4.0 * a);

	//デバッグ表示
	fprintf(stdout,"---Inferred vertex---\n");
	fprintf(stdout,"top X: %0.2f\n", vertex_x);
	fprintf(stdout,"top Y: %0.2f\n", vertex_y);
	if (a < 0)  fprintf(stdout, "Maximum top\n");
	else     	fprintf(stdout, "Minimum top\n");

	*xx = vertex_x;
	*yy = vertex_y;
	return true;
}

//===== 溝砥石の自動キャリブレーション用 2026-12-11 =====
//z[], x[] は Z の小さい順。x が GRV_MISS は「当たらない」（砥石が無い所）
//山 = X が一番小さい所。山の上の平らな所 = 最小X + 0.15mm 以内が続く範囲

//最小Xの点と、山の上の平らな所の両端の番号を求める
static int grvFlatRun(const double* x, int n, int* a, int* b, double* xmin)
{
	int kmin = -1;
	double m = GRV_MISS;
	for (int i = 0; i < n; ++i) {
		if (x[i] < m) { m = x[i]; kmin = i; }
	}
	if (kmin < 0) return -1;
	*a = kmin; *b = kmin;
	while (*a > 0 && x[*a - 1] <= m + 0.15) --(*a);
	while (*b < n - 1 && x[*b + 1] <= m + 0.15) ++(*b);
	*xmin = m;
	return kmin;
}

//粗い測定から山を探す
//  戻り値: 0 = 見つかった、-1 = どこにも当たらない、
//          -2 = Zの小さい側で落ち込みが確かめられない、-3 = 大きい側で確かめられない、-4 = 両側とも
//  *zLo, *zHi : 山の上の平らな所の両端のZ、*xMin : 最小X
int GrooveCoarsePick(const double* z, const double* x, int n, double riseMin, double* zLo, double* zHi, double* xMin)
{
	int a, b;
	double m;
	if (grvFlatRun(x, n, &a, &b, &m) < 0) return -1;
	bool left = false, right = false;
	for (int i = 0; i < a; ++i)     if (x[i] >= m + riseMin) left = true;
	for (int i = b + 1; i < n; ++i) if (x[i] >= m + riseMin) right = true;
	*zLo = z[a]; *zHi = z[b]; *xMin = m;
	if (!left && !right) return -4;
	if (!left) return -2;
	if (!right) return -3;
	return 0;
}

//細かい測定から山の中心を求める
//  両側の斜面で X が「最小X + level」になるZを直線補間で求め、その真ん中を中心とする
//  （山の上が平らでも、左右対称なら中心が出る。2次式の近似は平らな山だと不安定なので使わない）
//  戻り値: 0 = OK、-1 = 当たらない、-2/-3 = 小さい側/大きい側の斜面が測定範囲に無い
int GrooveFineCenter(const double* z, const double* xin, int n, double level, double* zCenter, double* xMin)
{
	int a, b;
	double m;
	//1点だけの谷（両隣より 0.5mm 以上小さい）は、当たっていないのに STALL した誤検出なので除く 2026-12-11
	//  細かい測定は 0.2mm 刻みで、山の上は約 1.2mm の幅があるので、本物の山が1点だけになることはない
	double x[40];
	if (n > 40) n = 40;
	for (int i = 0; i < n; ++i) x[i] = xin[i];
	for (int i = 1; i < n - 1; ++i) {
		if (xin[i] < xin[i - 1] - 0.5 && xin[i] < xin[i + 1] - 0.5) {
			x[i] = (xin[i - 1] < xin[i + 1]) ? xin[i - 1] : xin[i + 1];
		}
	}
	if (grvFlatRun(x, n, &a, &b, &m) < 0) return -1;
	double th = m + level;
	double zl = 0.0, zr = 0.0;
	bool fl = false, fr = false;
	for (int i = a; i > 0; --i) {			//小さい側の斜面
		if (x[i - 1] >= th) {
			double x0 = x[i], x1 = (x[i - 1] >= GRV_MISS) ? th : x[i - 1];
			zl = (x1 == x0) ? z[i - 1] : z[i] + (z[i - 1] - z[i]) * (th - x0) / (x1 - x0);
			fl = true;
			break;
		}
	}
	for (int i = b; i < n - 1; ++i) {		//大きい側の斜面
		if (x[i + 1] >= th) {
			double x0 = x[i], x1 = (x[i + 1] >= GRV_MISS) ? th : x[i + 1];
			zr = (x1 == x0) ? z[i + 1] : z[i] + (z[i + 1] - z[i]) * (th - x0) / (x1 - x0);
			fr = true;
			break;
		}
	}
	*xMin = m;
	if (!fl) return -2;
	if (!fr) return -3;
	*zCenter = (zl + zr) / 2.0;
	return 0;
}

//(z, x) を Z の小さい順に1点入れる（n は今の点数。戻り値は新しい点数）
int GrooveInsertSorted(double* z, double* x, int n, double zv, double xv)
{
	int i = n;
	while (i > 0 && z[i - 1] > zv) { z[i] = z[i - 1]; x[i] = x[i - 1]; --i; }
	z[i] = zv; x[i] = xv;
	return n + 1;
}
