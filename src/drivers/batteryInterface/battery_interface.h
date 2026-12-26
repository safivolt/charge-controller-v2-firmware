#ifndef _CHARGE_CONTROLLER_BATTERY_INTERFACE_H
#define _CHARGE_CONTROLLER_BATTERY_INTERFACE_H

#include <stdint.h>

typedef struct battery_info {
    char serial[50];
    char model[50];
}battery_info_t;

typedef struct battery_telemetry{
    battery_info_t info;
    double voltage;
    double current;
    double cell_temp;
    double environment_temp;
    uint16_t warning_flag;
    uint16_t protection_flag;
    uint16_t fault_status;
    double soc;
    double soh;
}battery_telemetry_t;

typedef struct battery_config{
    
}battery_config_t;

typedef enum battery_errors{
    BATT_OK,
    BATT_ERROR_NOT_FOUND,
    BATT_ERROR_INIT,
    BATT_ERROR_READ
}battery_errors_t;

class BatteryInterface {

    public:
        /**
         * @brief initialize the battery interface
         * 
         * @return unsigned int negative error code on failure, 0 on success
         */
        virtual unsigned int init() = 0;

        /**
         * @brief Read telemetry data from a battery
         * 
         * @param telemetry stores telemetry data retreived from the battery
         * @return unsigned int negative error code on failure, 0 on success
         */
        virtual unsigned int read(battery_telemetry_t &telemetry) = 0;

        /**
         * @brief Write configurations to a battery
         * 
         * @param config configurations to write to the battery
         * @return unsigned int negative error code on failure, 0 on success
         */
        virtual unsigned int write(battery_config_t config) = 0;

         /**
         * @brief perform a configuration operation to a battery
         * 
         * @param data data to be used for configuration
         * @param cmd config type
         * @return unsigned int 
         */
        virtual unsigned int ioctl(void* data, unsigned int cmd) { return 0;}

        /**
         * @brief Close connection to a negative interface
         * 
         * @return unsigned int  negative error code on failure, 0 on success
         */
        virtual unsigned int close() = 0;
};

#endif //_CHARGE_CONTROLLER_BATTERY_INTERFACE_H