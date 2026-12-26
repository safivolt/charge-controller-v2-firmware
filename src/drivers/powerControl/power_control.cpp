#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>

#include <power_control.h>

LOG_MODULE_REGISTER(cc_power_control, LOG_LEVEL_DBG);

PowerControl::PowerControl(const struct device *gpio_device) : gpio_device(gpio_device) {

}

unsigned int PowerControl::check_pin(uint32_t pin) const {

    if(gpio_device == nullptr || !device_is_ready(gpio_device)) {
        LOG_ERR("GPIO device not ready");
        return CC_GPIO_ERROR_NOT_READY;
    }

    /* Every Zephyr GPIO driver config starts with this common structure */
    const struct gpio_driver_config *config =
        static_cast<const struct gpio_driver_config *>(gpio_device->config);

    if(pin >= GPIO_MAX_PINS_PER_PORT || (config->port_pin_mask & BIT(pin)) == 0) {
        LOG_ERR("%s has no pin %u", gpio_device->name, (unsigned int)pin);
        return CC_GPIO_ERROR_INVALID_ARG;
    }

    return CC_GPIO_OK;
}

unsigned int PowerControl::set_pin_state(uint32_t pin, bool state) {

    unsigned int err = check_pin(pin);

    if(err != CC_GPIO_OK) {
        return err;
    }

    /* Sets the direction and the level together, so no separate init is needed */
    int ret = gpio_pin_configure(gpio_device, (gpio_pin_t)pin, state ? GPIO_OUTPUT_HIGH : GPIO_OUTPUT_LOW);

    if(ret != 0) {
        LOG_ERR("Failed to set %s pin %u %s, Error %d", gpio_device->name, (unsigned int)pin,
                state ? "high" : "low", ret);
        return CC_GPIO_ERROR_WRITE;
    }

    return CC_GPIO_OK;
}

unsigned int PowerControl::get_pin_state(uint32_t pin, bool* state) {

    if(state == nullptr) {
        LOG_ERR("State pointer is null");
        return CC_GPIO_ERROR_INVALID_ARG;
    }

    unsigned int err = check_pin(pin);

    if(err != CC_GPIO_OK) {
        return err;
    }

    int ret = gpio_pin_get_raw(gpio_device, (gpio_pin_t)pin);

    if(ret < 0) {
        LOG_ERR("Failed to read %s pin %u, Error %d", gpio_device->name, (unsigned int)pin, ret);
        return CC_GPIO_ERROR_READ;
    }

    *state = (ret != 0);

    return CC_GPIO_OK;
}
