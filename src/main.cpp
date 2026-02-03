/*
 * Copyright (c) 2026 Safivolt.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <modbus.h>
#include <uart.h>

#include <zephyr/logging/log.h>

#include <battery_controller.h>

LOG_MODULE_REGISTER(cc_main, LOG_LEVEL_DBG);

#define SLAVE_MODBUS_NODE DT_ALIAS(slavemodbus)

int main(void)
{	
	printf("**********************************************************************\n");

	printf("*                                                                    *\n");
	printf("*     SSSSS   AAAA   FFFFF  IIIII  V   V   OOO   L      TTTTT        *\n");
	printf("*    S       A    A  F        I    V   V  O   O  L        T          *\n");
	printf("*     SSS    AAAAAA  FFF      I    V   V  O   O  L        T          *\n");
	printf("*        S   A    A  F        I     V V   O   O  L        T          *\n");
	printf("*    SSSSS   A    A  F      IIIII    V     OOO   LLLLL    T          *\n");
	printf("*                                                                    *\n");

	printf("**********************************************************************\n");
	printf("* Safivolt Charge Controller Booting on :  %s *\n", CONFIG_BOARD_TARGET);
	printf("**********************************************************************\n");


	static const struct device *const uart_dev = DEVICE_DT_GET(SLAVE_MODBUS_NODE);
	Uart uart_interface((struct device *)uart_dev);

	Modbus modbus_interface(&uart_interface, MODBUS_MODE_MASTER);

	if(modbus_interface.init() != MODBUS_OK) {

		LOG_ERR("Failed to initialize Modbus interface\n");
		//return -1;
	}

	modbus_op_ctx_t ctx = {
		.id = 0x01,
		.function_code = 0x03,
		.address = 0x65AB,
		.bytes = 0x02
	};

	modbus_op_resp_t response;

	unsigned int err = modbus_interface.execute_transaction(ctx, response);

	if(err != MODBUS_OK){
		LOG_ERR("Modbus read error : %d", err );
	}

	if(BatteryController::get_instance()->init() != FSM_OK){
		LOG_ERR("Failed to start Battery Controller");
	}

	while(1){
		
		if(BatteryController::get_instance()->run() != FSM_OK){
			LOG_ERR("ERROR while running Battery Controller");
		}

			k_sleep(K_MSEC(100));

	}

	return 0;

}
