#ifndef _CHARGE_CONTROLLER_CHARGER_INTERFACE_H
#define _CHARGE_CONTROLLER_CHARGER_INTERFACE_H

#include <stdint.h>

/**
 * @brief Charger errors
 * 
 */
typedef enum charger_errors {
    CHARGER_OK,
    CHARGER_ERROR_NOT_FOUND,
    CHARGER_ERROR_OPEN,
    CHARGER_ERROR_CLOSE,
    CHARGER_ERROR_START_FAIL,
    CHARGER_ERROR_STOP_FAIL,
    CHARGER_ERROR_CONFIG,
    CHARGER_ERROR_UNKNOWN,
}charger_errors_t;

/**
 * @brief Valid charger configs
 * 
 */
enum charger_configs : unsigned int {
    CHARGER_SET_SETPOINTS,
    CHARGER_GET_TELEMETRY,
};

/**
 * @brief Data received from the charger
 * 
 */
typedef struct charger_data {
    double voltage;
    double current;
    uint8_t status;
}charger_data_t;

class ChargerInterface {

    public:
        /**
         * @brief Open connection to a charger interface
         * 
         * @return unsigned int operation error code
         */
        virtual unsigned int open() = 0;

        /**
         * @brief Start charging operation
         * 
         * @return unsigned int operation error code
         */
        virtual unsigned int start() = 0;

        /**
         * @brief perform a configuration operation to a charger
         * 
         * @param data data to be used for configuration
         * @param cmd config type
         * @return unsigned int 
         */
        virtual unsigned int ioctl(void* data, unsigned int cmd) { return 0;}

        /**
         * @brief Stop charging operation
         * 
         * @return unsigned int operation error code
         */
        virtual unsigned int stop() = 0;

        /**
         * @brief close connection to charger interface
         * 
         * @return unsigned int operation error code
         */
        virtual unsigned int close() = 0;

};

#endif //_CHARGE_CONTROLLER_CHARGER_INTERFACE_H