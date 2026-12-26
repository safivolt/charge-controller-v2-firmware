#ifndef _CHARGE_CONTROLLER_PHY_INTERFACE_H_
#define _CHARGE_CONTROLLER_PHY_INTERFACE_H_

#include <stdint.h>

enum phy_error_code : unsigned int {
    PHY_OK = 0,
    PHY_ERROR_OPEN ,
    PHY_ERROR_CLOSE ,
    PHY_ERROR_READ ,
    PHY_ERROR_WRITE,
    PHY_ERROR_CONFIG
};

/**
 * @brief Interface for physical layer drivers
 * 
 */
class PhyInterface {

    public:
        /**
         * @brief Open a connection to the physical layer device
         * 
         * @return unsigned int negative error code on failure, 0 on success
         */
        virtual unsigned int open() = 0;

        /**
         * @brief write data to the physical layer device
         * 
         * @param data_buffer data to write
         * @param data_length length of data to write
         * @return unsigned int negative error code on failure, number of bytes written on success
         */
        virtual unsigned int write(uint8_t *data_buffer, uint16_t data_length) = 0;

        /**
         * @brief read data from the pysical layer device
         * 
         * @param data_buffer data buffer to store read data
         * @param data_length size of data buffer
         * @return unsigned int negative error code on failure, number of bytes read on success
         */
        virtual unsigned int read(uint8_t *data_buffer, uint16_t data_length) = 0;

        /**
         * @brief Pass configuration information to your phy devce
         * 
         * @param data configuration data
         * @param cmd config_type
         */
        virtual unsigned int ioctl(void* data, unsigned int cmd){ return 0;}

        /**
         * @brief Wait until all written data has physically left the device
         * 
         * @param timeout_ms maximum time to wait in milliseconds
         * @return unsigned int PHY_OK once sent, PHY_ERROR_WRITE on timeout or failure
         */
        virtual unsigned int wait_tx_complete(uint32_t timeout_ms){ return PHY_OK;}

        /**
         * @brief Get the number of received bytes waiting to be read
         * 
         * @return unsigned int number of bytes, 0 if none or not supported
         */
        virtual unsigned int rx_count(){ return 0;}

        /**
         * @brief Check if data is available to read
         * 
         * @return true 
         * @return false 
         */
        virtual bool rx_available() = 0;

        /**
         * @brief Close the connection to the physical layer device
         * 
         * @return unsigned int negative error code on failure, 0 on success
         */
        virtual unsigned int close() = 0;


};

#endif /* _CHARGE_CONTROLLER_PHY_INTERFACE_H_ */