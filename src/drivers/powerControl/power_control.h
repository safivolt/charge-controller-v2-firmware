#ifndef _CHARGE_CONTROLLER_POWER_CONTROL_H_
#define _CHARGE_CONTROLLER_POWER_CONTROL_H_

#include <gpio_interface.h>
#include <zephyr/device.h>

/**
 * @brief Power Control driver
 * 
 * States are the physical pin levels: devicetree flags such as GPIO_ACTIVE_LOW are not applied.
 */
class PowerControl : public GPIOInterface {

    private:

        /**
         * @brief Pointer to the GPIO port device structure
         */
        const struct device *gpio_device;

        /**
         * @brief Check that the port is ready and that it has the given pin
         * 
         * @param pin GPIO pin number
         * @return unsigned int cc_gpio_error_code
         */
        unsigned int check_pin(uint32_t pin) const;

    public:

        /**
         * @brief Construct a new PowerControl object
         * 
         * @param gpio_device GPIO port device, e.g. DEVICE_DT_GET(DT_NODELABEL(gpiob))
         */
        PowerControl(const struct device *gpio_device);

        /**
         * @brief Configure a pin as an output and drive it high or low
         * 
         * @param pin GPIO pin number within the port
         * @param state true for high, false for low
         * @return unsigned int cc_gpio_error_code
         */
        unsigned int set_pin_state(uint32_t pin, bool state) override;

        /**
         * @brief Read the level of a pin, without changing its configuration
         * 
         * @param pin GPIO pin number within the port
         * @param state pointer to store the state of the pin (true for high, false for low)
         * @return unsigned int cc_gpio_error_code
         */
        unsigned int get_pin_state(uint32_t pin, bool* state) override;
};


#endif /* _CHARGE_CONTROLLER_POWER_CONTROL_H_ */