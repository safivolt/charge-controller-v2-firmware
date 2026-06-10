#include "mock_type6.h"
#include "zephyr/logging/log.h"

#define BATT_CONTROLLER_SAE_ADDRESS 0XF5

LOG_MODULE_REGISTER(cc_mocktype6, LOG_LEVEL_DBG);

sae_j1939_engine_txrx_t proprietary_b_read_response_cb(sae_j1939_id_t *recv_id, uint8_t *data)
{
	printf("Found proprietary b data:\r\n");
    sae_j1939_engine_txrx_t ret = SAE_J1939_ENGINE_TXRX_ERROR;
	uint32_t pgn = sae_j1939_id_compose_pgn(recv_id);
    printf("pgn: %x\r\n", pgn);
    switch (pgn)
    {
    case PGN_BATTERY_SERIAL:
        printf("Found BATTERY_SERIAL\r\n");
        memcpy(MockType6BMS::get_instance()->bms_info.serial, data, 8);
        ret = SAE_J1939_ENGINE_TXRX_OK;
        break;
    case PGN_BATTERY_MV:
        MockType6BMS::get_instance()->battery_telemetry.voltage = (double)((double)(get_uint32_lsb(data)))/1000.0;
        printf("Found Batt voltage: %f\r\n", MockType6BMS::get_instance()->battery_telemetry.voltage);
        ret = SAE_J1939_ENGINE_TXRX_OK;
        break;
    case PGN_BATTERY_MA:
        printf("Found MA\r\n");
        MockType6BMS::get_instance()->battery_telemetry.current = (double)((double)(get_uint32_lsb(data)))/1000.0;
        ret = SAE_J1939_ENGINE_TXRX_OK;
        break;
    case PGN_BATTERY_TEMP_MAX:
        printf("Found TEMP_MAX\r\n");
        MockType6BMS::get_instance()->battery_telemetry.cell_temp = (double)((double)(get_uint32_lsb(data)))/10.0;
        ret = SAE_J1939_ENGINE_TXRX_OK;
        break;
    case PGN_BATTERY_TEMP_MIN:
        printf("Found TEMP_MIN\r\n");
        MockType6BMS::get_instance()->battery_telemetry.environment_temp = (double)((double)(get_uint32_lsb(data)))/10.0;
        ret = SAE_J1939_ENGINE_TXRX_OK;
        break;
    case PGN_BATTERY_WARNING_FLAGS:
        printf("Found WARNING_FLAGS\r\n");
        MockType6BMS::get_instance()->battery_telemetry.warning_flag = get_uint16_lsb(data);
        ret = SAE_J1939_ENGINE_TXRX_OK;
        break;
    case PGN_BATTERY_PROTECTION_FLAGS:
        printf("Found PROTECTION_FLAGS\r\n");
        MockType6BMS::get_instance()->battery_telemetry.protection_flag = get_uint16_lsb(data);
        ret = SAE_J1939_ENGINE_TXRX_OK;
        break;
    case PGN_BATTERY_FAULT_FLAGS:
        printf("Found FAULT_FLAGS\r\n");
        MockType6BMS::get_instance()->battery_telemetry.fault_status = get_uint16_lsb(data);
        ret = SAE_J1939_ENGINE_TXRX_OK;
        break;
    case PGN_BATTERY_SOC:
        printf("Found SOC\r\n");
        MockType6BMS::get_instance()->battery_telemetry.soc = (double)(data[0]);
        ret = SAE_J1939_ENGINE_TXRX_OK;
        break;
    case PGN_BATTERY_SOH:
        printf("Found SOH\r\n");
        MockType6BMS::get_instance()->battery_telemetry.soh = (double)(data[0]);
        ret = SAE_J1939_ENGINE_TXRX_OK;
        break;
    
    default:
        break;
    }

    return ret;
}

