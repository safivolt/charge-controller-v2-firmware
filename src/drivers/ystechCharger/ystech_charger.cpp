#include <zephyr/logging/log.h>
#include <zephyr/drivers/can.h>

#include <config.h>
#include <ystech_charger.h>

#define CHARGER_POLL_INTERVAL_MSEC 500
#define CAN_ID_RX_MSG2 0x18FF50E5

/* Stop command: attempts, and how long each one waits to be acknowledged. The total (5 s)
 * must stay below the charge manager's post-charging timeout */
#define CHARGER_STOP_ATTEMPTS 10
#define CHARGER_STOP_ACK_TIMEOUT_MSEC 500

/* ================= J1939 COMMON ================= */

#define CAN_PRIORITY        6
#define CAN_DP              0

#define CAN_SA_BMS          0xF4
#define CAN_SA_OBC          0xE5

/* ================= TX: BMS → OBC ================= */

#define CAN_PF_CMD          0x06
#define CAN_PS_OBC          CAN_SA_OBC

#define CAN_ID_TX  ( \
	(CAN_PRIORITY << 26) | \
	(CAN_DP       << 24) | \
	(CAN_PF_CMD   << 16) | \
	(CAN_PS_OBC   << 8)  | \
	(CAN_SA_BMS) )

LOG_MODULE_REGISTER(cc_ystech, LOG_LEVEL_DBG);

uint8_t normal_charge_start_command[8] = {0x03, 0x48, 0x01, 0x90, 0x00, 0x00,0x00,0x00}; /* Charge at 84V, 10A */
uint8_t charge_stop_command[8] = {0x03, 0x48, 0x01, 0x90, 0x01, 0x00,0x00,0x00};

static atomic_t work_enabled = ATOMIC_INIT(0);

YstechCharger::YstechCharger(struct device* can_device) : can_interface((struct device*) can_device){

}

unsigned int YstechCharger::open(){

    if(can_interface.open() != PHY_OK){
        LOG_ERR(" Failed to open phy interface");
        return CHARGER_ERROR_OPEN;
    }

    /* Filters stay installed in the CAN driver, which has room for only a few */
    if(initialized){
        return CHARGER_OK;
    }

    const struct can_filter device_filter = {
        .id = CAN_ID_RX_MSG2,
        .mask = CAN_EXT_ID_MASK,
        .flags = CAN_FILTER_IDE,
    };

    can_filter_config_t config = {
        .filter = device_filter,
        .rx_cb = rx_callback
    };

    if(can_interface.ioctl(&config, CAN_CONFIG_ADD_FILTER) != PHY_OK){
        LOG_ERR("Failed to set can filter");
        return CHARGER_ERROR_OPEN;
    }

    k_work_init_delayable(&charger_poll, poll_charger);
    initialized = true;

    return CHARGER_OK;
}


unsigned int YstechCharger::start(){

    /* A stop command that was never acknowledged may still be queued from the last session */
    if(can_interface.flush_tx() != PHY_OK){
        LOG_ERR("Failed to restart CAN before charging");
        return CHARGER_ERROR_START_FAIL;
    }

    atomic_set(&work_enabled, 1);

    int ret = k_work_schedule(&charger_poll, K_MSEC(CHARGER_POLL_INTERVAL_MSEC));
    if (ret < 0) {
        LOG_ERR("Failed to schedule work: %d", ret);
        return CHARGER_ERROR_START_FAIL;
    }

    return CHARGER_OK;
}

unsigned int YstechCharger::ioctl(void* data, unsigned int cmd){

    charger_data_t _data;

    switch(cmd){

        case CHARGER_GET_TELEMETRY:
            _data =  get_telemetry();
            memcpy((charger_data_t*) data, &_data, sizeof(_data));
            return CHARGER_OK;

        default:
            return CHARGER_ERROR_UNKNOWN;
    };

    return CHARGER_OK;
}

