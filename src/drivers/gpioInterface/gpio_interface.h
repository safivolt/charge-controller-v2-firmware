#ifndef _CHARGE_CONTROLLER_GPIO_INTERFACE_H_
#define _CHARGE_CONTROLLER_GPIO_INTERFACE_H_

#include <stdint.h>

#include <zephyr/device.h>

/**
 * @brief GPIO error codes
 */
enum cc_gpio_error_code : unsigned int {
    CC_GPIO_OK = 0,
    CC_GPIO_ERROR_NOT_READY,
    CC_GPIO_ERROR_INVALID_ARG,
    CC_GPIO_ERROR_READ,
    CC_GPIO_ERROR_WRITE
};

/**
 * @brief Interface for GPIO drivers
 * 
 */
class GPIOInterface {

    public:
        /**
         * @brief Set the state of a GPIO pin
         * 
         * @param pin GPIO pin number
         * @param state true for high, false for low
         * @return unsigned int cc_gpio_error_code, CC_GPIO_OK on success
         */
        virtual unsigned int set_pin_state(uint32_t pin, bool state) = 0;

        /**
         * @brief Get the state of a GPIO pin
         * 
         * @param pin GPIO pin number
         * @param state pointer to store the state of the pin (true for high, false for low)
         * @return unsigned int cc_gpio_error_code, CC_GPIO_OK on success
         */
        virtual unsigned int get_pin_state(uint32_t pin, bool* state) = 0;
};

#endif