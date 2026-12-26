#ifndef _CHARGE_CONTROLLER_SAFIVOLT_INTEGRATION_MODULE_H
#define _CHARGE_CONTROLLER_SAFIVOLT_INTEGRATION_MODULE_H

#include <battery_interface.h>
#include <can_driver.h>

/**
 * @brief Error codes for the SIM
 * 
 */
enum sim_errors : unsigned int {
    SIM_OK,
    SIM_ERROR_NOT_FOUND,
    SIM_ERROR_INIT,
    SIM_ERROR_READ
};

/**
 * @brief configuration commands for the SIM
 * 
 */
enum sim_configs : unsigned int {
    SIM_GET_SERIAL,
};

typedef struct {
    uint32_t serial_number;
    uint8_t command_set_version;
} sim_info_t;

/**
 * @brief Unscaled telemetry values as received over CAN
 *
 */
typedef struct {
    uint16_t voltage;
    int16_t current;
    uint8_t current_dir;
    int16_t cell_temp;
    int16_t pack_temp;
    uint8_t soc;
    uint8_t soh;
    uint8_t warning;
    uint8_t protection;
    uint8_t fault;
} sim_raw_telemetry_t;

class SIM : public BatteryInterface {

    private:
    
        /**
         * @brief Construct a new SIM object
         * 
         * @param can_dev CAN device to be used for communication
         */
        SIM(const struct device* can_dev);

        /**
         * @brief Variable to store the bms info
         * 
         */
        battery_telemetry_t sim_telemetry;

        /**
         * @brief Variable to store the sim info
         * 
         */
        sim_info_t sim_info;

        /**
         * @brief Get the sim serial number over CAN
         * @return unsigned int operation status
         */
        unsigned int request_sim_serial();

        /**
         * @brief Get the sim telemetry data over CAN
         * @return unsigned int operation status
         */
        unsigned int request_sim_telemetry();

        /**
         * @brief CAN interface to handle communication with the SIM    
         * 
         */
        CanBus can_interface;

        /**
         * @brief Variable to store the transaction status (set from the CAN RX callback)
         *
         */
        volatile bool transaction_status = false;

        /**
         * @brief Latest raw telemetry values (set from the CAN RX callback)
         *
         */
        sim_raw_telemetry_t sim_raw = {};

        /**
         * @brief Bitmask of telemetry frames received since the last request (set from the CAN RX callback)
         *
         */
        volatile uint8_t sim_frames_received = 0;

        /**
         * @brief Store the values of one telemetry response frame
         *
         * @param data 8 byte frame payload
         */
        void parse_telemetry_frame(const uint8_t *data);

        /**
         * @brief Scale raw telemetry values and store them in sim_telemetry
         *
         * @param raw unscaled telemetry values
         */
        void update_sim_telemetry(const sim_raw_telemetry_t &raw);
      
    public:
        /**
         * @brief Initialize the SIM interface
         * 
         * @return unsigned int operation status
         */
        unsigned int init() override;

        /**
         * @brief Read telemetry data from a SIM
         * 
         * @param telemetry stores telemetry data retreived from the SIM
         * @return unsigned int operation status
         */
        unsigned int read(battery_telemetry_t &telemetry) override;

        /**
         * @brief Write configurations to a SIM
         * 
         * @param config configurations to write to the SIM
         * @return unsigned int operation status
         */
        unsigned int write(battery_config_t config) override;

        /**
         * @brief perform a configuration operation to a SIM
         * 
         * @param data data to be used for configuration
         * @param cmd config type
         * @return unsigned int 
         */
        unsigned int ioctl(void* data, unsigned int cmd) override;

        /**
         * @brief Close connection to a SIM interface
         * 
         * @return unsigned int operation status
         */
        unsigned int close() override;

        /**
         * @brief Set the SIM info
         * 
         * @param serial_number SIM serial number
         * @param command_set_version CommandSet version supported by the BMS
         * @return unsigned int operation status
         */
        unsigned int set_sim_info(unsigned int serial_number, uint8_t command_set_version);

        /**
         * @brief Set the transaction status object
         * 
         * @param status set the transaction status to true or false
         * @return unsigned int 
         */
        unsigned int set_transaction_status(bool status);

        /**
         * @brief Get the transaction status object
         * 
         * @return bool transaction status
         */
        bool get_transaction_status() const;

        /**
         * @brief Callback to receive the SIM serial number over CAN
         * 
         * @param dev CAN device
         * @param frame received CAN frame
         * @param user_data user data passed to the callback
         */
        static void rx_sim_callback(const struct device *dev, struct can_frame *frame, void *user_data);

        /**
         * @brief Get the instance object
         * 
         * @return SIM* default instance of SIM
         */
        static SIM* get_instance();

};

#endif //_CHARGE_CONTROLLER_SAFIVOLT_INTEGRATION_MODULE_H