#ifndef _CHARGE_CONTROLLER_RS485_H_
#define _CHARGE_CONTROLLER_RS485_H_

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>

#define RS485_BUFFER_MAX_SIZE 256

/**
 * @brief RS485 Error codes
 */
enum rs485_error_code : unsigned int {
    RS485_OK = 0,
    RS485_ERROR_OPEN ,
    RS485_ERROR_CLOSE
};

/**
 * @brief RS485 Operation codes
 * 
 */
enum rs485_op: unsigned int {
    RS485_OP_READ = 0,
    RS485_OP_WRITE
};

/**
 * @brief Rs485 operation context structure
 */
typedef struct rs485_op_ctx{
    uint8_t id;
    uint8_t function_code;
    uint16_t address;
    uint16_t bytes;
}rs485_op_ctx_t;


/**
 * @brief RS485 class for managing RS485 communication
 * 
 */
class RS485 {

    private:
        /**
         * @brief RX buffer for RS485 communication
         * 
         */
        uint8_t rx_buffer[RS485_BUFFER_MAX_SIZE];

        /**
         * @brief UART device to handle the RS485 communication
         * 
         */
        struct device *uart_device;

        /**
         * @brief Write to an RS485 device
         * 
         * @param ctx Context for the operation
         * @return unsigned int number of bytes written
         */
        unsigned int write(rs485_op_ctx_t ctx);

        /**
         * @brief Read from an RS485 device
         * 
         * @param ctx Context for the operation
         * @return unsigned int number of bytes read
         */
        unsigned int read( rs485_op_ctx_t ctx);
    
    public:

        /**
         * @brief Default constructor for an RS485 object
         * @param uart_device Pointer to the UART device structure
         * 
         */
        RS485(struct device *uart_device);

        /**
         * @brief Open the RS485 connection
         * 
         * @return unsigned int rs485_error_code
         */
        unsigned int open();

        /**
         * @brief This serves as a Transaction function for an master device
         * 
         * @param op  rs485_op READ or WRITE
         * @param ctx  rs485_op_ctx_t Context for the operation
         * @param data_buffer  Buffer for data received during the transaction
         * @param data_length length of data reeived during the transaction
         * @return unsigned int operation error code
         */
        unsigned int transmit(rs485_op op, rs485_op_ctx_t ctx, uint8_t *data_buffer, uint16_t data_length);

        /**
         * @brief Check if data is available to read
         * This is useful for slave devices that wait to be prompted by a master
         * 
         * @return true 
         * @return false 
         */
        bool data_available();

        /**
         * @brief Receive data from RS485
         * 
         * @param data_buffer Buffer to store received data
         * @param data_length Length of data to receive
         * @return unsigned int Number of bytes received
         */
        unsigned int receive(uint8_t *data_buffer, uint16_t data_length);

        /**
         * @brief Close the RS485 connection
         * 
         * @return unsigned_int  rs485_error_code
         */
        unsigned int close();


};


#endif /* _CHARGE_CONTROLLER_RS485_H_ */