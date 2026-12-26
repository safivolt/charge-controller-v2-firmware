#ifndef _CHARGE_CONTROLLER_CAN_H
#define _CHARGE_CONTROLLER_CAN_H

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/can.h>

#include <phy_interface.h>


enum can_config : unsigned int {
    CAN_CONFIG_ADD_FILTER,
    CAN_CONFIG_TX_FRAME,
};

/**
 * @brief Can receive callback
 * 
 */
typedef void (*can_rx_callback_t)(
    const struct device *dev,
    struct can_frame *frame,
    void *user_data
);

/**
 * @brief Configure CAN filter
 * 
 */
typedef struct can_filter_config {
    struct can_filter filter;
    can_rx_callback_t rx_cb;
}can_filter_config_t;


class CanBus : public PhyInterface {

    private:
        /**
         * @brief Pointer to a CAN device
         * 
         */
        struct device *can_device;

        /**
         * @brief Current frame for can transmit;
         * 
         */
        struct can_frame *frame;

        /**
         * @brief Frames queued for transmission that have not finished yet
         *
         */
        atomic_t tx_pending = ATOMIC_INIT(0);

        /**
         * @brief Last transmit error since the latest write(), 0 if none
         *
         */
        atomic_t tx_error = ATOMIC_INIT(0);

        /**
         * @brief Called by the CAN driver when a frame is acknowledged, fails or is aborted
         *
         * @param user_data CanBus that sent the frame
         */
        static void tx_callback(const struct device *dev, int error, void *user_data);

        /**
         * @brief Add a filter for the CAN Interface
         * 
         * @param filter can_filter details
         * @return unsigned int can_error_code
         */
        unsigned int add_filter(can_filter_config_t* filter);

        /**
         * @brief Update the current can frame info
         * 
         * @param frame CAN data frame
         * @return unsigned int can_error_code
         */
        unsigned int update_frame(struct can_frame* frame);


    public:
        /**
         * @brief Construct a new Can Bus object
         * 
         * @param can_device Pointer to a can device
         */
        CanBus(struct device *can_device);

        /**
         * @brief Open the CAN connection
         * 
         * @return unsigned int can_error_code
         */
        unsigned int open() override;

        /**
         * @brief Write data to UART
         * 
         * @param data_buffer Buffer containing data to write
         * @param data_length Length of data to write
         * @return unsigned int Number of bytes written
         */
        unsigned int write(uint8_t *data_buffer, uint16_t data_length) override;

        /**
         * @brief Wait until every queued frame has been acknowledged by a node on the bus
         *
         * @param timeout_ms maximum time to wait in milliseconds
         * @return unsigned int PHY_OK once sent, PHY_ERROR_WRITE on timeout or failure
         */
        unsigned int wait_tx_complete(uint32_t timeout_ms) override;

        /**
         * @brief Discard every queued frame by restarting the CAN controller
         *
         * @return unsigned int can_error_code
         */
        unsigned int flush_tx();

        /**
         * @brief Read data from CANBUS
         * 
         * @param data_buffer Buffer to store read data
         * @param data_length Length of data to read
         * @return unsigned int Number of bytes read
         */
        unsigned int read(uint8_t *data_buffer, uint16_t data_length) override;

        /**
         * @brief Check if data is available to read
         * 
         * @return true 
         * @return false 
         */
        bool rx_available() override;

        /**
         * @brief Close the CAN connection
         * 
         * @return unsigned int can_error_code
         */
        unsigned int close() override;

        /**
         * @brief Add configuration to the CAN device
         * 
         * @param data 
         * @param cmd 
         * @return unsigned int 
         */
        unsigned int ioctl(void* data, unsigned int cmd);

        /**
         * @brief Receive event callback
         * 
         * @param dev 
         * @param frame 
         * @param user_data 
         */
        static void rx_callback(const struct device *dev, struct can_frame *frame, void *user_data);
 



};


#endif //_CHARGE_CONTROLLER_CAN_H