unsigned int YstechCharger::stop(){

    atomic_clear(&work_enabled);

    int ret = k_work_cancel_delayable_sync(&charger_poll, NULL);
    if (ret < 0) {
        LOG_ERR("Failed to cancel work: %d", ret);
        return CHARGER_ERROR_STOP_FAIL;
    }

    struct can_frame frame;

    frame.id = CAN_ID_TX;
    frame.dlc = 8;
    frame.flags = CAN_FRAME_IDE;

    if(can_interface.ioctl(&frame, CAN_CONFIG_TX_FRAME) != PHY_OK){
        LOG_WRN("Failed to set can frame");
        return CHARGER_ERROR_STOP_FAIL;
    }

    for(int attempt = 0; attempt < CHARGER_STOP_ATTEMPTS; attempt++){

        /* Discard queued start commands, so that none can reach the charger after the stop */
        if(can_interface.flush_tx() == PHY_OK &&
           can_interface.write(charge_stop_command, sizeof(charge_stop_command)) == PHY_OK){

            if(can_interface.wait_tx_complete(CHARGER_STOP_ACK_TIMEOUT_MSEC) == PHY_OK){
                LOG_INF("Stop command acknowledged");
                return CHARGER_OK;
            }
        }else{
            k_msleep(CHARGER_STOP_ACK_TIMEOUT_MSEC);
        }
    }

    /* The last stop command stays queued: the hardware sends it if the bus comes back */
    LOG_ERR("Stop command not acknowledged after %d attempts", CHARGER_STOP_ATTEMPTS);

    return CHARGER_ERROR_STOP_FAIL;
}

unsigned int YstechCharger::close(){

    /* CAN stays on: stopping it would discard a stop command that is still queued */
    return CHARGER_OK;
}

void YstechCharger::poll_charger(struct k_work *work){

    if (!atomic_get(&work_enabled)) {
        LOG_WRN("Work disabled, not rescheduling");
        return;
    }

    struct can_frame frame = {
        .id = CAN_ID_TX,
        .dlc = 8,
        .flags = CAN_FRAME_IDE,
    };

    if(YstechCharger::get_instance()->can_interface.ioctl(&frame, CAN_CONFIG_TX_FRAME) != PHY_OK){
        LOG_WRN("Failed to set can frame");
    }

    if(YstechCharger::get_instance()->can_interface.write(normal_charge_start_command, sizeof(normal_charge_start_command)) != PHY_OK){
        LOG_WRN("Failed to send can data");
    }

    k_work_schedule(&YstechCharger::get_instance()->charger_poll, K_MSEC(CHARGER_POLL_INTERVAL_MSEC));

}

void YstechCharger::rx_callback(const struct device *dev, struct can_frame *frame, void *user_data){

    /* Logged before the length check, so that short frames are shown too */
    // LOG_WRN("RX frame id=0x%08x dlc=%d", (unsigned int)frame->id, frame->dlc);
    // LOG_HEXDUMP_WRN(frame->data, MIN(can_dlc_to_bytes(frame->dlc), sizeof(frame->data)), "RX payload:");

    if (frame->dlc < 5) {
		LOG_WRN("RX frame too short (dlc=%d)", frame->dlc);
		return;
	}

    /* TODO : Add checking of id of received frame, to help with same callback being used for multiple CAN ID data */

	YstechCharger::get_instance()->charger_telemetry.voltage = ((frame->data[0] << 8) | frame->data[1]) * 0.1f;
	YstechCharger::get_instance()->charger_telemetry.current = ((frame->data[2] << 8) | frame->data[3]) * 0.1f;
	YstechCharger::get_instance()->charger_telemetry.status  = frame->data[4];

    // LOG_DBG("Charger telemetry: voltage=%.1f V current=%.1f A status=0x%02x",
    //         YstechCharger::get_instance()->charger_telemetry.voltage,
    //         YstechCharger::get_instance()->charger_telemetry.current,
    //         YstechCharger::get_instance()->charger_telemetry.status);
}

charger_data_t YstechCharger::get_telemetry() const{

    return charger_telemetry;
}

YstechCharger* YstechCharger::get_instance(){
    static YstechCharger ystech_charger((device*)canbus_slave_can_dev);
    return &ystech_charger;
}

YstechCharger::~YstechCharger(){

}