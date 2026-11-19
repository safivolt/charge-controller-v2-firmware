/*
 * Copyright (c) 2026 Safivolt.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <zephyr/logging/log.h>

#include <battery_controller.h>
#include <charger_controller.h>
#include <meter_controller.h>
#include <charge_manager.h>
#include <hub_app.h>
#include <device_uid.h>
#include <display_manager.h>

LOG_MODULE_REGISTER(cc_main, LOG_LEVEL_DBG);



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


	while(1){
		
		if(BatteryController::get_instance()->run() != FSM_OK){ 
			LOG_ERR("Error running Battery Controller");
		}

		if(ChargerController::get_instance()->run() != FSM_OK){
			LOG_ERR("Error running Charger Controller");
		}

		if(MeterController::get_instance()->run() != FSM_OK){
			LOG_ERR("Error running Meter Controller");
		}

		if(ChargeManager::get_instance()->run() != FSM_OK){
			LOG_ERR("Error running Charge Manager");
		}

		if(HubApp::get_instance()->run() != FSM_OK){
			LOG_ERR("Error running Hub App");
		}

		if(DisplayManager::get_instance()->run() != FSM_OK){
			LOG_ERR("Error running Display Manager");
		}

		k_sleep(K_MSEC(100));

	}

	return 0;

}
