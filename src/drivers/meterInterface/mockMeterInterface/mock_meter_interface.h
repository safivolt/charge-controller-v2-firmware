#ifndef _CHARGE_CONTROLLER_MOCK_METER_INTERFACE_H
#define _CHARGE_CONTROLLER_MOCK_METER_INTERFACE_H

#include <zephyr/kernel.h>

#include <meter_interface.h>


class MockMeterInterface : public MeterInterface {

    private:
        /**
         * @brief Construct a new Mock Meter Interface object
         * 
         */
        MockMeterInterface();

    protected:
        /* Handles updating meter readings */
        struct k_work_delayable data_updater;

        /* Store meter telemetry data */
        meter_telemetry_t _mock_meter_telemetry;

        /* Store the time when the meter started */
        int64_t _meter_start_time;

    public:
        /**
         * @brief Open a connection to the meter interface
         * 
         * @return unsigned int operation error code
         */
        unsigned int open();

        /**
         * @brief Get the current meter telemetry
         * 
         * @param telemetry variable to store telemetry
         * @return unsigned int operation error code
         */
        unsigned int get_telemetry(meter_telemetry_t &telemetry);
        
        /**
         * @brief Close connection to the meter interface
         * 
         * @return unsigned int operation error code
         */
        unsigned int close();

        /**
         * @brief handler to poll the meter at set interval;
         * 
         */
        static void update_telemetry(struct k_work *work);

        /**
         * @brief Destroy the Mock Meter Interface object
         * 
         */
        ~MockMeterInterface();

        /**
         * @brief Get the instance object
         * 
         * @return MockMeterInterface* default instance of MockMeterInterface
         */
        static MockMeterInterface* get_instance();

};

#endif //_CHARGE_CONTROLLER_MOCK_METER_INTERFACE_H