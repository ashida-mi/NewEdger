#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>	// //strcmp、strncmp関数を使うために必要
#include <stdbool.h>
#include <time.h>
#include "gd32f4xx.h"
#include "SEGGER_RTT.h"
#include "SEGGER_RTT_Conf.h"

/* local function defines */
#define VGL

/* local includes */

#include "delay.h"
#include "drv_sdram.h"
#include "drv_serial.h"
#include "drv_tmc.h"
#include "drv_enc.h"
//#include "drv_pwm.h"
#include "drv_adc.h"
#include "drv_chuck.h"
#include "drv_clock.h"
#include "drv_digital.h"
#include "drv_i2c.h"

// #include "lvgl.h"
// #include "cli.h"

/* helpers */
#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))
#define SET_BIT(x, pos) ((x) |= (1U << (pos)))
#define CLEAR_BIT(x, pos) ((x) &= (~(1U << (pos))))
#define TOGGLE_BIT(x, pos) (x) ^= (1U << (pos))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

#define APP_ADDRESS		0x8010000	//アプリケーションのアドレス


