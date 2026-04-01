#ifndef _CHARGE_CONTROLLER_MOCK_BATTERY_INTERFACE_H
#define _CHARGE_CONTROLLER_MOCK_BATTERY_INTERFACE_H

#include <zephyr/kernel.h>

#include <battery_interface.h>


class MockBatteryInterface : public BatteryInterface {

    private:
        /* store bms information */
        battery_info _mock_bms_info;

        /**
         * @brief Default constructor
         */
        MockBatteryInterface();

    protected:
        /**
         * @brief handles updating the charger SOC every 30 seconds
         * 
         */
        struct k_work_delayable data_updater;

        /* Store bms telemetry information */
        battery_telemetry_t _mock_bms_telemetry;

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
         * @brief handler to poll the charger at set interval;
         * 
         */
        static void update_telemetry(struct k_work *work);

        /**
         * @brief Destroy the Mock Battery Interface object
         */
        ~MockBatteryInterface();

        /**
         * @brief Get default instance of the MockBatteryInterface
         * 
         * @return MockBatteryInterface* default MockBatteryInterface instance
         */
        static MockBatteryInterface* get_instance();

};



#endif //_CHARGE_CONTROLLER_MOCK_BATTERY_INTERFACE_H