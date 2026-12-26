#include <stdio.h>

#include <zephyr/logging/log.h>
#include <zephyr/drivers/can.h>
#include <zephyr/sys/byteorder.h>

#include <SIM.h>
#include <config.h>

LOG_MODULE_REGISTER(cc_sim, LOG_LEVEL_DBG);

#define SIM_BROADCAST_CANID (0x00 | (0X07 << 5))
#define SIM_BROADCAST_RESPONSE_CANID (0x02 | (0X07 << 5))
#define SIM_REQUEST_DATA_CANID (0x03 | (0X07 << 5))
#define SIM_RESPONSE_DATA_CANID (0x01 | (0X07 << 5))

#define SIM_FRAME_SOURCE_BMS 0x01

uint8_t sim_read_serial_command[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00};
uint8_t sim_read_telemetry_command[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

/* Maximum time to wait for the SIM serial response, and how often to check for it */
#define SIM_SERIAL_TIMEOUT_MS 200
#define SIM_SERIAL_POLL_INTERVAL_MS 10

/* Maximum time to wait for the telemetry response frames, and how often to check for them */
#define SIM_TELEMETRY_TIMEOUT_MS 1000
#define SIM_TELEMETRY_POLL_INTERVAL_MS 10

/* Telemetry response payload types (byte 0) */
#define SIM_PAYLOAD_VOLTAGE_CURRENT 0x00
#define SIM_PAYLOAD_BMS_TEMP 0x05
#define SIM_PAYLOAD_VERSION 0x08
#define SIM_PAYLOAD_STATUS 0x09
#define SIM_PAYLOAD_PACK_TEMP 0x0a
#define SIM_PAYLOAD_FLAGS 0x0b
#define SIM_PAYLOAD_CELL_VOLTAGE_FIRST 0x0e
#define SIM_PAYLOAD_CELL_VOLTAGE_LAST (0x0e + 25)
#define SIM_PAYLOAD_SERIAL 0xff

/* Telemetry frames received since the last request */
#define SIM_FRAME_VOLTAGE_CURRENT BIT(0)
#define SIM_FRAME_PACK_TEMP BIT(1)
#define SIM_FRAME_STATUS BIT(2)
#define SIM_FRAME_FLAGS BIT(3)
#define SIM_FRAMES_REQUIRED (SIM_FRAME_VOLTAGE_CURRENT | SIM_FRAME_PACK_TEMP | \
                             SIM_FRAME_STATUS | SIM_FRAME_FLAGS)

/* TODO: confirm against the SIM protocol document. Assumed to match the Ecobodaa BMS */
#define SIM_VOLTAGE_SCALE 0.1 /* V per bit */
#define SIM_CURRENT_SCALE 0.1 /* A per bit */
#define SIM_TEMP_SCALE 0.1     /* degC per bit */


SIM::SIM(const struct device* can_dev) : can_interface((struct device*) can_dev){

}

