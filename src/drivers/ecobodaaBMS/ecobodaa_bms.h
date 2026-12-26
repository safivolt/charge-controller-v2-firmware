#ifndef _CHARGE_CONTROLLER_ECOBODAA_BMS_H
#define _CHARGE_CONTROLLER_ECOBODAA_BMS_H

#include <battery_interface.h>
#include <modbus.h>
#include <uart.h>

#define ECOBODAA_BMS_ADDRESS 0x01
#define ECOBODAA_BMS_READ_FUNCTION_CODE 0x04
#define ECOBODAA_BMS_WRITE_FUNCTION_CODE 0x10
#define ECOBODAA_BMS_REGISTER_SERIAL 0x102B
#define ECOBODAA_BMS_REGISTER_SERIAL_NUM 10
#define ECOBODAA_BMS_REGISTER_MODEL 0x1021
#define ECOBODAA_BMS_REGISTER_MODEL_NUM 8
#define ECOBODAA_BMS_REGISTER_VOLTAGE 0x1000
#define ECOBODAA_BMS_REGISTER_CURRENT 0x1001
#define ECOBODAA_BMS_REGISTER_FULL_CAPACITY 0x1002
#define ECOBODAA_BMS_REGISTER_CELL_TEMP 0x1003
#define ECOBODAA_BMS_REGISTER_ENV_TEMP 0x1004
#define ECOBODAA_BMS_REGISTER_WARNING_FLAG 0x1005
#define ECOBODAA_BMS_REGISTER_FAULT_STATUS 0x1007
#define ECOBODAA_BMS_REGISTER_SOC 0x1008
#define ECOBODAA_BMS_REGISTER_SOH 0x1009



class EcobodaaBMS : public BatteryInterface {

    private:

        /* Construct a new Ecobodaa B M S object */
        EcobodaaBMS(const struct device* uart_dev);

        /* Variable to store the bms info  */
        battery_info_t bms_info;

        /* Phy interface for modbus communication */
        Uart uart_interface;

        /* Protocol Interface to handle the modbus communication */
        Modbus modbus_interface;

        /**
         * @brief Get the battery serial object
         * 
         * @param buffer stores the serial
         * @param size length of the buffer
         * @return unsigned int operation status
         */
        unsigned int get_battery_serial(char* buffer, uint8_t size);

    public:
        /**
         * @brief initialize the battery interface
         * 
         * @return unsigned int negative error code on failure, 0 on success
         */
        unsigned int init() override;

        /**
         * @brief Read telemetry data from a battery
         * 
         * @param telemetry stores telemetry data retreived from the battery
         * @return unsigned int negative error code on failure, 0 on success
         */
        unsigned int read(battery_telemetry_t &telemetry) override;

        /**
         * @brief Write configurations to a battery
         * 
         * @param config configurations to write to the battery
         * @return unsigned int negative error code on failure, 0 on success
         */
        unsigned int write(battery_config_t config) override;

        /**
         * @brief Close connection to a negative interface
         * 
         * @return unsigned int  negative error code on failure, 0 on success
         */
        unsigned int close() override;

        /**
         * @brief Get the instance object
         * 
         * @return EcobodaaBMS* Default instance of ecobodaa BMS
         */
        static EcobodaaBMS* get_instance();

};



#endif //_CHARGE_CONTROLLER_ECOBODAA_BMS_H