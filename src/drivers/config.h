#ifndef _CHARGE_CONTROLLER_CONFIG_H
#define _CHARGE_CONTROLLER_CONFIG_H

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>

#define SLAVE_MODBUS_NODE DT_ALIAS(slavemodbus)
static const struct device *const modbus_slave_uart_dev = DEVICE_DT_GET(SLAVE_MODBUS_NODE);

#define HUB_PORT_NODE DT_ALIAS(hubport)
static const struct device *const hub_port_uart_dev = DEVICE_DT_GET(HUB_PORT_NODE);

#define SLAVE_CANBUS_NODE DT_ALIAS(slavecanbus)
static const struct device *const canbus_slave_can_dev = DEVICE_DT_GET(SLAVE_CANBUS_NODE);

#endif //_CHARGE_CONTROLLER_CONFIG_H