unsigned int SIM::init(){

    struct can_filter device_filter;
    can_filter_config_t config;

    if(can_interface.open() != PHY_OK){
        LOG_ERR("Failed to open phy interface");
        return BATT_ERROR_INIT;
    }

    device_filter = {
        .id = 0,
        .mask = 0,  /* no ID bits compared: accept every standard frame */
        .flags = 0, /* standard (11-bit) ID */
    };

    config = {
        .filter = device_filter,
        .rx_cb = rx_sim_callback,
    };

    /* Filters stay installed when CAN is stopped, so add each one only once across init() retries */
    static bool std_filter_added = false;
    static bool ext_filter_added = false;

    if(!std_filter_added){
        if(can_interface.ioctl(&config, CAN_CONFIG_ADD_FILTER) != PHY_OK){
            LOG_ERR("Failed to set can filter");
            close();
            return BATT_ERROR_INIT;
        }
        std_filter_added = true;
    }

    /* Bring-up: a filter matches only one ID type, so also accept extended (29-bit) frames */
    config.filter.flags = CAN_FILTER_IDE;

    if(!ext_filter_added){
        if(can_interface.ioctl(&config, CAN_CONFIG_ADD_FILTER) != PHY_OK){
            LOG_ERR("Failed to set extended can filter");
            close();
            return BATT_ERROR_INIT;
        }
        ext_filter_added = true;
    }

    if(request_sim_serial() != BATT_OK){
        LOG_ERR("Failed to get SIM serial");
        close();
        return BATT_ERROR_INIT;
    }

    /* Wait for the SIM serial number to be received over CAN */
    int64_t wait_start = k_uptime_get();

    while(!get_transaction_status()){

        if((k_uptime_get() - wait_start) >= SIM_SERIAL_TIMEOUT_MS){
            LOG_DBG("No SIM serial response within %d ms, battery controller will execute retry", SIM_SERIAL_TIMEOUT_MS);
            close(); /* stop CAN so that init() can be retried */
            return BATT_ERROR_INIT;
        }

        k_msleep(SIM_SERIAL_POLL_INTERVAL_MS);
    }

    /* battery_info_t stores the serial and model as text */
    snprintf(sim_telemetry.info.serial, sizeof(sim_telemetry.info.serial), "%08X",
             (unsigned int)sim_info.serial_number);
    snprintf(sim_telemetry.info.model, sizeof(sim_telemetry.info.model), "%u",
             (unsigned int)sim_info.command_set_version);

    return BATT_OK;
}

/* Bring-up diagnostic: log the CAN error counters whenever they change */
static void sim_log_can_errors(){

    static struct can_bus_err_cnt last = {0, 0};
    struct can_bus_err_cnt now;
    enum can_state state;

    if(can_get_state(sim_can_dev, &state, &now) != 0){
        return;
    }

    if(now.tx_err_cnt != last.tx_err_cnt || now.rx_err_cnt != last.rx_err_cnt){
        LOG_WRN("SIM CAN errors: tx_err=%d rx_err=%d state=%d",
                now.tx_err_cnt, now.rx_err_cnt, (int)state);
#ifdef CONFIG_CAN_STATS
        LOG_WRN("  totals: ack=%u bit0=%u bit1=%u stuff=%u form=%u crc=%u overrun=%u",
                (unsigned int)can_stats_get_ack_errors(sim_can_dev),
                (unsigned int)can_stats_get_bit0_errors(sim_can_dev),
                (unsigned int)can_stats_get_bit1_errors(sim_can_dev),
                (unsigned int)can_stats_get_stuff_errors(sim_can_dev),
                (unsigned int)can_stats_get_form_errors(sim_can_dev),
                (unsigned int)can_stats_get_crc_errors(sim_can_dev),
                (unsigned int)can_stats_get_rx_overruns(sim_can_dev));
#endif
        last = now;
    }
}

unsigned int SIM::read(battery_telemetry_t &telemetry){

   //sim_log_can_errors();
   if(request_sim_telemetry() != BATT_OK){
        LOG_ERR("Failed to request SIM telemetry");
        return BATT_ERROR_READ;
    }

    telemetry = sim_telemetry;

    return BATT_OK;
}

unsigned int SIM::write(battery_config_t config){

    return BATT_OK;
}

unsigned int SIM::ioctl(void* data, unsigned int cmd){

    switch(cmd){

        case SIM_GET_SERIAL:
            return request_sim_serial();

        default:
            return BATT_ERROR_READ;
    };

    return BATT_OK;
}

unsigned int SIM::close(){

    unsigned int ret = BATT_OK;

    if(can_interface.close() != PHY_OK){
        LOG_ERR("Failed to close phy interface");
        ret = BATT_ERROR_INIT;
    }

    return ret;
}

