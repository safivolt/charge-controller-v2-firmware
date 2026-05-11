#include <bsp.h>
#include <config.h>

AbstractHardwareInterface* AbstractHardwareInterface::get_default_instance(){
    static ZephyrUartInterface _zephyr_uart_interface((struct device*)hub_port_uart_dev);
    return &_zephyr_uart_interface;
}