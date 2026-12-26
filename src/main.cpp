/*
 * Copyright (c) 2026 Safivolt.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <zephyr/init.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>

#include <battery_controller.h>
#include <charger_controller.h>
#include <meter_controller.h>
#include <charge_manager.h>
#include <hub_app.h>
#include <device_uid.h>
#include <display_manager.h>

LOG_MODULE_REGISTER(cc_main, LOG_LEVEL_DBG);

/* Heartbeat LED on PA10 (status-led alias in the board overlay), toggled every
 * STATUS_LED_TOGGLE_MS: 1 s period while the main thread is running.
 */
#define STATUS_LED_TOGGLE_MS 500

/* Give the external electronics time to power up. Must run before the display:
 * MIPI-DBI starts at priority 80 and the ST7796S driver at 85 */
#define POWER_UP_DELAY_MS 2000
#define POWER_UP_DELAY_PRIORITY 79

static int power_up_delay(void)
{
	k_sleep(K_MSEC(POWER_UP_DELAY_MS));
	return 0;
}

SYS_INIT(power_up_delay, POST_KERNEL, POWER_UP_DELAY_PRIORITY);

static const struct gpio_dt_spec status_led = GPIO_DT_SPEC_GET(DT_ALIAS(status_led), gpios);

static bool status_led_init(void)
{
	if(!gpio_is_ready_dt(&status_led)){
		LOG_ERR("Status LED GPIO not ready");
		return false;
	}

	if(gpio_pin_configure_dt(&status_led, GPIO_OUTPUT_INACTIVE) != 0){
		LOG_ERR("Failed to configure status LED");
		return false;
	}

	return true;
}

/* Toggle the LED once STATUS_LED_TOGGLE_MS has passed; never blocks the main loop. */
static void status_led_run(void)
{
	static int64_t last_toggle_ms = 0;
	const int64_t now = k_uptime_get();

	if((now - last_toggle_ms) >= STATUS_LED_TOGGLE_MS){
		last_toggle_ms = now;
		gpio_pin_toggle_dt(&status_led);
	}
}

/* Every controller and app runs in its own thread, so that a slow one (the meter waits
 * seconds for its replies) does not delay the others. They talk to each other through
 * the event dispatcher. All threads are started by main() after init.
 */
#define FSM_THREAD_STACK_SIZE 4096
#define FSM_THREAD_RUN_INTERVAL_MS 100

/* Bus I/O runs first: RS485 must be switched back to receive before the reply starts */
#define FSM_THREAD_PRIORITY_IO 0
#define FSM_THREAD_PRIORITY_APP 1

/* Runs one state machine forever. p1 is its name, for the log */
template <class StateMachine>
static void fsm_thread(void *p1, void *, void *)
{
	const char *name = static_cast<const char *>(p1);

	while(1){

		if(StateMachine::get_instance()->run() != FSM_OK){
			LOG_ERR("Error running %s", name);
		}

		k_sleep(K_MSEC(FSM_THREAD_RUN_INTERVAL_MS));
	}
}

#define FSM_THREAD_DEFINE(tid, state_machine, priority)                                  \
	K_THREAD_DEFINE(tid, FSM_THREAD_STACK_SIZE, fsm_thread<state_machine>,           \
			(void *)#state_machine, NULL, NULL, priority, 0, K_TICKS_FOREVER)

FSM_THREAD_DEFINE(battery_controller_tid, BatteryController, FSM_THREAD_PRIORITY_IO);
FSM_THREAD_DEFINE(charger_controller_tid, ChargerController, FSM_THREAD_PRIORITY_IO);
FSM_THREAD_DEFINE(meter_controller_tid, MeterController, FSM_THREAD_PRIORITY_IO);
FSM_THREAD_DEFINE(hub_app_tid, HubApp, FSM_THREAD_PRIORITY_IO);
FSM_THREAD_DEFINE(charge_manager_tid, ChargeManager, FSM_THREAD_PRIORITY_APP);
FSM_THREAD_DEFINE(display_manager_tid, DisplayManager, FSM_THREAD_PRIORITY_APP);

int main(void)
{
	printf("**********************************************************************\n");

	printf("*                                                                    *\n");
	printf("*     SSSSS   AAAA   FFFFF  IIIII  V   V   OOO   L      TTTTT        *\n");
	printf("*    S       A    A  F        I    V   V  O   O  L        T          *\n");
	printf("*     SSS    AAAAAA  FFF      I    V   V  O 0 O  L        T          *\n");
	printf("*        S   A    A  F        I     V V   O   O  L        T          *\n");
	printf("*    SSSSS   A    A  F      IIIII    V     OOO   LLLLL    T          *\n");
	printf("*                                                                    *\n");

	printf("**********************************************************************\n");
	printf("* Safivolt Charge Controller Booting on :  %s *\n", CONFIG_BOARD_TARGET);
	printf("* Device UID: 0x%016" PRIX64 "                                     *\n", (uint64_t) cc_get_device_uid());
	printf("* Firmware Version: %d.%d.%d                                            *\n", FW_VERSION_MAJOR, FW_VERSION_MINOR, FW_VERSION_PATCH);
	printf("**********************************************************************\n\n");

	const bool status_led_ok = status_led_init();

	if(DisplayManager::get_instance()->init() != FSM_OK){
		LOG_ERR("Failed to start Display Manager");
	}

	if(BatteryController::get_instance()->init() != FSM_OK){
		LOG_ERR("Failed to start Battery Controller");
	}

	if(ChargerController::get_instance()->init() != FSM_OK){
		LOG_ERR("Failed to start Charger Controller");
	}

	if(MeterController::get_instance()->init() != FSM_OK){
		LOG_ERR("Failed to start Meter Controller");
	}

	if(ChargeManager::get_instance()->init() != FSM_OK){
		LOG_ERR("Failed to start Charge Manager");
	}

	if(HubApp::get_instance()->init() != FSM_OK){
		LOG_ERR("Failed to start Hub App");
	}

	/* Every state machine is initialized and subscribed by now */
	k_thread_start(charge_manager_tid);
	k_thread_start(display_manager_tid);
	k_thread_start(battery_controller_tid);
	k_thread_start(charger_controller_tid);
	k_thread_start(meter_controller_tid);
	k_thread_start(hub_app_tid);

	/* Only the status LED is left for the main thread */
	while(1){

		if(status_led_ok){
			status_led_run();
		}

		k_sleep(K_MSEC(100));
	}

	return 0;
}
