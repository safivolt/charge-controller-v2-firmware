#include <bsp.h>
#include <config.h>

AbstractHardwareInterface* AbstractHardwareInterface::get_default_instance(){
    static ZephyrUartInterface _zephyr_uart_interface((struct device*)hub_port_uart_dev,
                                                      rs485_1_de_dev, rs485_1_de_pin,
                                                      rs485_1_re_dev, rs485_1_re_pin);
    return &_zephyr_uart_interface;
}