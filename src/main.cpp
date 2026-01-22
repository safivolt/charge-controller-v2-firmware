/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <modbus.h>
#include <uart.h>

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

		printf("Failed to initialize Modbus interface\n");
		return -1;
	}

	uint8_t data_buffer[256];
	modbus_interface.execute_transaction({.id = 1, .function_code = 3, .address = 0x0000, .bytes = 2}, data_buffer, 256);

	return 0;


}
