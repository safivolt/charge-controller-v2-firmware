/*
 * Copyright (c) 2026 Safivolt.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <zephyr/logging/log.h>

#include <battery_controller.h>
#include <charger_controller.h>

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
	printf("**********************************************************************\n");

	if(BatteryController::get_instance()->init() != FSM_OK){
		LOG_ERR("Failed to start Battery Controller");
	}

	if(ChargerController::get_instance()->init() != FSM_OK){
		LOG_ERR("Failed to start Charger Controller");
	}

	while(1){
		
		if(BatteryController::get_instance()->run() != FSM_OK){
			LOG_ERR("Error running Battery Controller");
		}

		if(ChargerController::get_instance()->run() != FSM_OK){
			LOG_ERR("Error running Charger Controller");
		}

		k_sleep(K_MSEC(100));

	}

	return 0;

}