sae_j1939_engine_txrx_t can_send_cb(can_msg_t *can_msg)
{
    uint8_t tx_data[SLCAN_MAX_FRAME_LEN] = {0};

    if (can_msg == NULL)
        return SAE_J1939_ENGINE_TXRX_ERROR;

    if (can_msg_to_slcan(can_msg, (char *)tx_data, SLCAN_MAX_FRAME_LEN) != 0)
        return SAE_J1939_ENGINE_TXRX_ERROR;

    printf("can_send_cb: %s\r\n", tx_data);
	unsigned int ret = MockType6BMS::get_instance()->uart_interface.write(tx_data, strlen((char *)tx_data));
	return (ret == strlen((char *)tx_data)) ? SAE_J1939_ENGINE_TXRX_OK : SAE_J1939_ENGINE_TXRX_ERROR;
}

sae_j1939_engine_txrx_t can_receive_cb(can_msg_t *can_msg)
{
    char slcan_frame[100] = {0};
	unsigned int ret = MockType6BMS::get_instance()->uart_interface.read((uint8_t *)slcan_frame, 100);
    sae_j1939_engine_txrx_t read_ret = SAE_J1939_ENGINE_TXRX_ERROR;
    printf("rx listen ret: %u\r\n", ret);

    if (ret == PHY_OK)
    {
        printf("received: %s\r\n", slcan_frame);
        int decode_ret = slcan_to_can_msg(slcan_frame, can_msg);

        if (decode_ret == 0)
        {
            printf("Successful decode\r\n");
            return SAE_J1939_ENGINE_TXRX_OK;
        }

        memset(can_msg, 0, sizeof(can_msg_t));
    }
    else if (ret == PHY_ERROR_READ)
    {
        read_ret = SAE_J1939_ENGINE_RX_EMPTY;
        printf("can_receive_cb: rx empty\r\n");
    }
    else
    {
        printf("can_receive_cb: phy error read\r\n");
    }

    return read_ret;
}

int read_bms_pgn(uint32_t pgn, uint32_t sleep_ms)
{
    sae_j1939_req_t req;
    sae_j1939_utils_make_pgn(&(req.pgn), pgn);
    sae_j1939_engine_rx_listen(&(MockType6BMS::get_instance()->sae_j1939_dev));
    sae_j1939_send_request(&(MockType6BMS::get_instance()->sae_j1939_dev), &req, BMS_SAE_ADDRESS);
    k_sleep(K_MSEC(sleep_ms));
    return sae_j1939_engine_rx_listen(&(MockType6BMS::get_instance()->sae_j1939_dev));
}

MockType6BMS::MockType6BMS(const struct device *uart_dev): uart_interface((struct device *) uart_dev)
{

}

unsigned int MockType6BMS::init()
{
    printf("MockType6BMS init\r\n");
    if (uart_interface.open() != PHY_OK) {
        printf("Uart interface init error\r\n");
        return BATT_ERROR_INIT;
    }

    sae_j1939_dev.address = BATT_CONTROLLER_SAE_ADDRESS;
    sae_j1939_dev.proprietary_b_read_response_cb = proprietary_b_read_response_cb;
    sae_j1939_dev.send = can_send_cb;
    sae_j1939_dev.receive = can_receive_cb;

    return BATT_OK;
}

unsigned int MockType6BMS::read(battery_telemetry_t &telemetry)
{
    read_bms_pgn(PGN_BATTERY_MV, 1000);
    // read_bms_pgn(PGN_BATTERY_MA, 1000);
    // read_bms_pgn(PGN_BATTERY_TEMP_MAX, 1000);
    // read_bms_pgn(PGN_BATTERY_TEMP_MIN, 1000);
    // read_bms_pgn(PGN_BATTERY_WARNING_FLAGS, 1000);
    // read_bms_pgn(PGN_BATTERY_PROTECTION_FLAGS, 1000);
    // read_bms_pgn(PGN_BATTERY_FAULT_FLAGS, 1000);
    // read_bms_pgn(PGN_BATTERY_SOC, 1000);
    // read_bms_pgn(PGN_BATTERY_SOH, 1000);
    telemetry = battery_telemetry;
    return BATT_OK;
}

unsigned int MockType6BMS::write(battery_config_t config){

    return BATT_OK;
}

unsigned int MockType6BMS::close(){

    return BATT_OK;
}

MockType6BMS* MockType6BMS::get_instance(){
    static MockType6BMS mocktype6_bms(modbus_slave_uart_dev);
    return &mocktype6_bms;
}
