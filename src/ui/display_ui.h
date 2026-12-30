/*
 * Copyright (c) 2026 Safivolt.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _CHARGE_CONTROLLER_DISPLAY_UI_H
#define _CHARGE_CONTROLLER_DISPLAY_UI_H

#include <stdbool.h>
#include <stdint.h>

#include "assets/saficharge_logo.h"

/* Saficharge brand colours */
#define SAFICHARGE_COLOR_PRIMARY   SAFICHARGE_LOGO_BG_COLOR /* orange */
#define SAFICHARGE_COLOR_SECONDARY SAFICHARGE_LOGO_FG_COLOR /* cream  */

/**
 * @brief Bring up the ST7796S display and prepare the UI assets.
 *
 * LVGL itself is initialised by Zephyr (CONFIG_LV_Z_AUTO_INIT) and serviced on
 * its own workqueue (CONFIG_LV_Z_RUN_LVGL_ON_WORKQUEUE). This checks the panel,
 * decodes the logo, paints the active screen in the brand colour and turns the
 * panel on. Pages are drawn afterwards by the display manager.
 *
 * @return 0 on success, negative errno if the display is not ready.
 */
int display_ui_init(void);

/**
 * @brief Load the welcome page: Saficharge logo, "WELCOME" caption, a
 * progress bar that fills over @p duration_ms, a "Powered by Safivolt" footer
 * and the serial number in the bottom-right corner.
 *
 * Takes the LVGL lock internally.
 *
 * @param duration_ms time for the progress bar to fill, in milliseconds
 * @param serial      device serial number shown after "S/N"; NULL or "" hides it
 */
void display_ui_show_welcome_page(uint32_t duration_ms, const char *serial);

/**
 * @brief Static information shown on the home and charging pages.
 */
typedef struct display_ui_home_info {
	const char *serial;     /* device serial number, shown bottom-right after "S/N" */
	const char *fw_version; /* e.g. "v1.0.9" */
} display_ui_home_info_t;

/**
 * @brief Load the home page: status bar, price per kWh, meter reading card and
 * serial number. The previous page is deleted. Values show "--" until
 * display_ui_home_update() is called.
 *
 * Takes the LVGL lock internally.
 *
 * @param info static contents (serial, firmware version); strings are copied
 */
void display_ui_show_home_page(const display_ui_home_info_t *info);

/**
 * @brief Load the home error page: the home page plus a blinking red warning icon and
 * "Charger error" (steady). The previous page is deleted. Its values are updated with
 * display_ui_home_update() and display_ui_meter_received(), as on the home page.
 *
 * Takes the LVGL lock internally.
 *
 * @param info static contents (serial, firmware version); strings are copied
 */
void display_ui_show_home_error_page(const display_ui_home_info_t *info);

/**
 * @brief Update the live values on the home or home error page. No-op if neither is shown.
 *
 * The status bar update indicator shows:
 *  - no update available: a faded chip with a tick (up to date)
 *  - update available, @p update_percent < 100: a download arrow bobbing up and
 *    down, and "NN%"
 *  - update available, @p update_percent >= 100: a yellow refresh icon (ready to install)
 *
 * @param meter_kwh        meter reading in kWh; NaN shows "--.--"
 * @param price_kwh        price in KSh per kWh; NaN or negative shows "--"
 * @param online           true shows "Online" with full signal bars, false "Offline"
 * @param update_available true if a firmware update is available
 * @param update_percent   update download progress, 0-100 (clamped)
 */
void display_ui_home_update(double meter_kwh, double price_kwh, bool online,
			    bool update_available, uint8_t update_percent);

/**
 * @brief Signal a new meter reading ("reading received" chase) on the home page's
 * meter card or the charging page's energy card.
 *
 * The three dots under the readout turn green (with a soft glow) one after
 * the other, left to right, and stay lit; once the third is green all three fade
 * back to grey together. Eased fades, about 1.4 s in total. A call during a
 * running chase does not cut it short: the chase plays once more right after.
 * No-op on pages without the dots.
 *
 * Takes the LVGL lock internally.
 */
void display_ui_meter_received(void);

/**
 * @brief Load the charging page: the same status bar as the home page, a
 * five-bar battery, an "ENERGY THIS SESSION" card and an amount card. The
 * previous page is deleted. Values show "--" until display_ui_charging_update()
 * is called.
 *
 * Takes the LVGL lock internally.
 *
 * @param info static contents (serial, firmware version); strings are copied
 */
void display_ui_show_charging_page(const display_ui_home_info_t *info);

/**
 * @brief Update the live values on the charging page. No-op if it is not shown.
 *
 * Battery: bars 1..@p battery_level are filled (bar 1 is the bottom one) and bar
 * @p battery_level blinks to show it is charging. With @p fully_charged all five
 * bars are filled and nothing blinks.
 *
 * @param battery_level    filled bars, 1-5 (clamped)
 * @param fully_charged    true fills all bars and stops the blinking
 * @param energy_kwh       energy delivered this session in kWh; NaN shows "--.--"
 * @param amount_ksh       amount for this session in KSh, shown as "1,028.16";
 *                         NaN or negative shows "--"
 * @param price_kwh        price in KSh per kWh, shown as "AMOUNT · 72/KWH"
 * @param online           true shows "Online" with full signal bars, false "Offline"
 * @param update_available true if a firmware update is available
 * @param update_percent   update download progress, 0-100 (clamped)
 */
