#ifndef  _CHARGE_CONTROLLER_UART_H
#define  _CHARGE_CONTROLLER_UART_H

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>

#include <phy_interface.h>

#define UART_BUFFER_MAX_SIZE 256


class Uart  : public PhyInterface {

    private:

        /** 
         * @brief Pointer to the UART device structure
         */
        struct device *uart_device; 


         /**
         * @brief RX buffer for UART communication
         * 
         */
        uint8_t rx_buffer[UART_BUFFER_MAX_SIZE];

        /**
         * @brief Index to track the position in the RX buffer
         * 
         */
        uint8_t rx_buffer_index = 0;


        /**
         * @brief Clear the contents of the RX buffer
         * 
         */
        void clear_rx_buffer();



    public:
       
         /**
         * @brief Construct a new Uart object
         * 
         * @param uart_device Pointer to the UART device structure
         */
        Uart(struct device *uart_device);

        /**
         * @brief Open the UART connection
         * 
         * @return unsigned int uart_error_code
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
         * @brief Read data from UART
         * 
         * @param data_buffer Buffer to store read data
         * @param data_length Length of data to read
         * @return unsigned int Number of bytes read
         */
        unsigned int read(uint8_t *data_buffer, uint16_t data_length) override;

        /**
         * @brief Wait until the last written byte, including its stop bit, has been sent
         * 
         * @param timeout_ms maximum time to wait in milliseconds
         * @return unsigned int PHY_OK once sent, PHY_ERROR_WRITE on timeout or failure
         */
        unsigned int wait_tx_complete(uint32_t timeout_ms) override;

        /**
         * @brief Get the number of received bytes waiting to be read
         * 
         * @return unsigned int number of bytes
         */
        unsigned int rx_count() override;

        /**
         * @brief Check if data is available to read
         * 
         * @return true 
         * @return false 
         */
        bool rx_available() override;

        /**
         * @brief Close the UART connection
         * 
         * @return unsigned int uart_error_code
         */
        unsigned int close() override;

        /**
         * @brief UART interrupt callback function
         * 
         * @param dev Pointer to the UART device structure
         * @param user_data User data pointer (not used)
         */
        static void serial_cb(const struct device *dev, void *user_data);

};


#endif /* _CHARGE_CONTROLLER_UART_H */
