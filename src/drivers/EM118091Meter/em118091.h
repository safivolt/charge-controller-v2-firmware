#ifndef _CHARGE_CONTROLLER_EM118091_METER_H
#define _CHARGE_CONTROLLER_EM118091_METER_H

#include <meter_interface.h>
#include <modbus.h>
#include <power_control.h>
#include <uart.h>

class EM118091Meter : public MeterInterface {

    private:

        /**
         * @brief Construct a new EM118091Meter object
         * 
         * @param uart_dev UART device to be used for communication
         */
        EM118091Meter(const struct device* uart_dev);

        /**
         * @brief Phy interface for UART communication
         * 
         */
        Uart uart_interface;

        /**
         * @brief RS485 driver enable (DE) and receiver enable (RE) pins, switched by modbus_interface
         * 
         */
        PowerControl de_ctrl;
        PowerControl re_ctrl;

        /**
         * @brief Modbus interface for communication
         * 
         */
        Modbus modbus_interface;

    public:
        /**
         * @brief Open connection to the meter
         *
         * @return unsigned int negative error code on failure, 0 on success
         */
        unsigned int open() override;

        /**
         * @brief Read telemetry data from a meter
         * 
         * @param telemetry stores telemetry data retreived from the meter
         * @return unsigned int negative error code on failure, 0 on success
         */
        unsigned int get_telemetry(meter_telemetry_t &telemetry) override;

        /**
         * @brief Close connection to the meter
         * 
         * @return unsigned int operation status
         */
        unsigned int close() override;

        /**
         * @brief Get the instance object
         * 
         * @return EM118091Meter* default instance of EM118091Meter
         */
        static EM118091Meter* get_instance();

};


#endif //_CHARGE_CONTROLLER_EM118091_METER_H