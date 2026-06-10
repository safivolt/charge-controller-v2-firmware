#ifndef INC_MOCK_TYPE6_H_
#define INC_MOCK_TYPE6_H_

#include <string.h>
#include <stdio.h>
#include "uart.h"
#include "battery_interface.h"
#include "bms_sae_pgn_spn_def.h"
#include "bms_sae_pgn_spn_utils.h"
#include "config.h"
#include "slcan_utils.h"
#include "sae_j1939_engine.h"

class MockType6BMS: public BatteryInterface {

    private:
        

        /**
         * @brief Get the battery serial object
         * 
         * @param buffer stores the serial
         * @param size length of the buffer
         * @return unsigned int operation status
         */
        unsigned int get_battery_serial(char* buffer, uint8_t size);

    public:
        Uart uart_interface;
        battery_info_t bms_info;
        battery_telemetry_t battery_telemetry;
        can_dev_t sae_j1939_dev;

        MockType6BMS(const struct device *uart_dev);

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
         * @brief Get the singleton instance object
         * 
         * @return MockType6BMS* Default instance
         */
        static MockType6BMS* get_instance();

        // void open_sae_cb_delay(uint8_t delay_ms);
        // void open_sae_cb_send(uint32_t ID, uint8_t DLC, uint8_t data[]);
        // void open_sae_cb_read(uint32_t* ID, uint8_t data[], bool* is_new_data);
};

#endif /* INC_MOCK_TYPE6_H_ */