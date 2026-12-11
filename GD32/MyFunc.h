#pragma once
#include "board.h"

#define DIR_F		0
#define DIR_B		1

//#define C_MOTOR		0
//#define S_MOTOR		1
//#define R_MOTOR		2
//#define T_MOTOR		3
//#define L_MOTOR		4

#define TIM_CR1_ARPE_Pos          (7U)                                         
#define TIM_CR1_ARPE_Msk          (0x1UL << TIM_CR1_ARPE_Pos)                   /*!< 0x00000080 */
#define TIM_CR1_ARPE              TIM_CR1_ARPE_Msk                             /*!<Auto-reload preload enable     */

#define DEVICE_ID(x) (*(uint8_t *) (0x1FFF7A10 + (x)))

typedef struct
{
	__IO uint32_t CR1;         /*!< TIM control register 1,              Address offset: 0x00 */
	__IO uint32_t CR2;         /*!< TIM control register 2,              Address offset: 0x04 */
	__IO uint32_t SMCR;        /*!< TIM slave mode control register,     Address offset: 0x08 */
	__IO uint32_t DIER;        /*!< TIM DMA/interrupt enable register,   Address offset: 0x0C */
	__IO uint32_t SR;          /*!< TIM status register,                 Address offset: 0x10 */
	__IO uint32_t EGR;         /*!< TIM event generation register,       Address offset: 0x14 */
	__IO uint32_t CCMR1;       /*!< TIM capture/compare mode register 1, Address offset: 0x18 */
	__IO uint32_t CCMR2;       /*!< TIM capture/compare mode register 2, Address offset: 0x1C */
	__IO uint32_t CCER;        /*!< TIM capture/compare enable register, Address offset: 0x20 */
	__IO uint32_t CNT;         /*!< TIM counter register,                Address offset: 0x24 */
	__IO uint32_t PSC;         /*!< TIM prescaler,                       Address offset: 0x28 */
	__IO uint32_t ARR;         /*!< TIM auto-reload register,            Address offset: 0x2C */
	__IO uint32_t RCR;         /*!< TIM repetition counter register,     Address offset: 0x30 */
	__IO uint32_t CCR1;        /*!< TIM capture/compare register 1,      Address offset: 0x34 */
	__IO uint32_t CCR2;        /*!< TIM capture/compare register 2,      Address offset: 0x38 */
	__IO uint32_t CCR3;        /*!< TIM capture/compare register 3,      Address offset: 0x3C */
	__IO uint32_t CCR4;        /*!< TIM capture/compare register 4,      Address offset: 0x40 */
	__IO uint32_t BDTR;        /*!< TIM break and dead-time register,    Address offset: 0x44 */
	__IO uint32_t DCR;         /*!< TIM DMA control register,            Address offset: 0x48 */
	__IO uint32_t DMAR;        /*!< TIM DMA address for full transfer,   Address offset: 0x4C */
	__IO uint32_t OR;          /*!< TIM option register,                 Address offset: 0x50 */
} TIM_TypeDef;

#define TIM0                ((TIM_TypeDef *) TIMER0)
#define TIM6                ((TIM_TypeDef *) TIMER6)
#define TIM10               ((TIM_TypeDef *) TIMER10)
#define TIM11               ((TIM_TypeDef *) TIMER11)

extern bool tmc_write(uint8_t channel, uint8_t cmd, uint32_t data);

extern void common_initial(void);
extern void TimerInitial(void);

extern uint32_t SystemTimerMS;

extern volatile int common_timer;
extern volatile int common_timer6;

extern void timer0_SetValue(uint32_t period);
extern void timer6_SetValue(uint32_t period);
extern uint32_t timer0_RradValue();
extern uint32_t timer6_RradValue();
extern bool QuadraticFitting(double* xTable, double* yTable, int N, double *xx, double *yy);
//Groove wheel auto calibration helpers (2026-12-11)
#define GRV_MISS 9999.0	//no contact (X limit reached)
extern int GrooveCoarsePick(const double* z, const double* x, int n, double riseMin, double* zLo, double* zHi, double* xMin);
extern int GrooveFineCenter(const double* z, const double* x, int n, double level, double* zCenter, double* xMin);
extern int GrooveInsertSorted(double* z, double* x, int n, double zv, double xv);