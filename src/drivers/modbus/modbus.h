#ifndef _CHARGE_CONTROLLER_MODBUS_H_
#define _CHARGE_CONTROLLER_MODBUS_H_

#include <zephyr/kernel.h>
#include <zephyr/device.h>

#include <uart.h>

/**
 * @brief Modbus Error codes
 */
enum modbus_error_code : unsigned int {
    MODBUS_OK = 0,
    MODBUS_ERROR_OPEN,
    MODBUS_ERROR_CLOSE,
    MODBUS_ERROR_WRITE,
    MODBUS_ERROR_READ,
    MODBUS_ERROR_DATA_NOT_FOUND
};


/**
 * @brief The Modbus interface can operate in master or slave mode
 * 
 */
enum modbus_mode: unsigned int {
    MODBUS_MODE_MASTER = 0,
    MODBUS_MODE_SLAVE
};

/**
 * @brief Modbus operation context structure
 */
typedef struct modbus_op_ctx{
    uint8_t id;
    uint8_t function_code;
    uint16_t address;
    uint16_t bytes;
}modbus_op_ctx_t;


/**
 * @brief RS485 class for managing RS485 communication
 * 
 */
class Modbus {


    private:
        /**
         * @brief physical interface for modbus communication
         * 
         */
        PhyInterface *phy_interface;

        /**
         * @brief Mutex to handle the modbus resource
         * 
         */
        struct k_mutex modbus_mutex;

    
    public:

        /**
         * @brief Default constructor for an Modbus object
         * @param uart_device Pointer to the UART device structure
         * @param mode modbus mode (MASTER or SLAVE)
         * 
         */
        Modbus(struct device *uart_device, modbus_mode mode);

        /**
         * @brief This serves as a Transaction function for an master device
         * 
         * @param ctx  modbus_op_ctx_t Context for the operation
         * @param data_buffer  Buffer for data received during the transaction
         * @param data_length length of data reeived during the transaction
         * @return unsigned int operation error code
         */
        unsigned int execute_transaction(modbus_op_ctx_t ctx, uint8_t *data_buffer, uint16_t data_length);


        /**
         * @brief Receive data from Modbus, Mostly useful for slave devices
         * 
         * @param data_buffer Buffer to store received data
         * @param data_length Length of data to receive
         * @return unsigned int Number of bytes received
         */
        unsigned int receive(uint8_t *data_buffer, uint16_t data_length);

        /**
         * @brief Destroy the Modbus object
         * 
         */
        ~Modbus();

};


#endif /* _CHARGE_CONTROLLER_MODBUS_H_ */