void display_ui_charging_update(uint8_t battery_level, bool fully_charged, double energy_kwh,
				double amount_ksh, double price_kwh, bool online,
				bool update_available, uint8_t update_percent);

/**
 * @brief Load the charge complete page: the same status bar as the home page, a
 * green "Charging session completed successfully" banner, a five-bar battery, an
 * "ENERGY DELIVERED" card, a "TOTAL KSh" card and a "Thank you for using
 * afivolt" line. The previous page is deleted. Values show "--" (battery full)
 * until display_ui_charge_complete_update() is called.
 *
 * Takes the LVGL lock internally.
 *
 * @param info static contents (serial, firmware version); strings are copied
 */
void display_ui_show_charge_complete_page(const display_ui_home_info_t *info);

/**
 * @brief Update the values on the charge complete page. No-op if it is not shown.
 *
 * @param battery_level    green bars, 0-5 (clamped); bar 1 is the bottom one.
 *                         Nothing blinks: charging is over.
 * @param energy_kwh       energy delivered in the session, kWh; NaN shows "--.--"
 * @param amount_ksh       session total in KSh, shown as "1,326.24";
 *                         NaN or negative shows "--"
 * @param online           true shows "Online" with full signal bars, false "Offline"
 * @param update_available true if a firmware update is available
 * @param update_percent   update download progress, 0-100 (clamped)
 */
void display_ui_charge_complete_update(uint8_t battery_level, double energy_kwh,
				       double amount_ksh, bool online, bool update_available,
				       uint8_t update_percent);

/**
 * @brief Load the error page: the same status bar as the home page, a red
 * "Error during charging" banner, three device cards (charge controller, energy
 * meter, BMS), a dark "Please contact afivolt support" panel with the support
 * phone number, and the serial number. The previous page is deleted. Every
 * device shows OK until display_ui_error_update() is called.
 *
 * Takes the LVGL lock internally.
 *
 * @param info          static contents (serial, firmware version); strings are copied
 * @param support_phone support phone number, e.g. "+254 719 881 926"; digits, '+'
 *                      and spaces only (font subset). NULL or "" shows "--".
 */
void display_ui_show_error_page(const display_ui_home_info_t *info, const char *support_phone);

/**
 * @brief Update the device states and status bar on the error page. No-op if it is
 * not shown.
 *
 * A device that is OK gets a dark card, a green tick badge and a green "OK"; a
 * faulty one a red card, a red X badge and a red "FAULT".
 *
 * @param controller_ok    true if the charge controller is OK, false if faulty
 * @param meter_ok         true if the energy meter is OK, false if faulty
 * @param bms_ok           true if the BMS is OK, false if faulty
 * @param online           true shows "Online" with full signal bars, false "Offline"
 * @param update_available true if a firmware update is available
 * @param update_percent   update download progress, 0-100 (clamped)
 */
void display_ui_error_update(bool controller_ok, bool meter_ok, bool bms_ok, bool online,
			     bool update_available, uint8_t update_percent);

/**
 * @brief Load the firmware update page: the same status bar as the home page, a
 * spinning sync icon with "Firmware update ready" and "The charger will restart to
 * install it.", a CURRENT -> NEW version pair, a "Restarting in N s" countdown over
 * a progress bar, a "do not switch off" note and the serial number. The previous
 * page is deleted. The countdown shows "--" until display_ui_firmware_update_update()
 * is called.
 *
 * Takes the LVGL lock internally.
 *
 * @param info            static contents (serial, firmware version); strings are copied
 * @param current_version installed firmware, e.g. "v1.4.2"
 * @param new_version     firmware about to be installed, e.g. "v1.5.0"
 *
 * Versions may only use "v0123456789.-" (font subset); NULL or "" shows "--".
 */
void display_ui_show_firmware_update_page(const display_ui_home_info_t *info,
					  const char *current_version, const char *new_version);

/**
 * @brief Update the countdown and status bar on the firmware update page. No-op if
 * it is not shown.
 *
 * Shows "Restarting in N s" with N = @p remaining_ms rounded up to whole seconds,
 * and fills the progress bar by the elapsed share of @p total_ms.
 *
 * @param remaining_ms     time left before the restart, ms (clamped to @p total_ms)
 * @param total_ms         full countdown, ms; 0 shows a full bar
 * @param online           true shows "Online" with full signal bars, false "Offline"
 * @param update_available true if a firmware update is available
 * @param update_percent   update download progress, 0-100 (clamped)
 */
void display_ui_firmware_update_update(uint32_t remaining_ms, uint32_t total_ms, bool online,
				       bool update_available, uint8_t update_percent);

#endif // _CHARGE_CONTROLLER_DISPLAY_UI_H
