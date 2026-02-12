#include <zephyr/logging/log.h>
#include <zephyr/kernel.h>

#include <can_driver.h>

LOG_MODULE_REGISTER(cc_canbus, LOG_LEVEL_DBG);

static void tx_callback(const struct device *dev, int error, void *user_data){
    if (error) {
		LOG_ERR("CAN TX failed (%d)", error);
	} else {
		LOG_INF("CAN TX success");
	}
}

CanBus::CanBus(struct device *can_device) : can_device(can_device) {

}

unsigned int CanBus::open(){

    if (!device_is_ready(this->can_device)) {
		LOG_ERR("CAN device not ready");
		return PHY_ERROR_OPEN;
	}

    int ret = can_start(this->can_device);
	if (ret) {
		LOG_ERR("CAN start failed: %d", ret);
		return PHY_ERROR_OPEN;
	}

    return PHY_OK;
}

unsigned int CanBus::write(uint8_t *data_buffer, uint16_t data_length){

    memcpy(frame->data, data_buffer, data_length);

    int ret = can_send(this->can_device, frame, K_FOREVER, tx_callback, NULL);

    if (ret) {
        LOG_ERR("CAN send failed (%d)", ret);
    }

    return ret;
}

unsigned int CanBus::read(uint8_t *data_buffer, uint16_t data_length){

    return PHY_OK;
}

bool CanBus::rx_available(){

    return true;
}

unsigned int CanBus::close(){

    return PHY_OK;
}

unsigned int CanBus::ioctl(void* data, unsigned int cmd){

    switch(cmd){  
        case CAN_CONFIG_ADD_FILTER:
            return add_filter((can_filter_config_t*) data);
        case CAN_CONFIG_TX_FRAME:
            return update_frame((struct can_frame*) data);
        default:
            return PHY_OK;
    };

    return PHY_ERROR_CONFIG;
}

unsigned int CanBus::add_filter(can_filter_config_t* config){

    int filter_id = can_add_rx_filter(this->can_device,
	                              config->rx_cb,
	                              NULL,
	                              &config->filter);
	if (filter_id < 0) {
		LOG_ERR("Failed to add RX filter (%d)", filter_id);
		return PHY_ERROR_WRITE;
	}

    return PHY_OK;
}

unsigned int CanBus::update_frame(struct can_frame* frame){
    this->frame = frame;
    return PHY_OK;
}


void CanBus::rx_callback(const struct device *dev, struct can_frame *frame, void *user_data){

}