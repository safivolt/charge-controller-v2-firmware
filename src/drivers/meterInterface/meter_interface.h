#ifndef _CHARGE_CONTROLLER_METER_INTERFACE_H
#define _CHARGE_CONTROLLER_METER_INTERFACE_H

typedef enum meter_errors {
    METER_OK,
    METER_ERROR_OPEN,
    METER_ERROR_CLOSE,
    METER_ERROR_INIT,
    METER_ERROR_READ,
}metter_errors_t;

/**
 * @brief Meter telemetry info
 */
typedef struct meter_telemetry{
    double voltage;
    double current;
    double kwh;
    double power_factor;
}meter_telemetry_t;

class MeterInterface {

    public:
        /**
         * @brief Open a connection to the meter interface
         * 
         * @return unsigned int operation error code
         */
        virtual unsigned int open() = 0;

        /**
         * @brief Get the current meter telemetry
         * 
         * @param telemetry variable to store telemetry
         * @return unsigned int operation error code
         */
        virtual unsigned int get_telemetry(meter_telemetry_t &telemetry) = 0;
        
        /**
         * @brief Close connection to the meter interface
         * 
         * @return unsigned int operation error code
         */
        virtual unsigned int close() = 0;
};


#endif //_CHARGE_CONTROLLER_METER_INTERFACE_H