unsigned int SIM::request_sim_serial(){

    struct can_frame frame = {
        .id = SIM_BROADCAST_CANID,
        .dlc = 8,
        .flags = 0, /* standard (11-bit) ID */
    };

    if(can_interface.ioctl(&frame, CAN_CONFIG_TX_FRAME) != PHY_OK){
        LOG_ERR("Failed to set can frame");
        return BATT_ERROR_READ;
    }

    if(set_transaction_status(false) != BATT_OK){
        LOG_ERR("Failed to set transaction status");
        return BATT_ERROR_READ;
    }

    if(can_interface.write(sim_read_serial_command, sizeof(sim_read_serial_command)) != PHY_OK){
        LOG_ERR("Failed to send can data");
        return BATT_ERROR_READ;
    }

    return BATT_OK;
}

unsigned int SIM::request_sim_telemetry(){

    struct can_frame frame = {
        .id = SIM_REQUEST_DATA_CANID,
        .dlc = 8,
        .flags = 0, /* standard (11-bit) ID */
    };

    if(can_interface.ioctl(&frame, CAN_CONFIG_TX_FRAME) != PHY_OK){
        LOG_ERR("Failed to set can frame");
        return BATT_ERROR_READ;
    }

    /* Forget the frames of the previous response */
    sim_frames_received = 0;

    /* Bytes 1-4 : SIM serial number (most significant byte first, as in the serial response) */
    sim_read_telemetry_command[1] = (uint8_t)(sim_info.serial_number >> 24);
    sim_read_telemetry_command[2] = (uint8_t)(sim_info.serial_number >> 16);
    sim_read_telemetry_command[3] = (uint8_t)(sim_info.serial_number >> 8);
    sim_read_telemetry_command[4] = (uint8_t)(sim_info.serial_number);

    LOG_DBG("Requesting SIM telemetry for serial %08X", (unsigned int)sim_info.serial_number);

    if(can_interface.write(sim_read_telemetry_command, sizeof(sim_read_telemetry_command)) != PHY_OK){
        LOG_ERR("Failed to send can data");
        return BATT_ERROR_READ;
    }

    return BATT_OK;
}

void SIM::rx_sim_callback(const struct device *dev, struct can_frame *frame, void *user_data){

    // LOG_DBG("RX frame id=0x%x (%s%s) dlc=%d", frame->id,
    //         (frame->flags & CAN_FRAME_IDE) ? "ext" : "std",
    //         (frame->flags & CAN_FRAME_RTR) ? ", rtr" : "", frame->dlc);
    // LOG_HEXDUMP_INF(frame->data, sizeof(frame->data), "RX data");

    switch(frame->id){

        case SIM_BROADCAST_RESPONSE_CANID: {

            if(frame->dlc < 8){
                LOG_WRN("RX frame too short (dlc=%d)", frame->dlc);
                return;
            }

            /* Byte 0 : 0x01 -> frame originates from the BMS */
            if(frame->data[0] != SIM_FRAME_SOURCE_BMS){
                LOG_WRN("Unexpected frame source (0x%02x)", frame->data[0]);
                return;
            }

            SIM* sim = SIM::get_instance();

            /* Bytes 1-4 : BMS serial number (SN1 is the most significant byte) */
            uint32_t serial_number = ((uint32_t)frame->data[1] << 24) |
                                 ((uint32_t)frame->data[2] << 16) |
                                 ((uint32_t)frame->data[3] << 8)  |
                                 ((uint32_t)frame->data[4]);

            /* Byte 6 : CommandSet version supported by the BMS */
            uint8_t command_set_version = frame->data[6];

            if(sim->set_sim_info(serial_number, command_set_version) != BATT_OK){
                LOG_ERR("Failed to set SIM info");
                return;
            }

            if(sim->set_transaction_status(true) != BATT_OK){
                LOG_ERR("Failed to set transaction status");
                return;
            }

            break;
        }

        case SIM_RESPONSE_DATA_CANID: {

            if(frame->dlc < 8){
                LOG_WRN("RX frame too short (dlc=%d)", frame->dlc);
                return;
            }

            SIM::get_instance()->parse_telemetry_frame(frame->data);
            break;
        }

        default:
            LOG_WRN("Unexpected CAN frame id=0x%x", frame->id);
            break;
    }

}

