#ifndef _CHARGE_CONTROLLER_CONFIG_H
#define _CHARGE_CONTROLLER_CONFIG_H

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>

#define SLAVE_MODBUS_NODE DT_ALIAS(slavemodbus)
static const struct device *const modbus_slave_uart_dev = DEVICE_DT_GET(SLAVE_MODBUS_NODE);


#endif //_CHARGE_CONTROLLER_CONFIG_H