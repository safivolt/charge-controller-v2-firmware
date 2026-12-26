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

#define SIM_CANBUS_NODE DT_ALIAS(sim_canbus)
static const struct device *const sim_can_dev = DEVICE_DT_GET(SIM_CANBUS_NODE);

#define METER_MODBUS_NODE DT_ALIAS(meter_modbus)
static const struct device *const modbus_meter_uart_dev = DEVICE_DT_GET(METER_MODBUS_NODE);

/* Meter RS485 power switch: GPIO port and pin, both taken from the rs485-pwr-ctrl alias */
#define RS485_PWR_CTRL_NODE DT_ALIAS(rs485_pwr_ctrl)
static const struct device *const rs485_pwr_ctrl_dev = DEVICE_DT_GET(DT_GPIO_CTLR(RS485_PWR_CTRL_NODE, enable_gpios));
static const uint32_t rs485_pwr_ctrl_pin = DT_GPIO_PIN(RS485_PWR_CTRL_NODE, enable_gpios);

/* SIM CAN transceiver power switch: GPIO port and pin, both taken from the can-pwr-ctrl alias */
#define CAN_PWR_CTRL_NODE DT_ALIAS(can_pwr_ctrl)
static const struct device *const can_pwr_ctrl_dev = DEVICE_DT_GET(DT_GPIO_CTLR(CAN_PWR_CTRL_NODE, enable_gpios));
static const uint32_t can_pwr_ctrl_pin = DT_GPIO_PIN(CAN_PWR_CTRL_NODE, enable_gpios);

/* Hub port RS485 driver enable (DE): GPIO port and pin, both taken from the rs485-1-de alias */
#define RS485_1_DE_NODE DT_ALIAS(rs485_1_de)
static const struct device *const rs485_1_de_dev = DEVICE_DT_GET(DT_GPIO_CTLR(RS485_1_DE_NODE, gpios));
static const uint32_t rs485_1_de_pin = DT_GPIO_PIN(RS485_1_DE_NODE, gpios);

/* Hub port RS485 receiver enable (RE): GPIO port and pin, both taken from the rs485-1-re alias */
#define RS485_1_RE_NODE DT_ALIAS(rs485_1_re)
static const struct device *const rs485_1_re_dev = DEVICE_DT_GET(DT_GPIO_CTLR(RS485_1_RE_NODE, gpios));
static const uint32_t rs485_1_re_pin = DT_GPIO_PIN(RS485_1_RE_NODE, gpios);

/* Meter RS485 driver enable (DE): GPIO port and pin, both taken from the rs485-2-de alias */
#define RS485_2_DE_NODE DT_ALIAS(rs485_2_de)
static const struct device *const rs485_2_de_dev = DEVICE_DT_GET(DT_GPIO_CTLR(RS485_2_DE_NODE, gpios));
static const uint32_t rs485_2_de_pin = DT_GPIO_PIN(RS485_2_DE_NODE, gpios);

/* Meter RS485 receiver enable (RE): GPIO port and pin, both taken from the rs485-2-re alias */
#define RS485_2_RE_NODE DT_ALIAS(rs485_2_re)
static const struct device *const rs485_2_re_dev = DEVICE_DT_GET(DT_GPIO_CTLR(RS485_2_RE_NODE, gpios));
static const uint32_t rs485_2_re_pin = DT_GPIO_PIN(RS485_2_RE_NODE, gpios);




#endif //_CHARGE_CONTROLLER_CONFIG_H