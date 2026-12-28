#include <zephyr/logging/log.h>
#include <zephyr/kernel.h>

#include <can_driver.h>

LOG_MODULE_REGISTER(cc_canbus, LOG_LEVEL_DBG);

/* Maximum wait for a free TX mailbox. They stay full while no node acknowledges our frames,
 * so waiting forever would block the caller (the charger poll runs on the system workqueue) */
#define CAN_SEND_TIMEOUT_MS 10

/* How often wait_tx_complete() checks for completion */
#define CAN_TX_POLL_INTERVAL_MS 5

/* Usually runs in interrupt context */
void CanBus::tx_callback(const struct device *dev, int error, void *user_data){

    CanBus *bus = static_cast<CanBus*>(user_data);

    if (error) {
        atomic_set(&bus->tx_error, error);
    }
    atomic_dec(&bus->tx_pending);

    if (error) {
		LOG_ERR("CAN TX failed (%d)", error);
	} else {
        //LOG_DBG("CAN TX successful");
    }
}

static const char* can_state_to_str(enum can_state state){

    switch(state){
        case CAN_STATE_ERROR_ACTIVE:
            return "error-active";
        case CAN_STATE_ERROR_WARNING:
            return "error-warning";
        case CAN_STATE_ERROR_PASSIVE:
            return "error-passive";
        case CAN_STATE_BUS_OFF:
            return "bus-off";
        case CAN_STATE_STOPPED:
            return "stopped";
        default:
            return "unknown";
    }
}

/* Runs in interrupt context whenever the controller changes error state */
static void state_change_callback(const struct device *dev, enum can_state state,
                                  struct can_bus_err_cnt err_cnt, void *user_data){

   // LOG_WRN("%s state: %s (tx_err=%d rx_err=%d)", dev->name, can_state_to_str(state),
   //         err_cnt.tx_err_cnt, err_cnt.rx_err_cnt);

#ifdef CONFIG_CAN_STATS
    /* Running totals since can_start(), by error type */
    LOG_WRN("%s error types: ack=%u bit0=%u bit1=%u stuff=%u form=%u crc=%u", dev->name,
            (unsigned int)can_stats_get_ack_errors(dev),
            (unsigned int)can_stats_get_bit0_errors(dev),
            (unsigned int)can_stats_get_bit1_errors(dev),
            (unsigned int)can_stats_get_stuff_errors(dev),
            (unsigned int)can_stats_get_form_errors(dev),
            (unsigned int)can_stats_get_crc_errors(dev));
#endif
}

CanBus::CanBus(struct device *can_device) : can_device(can_device) {

}

unsigned int CanBus::open(){

    if (!device_is_ready(this->can_device)) {
		LOG_ERR("CAN device not ready");
		return PHY_ERROR_OPEN;
	}

    can_set_state_change_callback(this->can_device, state_change_callback, NULL);

    /* Already started is fine: the charger's CAN stays on between sessions */
    int ret = can_start(this->can_device);
	if (ret && ret != -EALREADY) {
		LOG_ERR("CAN start failed on %s: %d", this->can_device->name, ret);
		return PHY_ERROR_OPEN;
	}

    return PHY_OK;
}

unsigned int CanBus::write(uint8_t *data_buffer, uint16_t data_length){

    memcpy(frame->data, data_buffer, data_length);

    /* Counted before sending: the callback can run before can_send() returns */
    atomic_clear(&tx_error);
    atomic_inc(&tx_pending);

    int ret = can_send(this->can_device, frame, K_MSEC(CAN_SEND_TIMEOUT_MS), tx_callback, this);

    if (ret) {
        atomic_dec(&tx_pending); /* not queued, so no callback will follow */
        LOG_ERR("CAN send failed (%d)", ret);
    }

    return ret;
}

unsigned int CanBus::wait_tx_complete(uint32_t timeout_ms){

    const int64_t deadline = k_uptime_get() + timeout_ms;

    while(atomic_get(&tx_pending) > 0){

        if(k_uptime_get() >= deadline){
            return PHY_ERROR_WRITE;
        }

        k_msleep(CAN_TX_POLL_INTERVAL_MS);
    }

    return atomic_get(&tx_error) == 0 ? PHY_OK : PHY_ERROR_WRITE;
}

unsigned int CanBus::flush_tx(){

    /* Stopping the controller aborts the frames in its mailboxes; RX filters stay installed */
    unsigned int ret = close();

    if(ret != PHY_OK){
        return ret;
    }

    atomic_clear(&tx_pending);

    return open();
}

unsigned int CanBus::read(uint8_t *data_buffer, uint16_t data_length){

    return PHY_OK;
}

bool CanBus::rx_available(){

    return true;
}

unsigned int CanBus::close(){

    /* Stops the controller; if the node has a "phys" transceiver, the driver also disables it */
    int ret = can_stop(this->can_device);
    if (ret && ret != -EALREADY) {
        LOG_ERR("CAN stop failed on %s: %d", this->can_device->name, ret);
        return PHY_ERROR_CLOSE;
    }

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