/* Runs in interrupt context: store the raw values, then refresh sim_telemetry from them */
void SIM::parse_telemetry_frame(const uint8_t *data){

    /* Byte 0 : payload type, multi-byte values are MSB first */
    switch(data[0]){

        case SIM_PAYLOAD_VOLTAGE_CURRENT:
            sim_raw.voltage = sys_get_be16(&data[1]);
            sim_raw.current = sys_get_be16(&data[3]);
            sim_raw.current_dir = data[5];
            sim_frames_received = sim_frames_received | SIM_FRAME_VOLTAGE_CURRENT;
            break;

        case SIM_PAYLOAD_PACK_TEMP:
            sim_raw.cell_temp = (int16_t)sys_get_be16(&data[1]);
            sim_raw.pack_temp = (int16_t)sys_get_be16(&data[3]);
            sim_frames_received = sim_frames_received | SIM_FRAME_PACK_TEMP;
            break;

        case SIM_PAYLOAD_STATUS:
            sim_raw.soc = data[1];
            sim_raw.soh = data[2];
            sim_frames_received = sim_frames_received | SIM_FRAME_STATUS;
            break;

        case SIM_PAYLOAD_FLAGS:
            sim_raw.warning = data[1];
            sim_raw.protection = data[2];
            sim_raw.fault = data[3];
            sim_frames_received = sim_frames_received | SIM_FRAME_FLAGS;
            break;

        case SIM_PAYLOAD_SERIAL:
            if(sys_get_be32(&data[1]) != sim_info.serial_number){
                LOG_WRN("Telemetry from unexpected BMS serial %08X", (unsigned int)sys_get_be32(&data[1]));
            }
            break;

        /* Valid payloads that battery_telemetry_t has no fields for */
        case SIM_PAYLOAD_BMS_TEMP:
        case SIM_PAYLOAD_VERSION:
            break;

        default:
            if(data[0] < SIM_PAYLOAD_CELL_VOLTAGE_FIRST || data[0] > SIM_PAYLOAD_CELL_VOLTAGE_LAST){
                LOG_WRN("Unknown SIM payload type 0x%02x", data[0]);
            }
            break;
    };

    update_sim_telemetry(sim_raw);
}

void SIM::update_sim_telemetry(const sim_raw_telemetry_t &raw){

    snprintf(sim_telemetry.info.serial, sizeof(sim_telemetry.info.serial), "%08X",
             (unsigned int)sim_info.serial_number);
    snprintf(sim_telemetry.info.model, sizeof(sim_telemetry.info.model), "%u",
             (unsigned int)sim_info.command_set_version);

    sim_telemetry.voltage = raw.voltage * SIM_VOLTAGE_SCALE;
    sim_telemetry.current = raw.current * SIM_CURRENT_SCALE;
    sim_telemetry.cell_temp = raw.cell_temp * SIM_TEMP_SCALE;
    sim_telemetry.environment_temp = raw.pack_temp * SIM_TEMP_SCALE;
    sim_telemetry.soc = raw.soc;
    sim_telemetry.soh = raw.soh;
    sim_telemetry.warning_flag = raw.warning;
    sim_telemetry.protection_flag = raw.protection;
    sim_telemetry.fault_status = raw.fault;
}

unsigned int SIM::set_sim_info(unsigned int serial_number, uint8_t command_set_version){

    this->sim_info.serial_number = serial_number;
    this->sim_info.command_set_version = command_set_version;

    return BATT_OK;
}

unsigned int SIM::set_transaction_status(bool status){

    this->transaction_status = status;

    return BATT_OK;
}

bool SIM::get_transaction_status() const{

    return this->transaction_status;
}

SIM* SIM::get_instance(){

    static SIM sim_instance((device*)sim_can_dev);

    return &sim_instance;
}