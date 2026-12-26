#ifndef _CHARGE_CONTROLLER_MODBUS_H_
#define _CHARGE_CONTROLLER_MODBUS_H_

#include <zephyr/kernel.h>
#include <zephyr/device.h>

#include <phy_interface.h>
#include <power_control.h>

/**
 * @brief Modbus Error codes
 */
enum modbus_error_code : unsigned int {
    MODBUS_OK = 0,
    MODBUS_ERROR_INIT,
    MODBUS_ERROR_OPEN,
    MODBUS_ERROR_CLOSE,
    MODBUS_ERROR_WRITE,
    MODBUS_ERROR_READ,
    MODBUS_ERROR_DATA_NOT_FOUND,
    MODBUS_ERROR_RESOURCE_BUSY,
    MODBUS_ERROR_BUFFER_OVERFLOW,
    MODBUS_ERROR_CRC_FAIL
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
 * @brief Modbus operation response
 * Stores the size of the returned data and the data bytes
 */
typedef struct modbus_op_resp{
    uint8_t size;
    uint8_t data[256];
}modbus_op_resp_t;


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

        /**
         * @brief RS485 driver enable (DE) control, nullptr if not used, and its pin number
         * 
         */
        PowerControl *de_ctrl;
        uint32_t de_pin;

        /**
         * @brief RS485 receiver enable (RE) control, nullptr if not used, and its pin number
         * 
         */
        PowerControl *re_ctrl;
        uint32_t re_pin;

        /**
         * @brief Switch the RS485 transceiver to transmit (DE high, RE high)
         * 
         * @return unsigned int operation error code
         */
        unsigned int set_transmit_mode();

        /**
         * @brief Switch the RS485 transceiver to receive (DE low, RE low)
         * 
         * @return unsigned int operation error code
         */
        unsigned int set_receive_mode();

        
    public:

        /**
         * @brief Default constructor for an Modbus object
         * @param phy_device Pointer to the physical device structure
         * @param mode modbus mode (MASTER or SLAVE)
         * @param de_ctrl control for the RS485 driver enable pin, nullptr if not used
         * @param de_pin driver enable pin number within its port
         * @param re_ctrl control for the RS485 receiver enable pin, nullptr if not used
         * @param re_pin receiver enable pin number within its port
         * 
         * Both pins are driven high to transmit and low to receive (RE is active low on
         * the transceiver). The control objects must outlive this object.
         */
        Modbus(PhyInterface *phy_interface, modbus_mode mode,
               PowerControl *de_ctrl = nullptr, uint32_t de_pin = 0,
               PowerControl *re_ctrl = nullptr, uint32_t re_pin = 0);


        /**
         * @brief Initialize the Modbus interface
         * 
         * @return unsigned int operation error code
         */
        unsigned int init();

        /**
         * @brief This serves as a Transaction function for a master device
         * 
         * @param ctx  modbus_op_ctx_t Context for the operation
         * @param resp modbus operation response
         * @return unsigned int operation error code
         */
        unsigned int execute_transaction(modbus_op_ctx_t ctx, modbus_op_resp_t &resp);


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

