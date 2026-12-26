/*
 * Copyright (c) 2026 Safivolt.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _CHARGE_CONTROLLER_SAFICHARGE_LOGO_H
#define _CHARGE_CONTROLLER_SAFICHARGE_LOGO_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SAFICHARGE_LOGO_BG_COLOR 0xF97216
#define SAFICHARGE_LOGO_FG_COLOR 0xEEEBDC

/* Saficharge logo as an A8 alpha mask in flash (see gen_logo.py); draw it with
 * image_recolor set to the foreground colour.
 */
extern const lv_image_dsc_t saficharge_logo;

#ifdef __cplusplus
}
#endif

#endif // _CHARGE_CONTROLLER_SAFICHARGE_LOGO_H
