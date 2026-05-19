#include "mock_type6.h"
#include "zephyr/logging/log.h"

#define BATT_CONTROLLER_SAE_ADDRESS 0XF5

LOG_MODULE_REGISTER(cc_mocktype6, LOG_LEVEL_DBG);

void print_proprietary_b(Proprietary_B *p_b)
{
	printf("p_b->pgn: %X\r\n", p_b->pgn);
	printf("p_b->data: ");
	for (int i = 0; i < 8; i++)
	{
		printf("%02X ", p_b->data[i]);
	}
	printf("\r\n");
}

extern "C" void Callback_Function_Application_f(SAE_Application_Info sae_app_info)
{
	printf("Found SAE Application info:\r\n");
	printf("sae_app_info.type: %d\r\n", sae_app_info.type);
	if (sae_app_info.proprietary_b != NULL)
		print_proprietary_b(sae_app_info.proprietary_b);
    else if (sae_app_info.proprietary_b == NULL)
    {
        printf("Proprietary_b field is NULL\r\n");
        return;
    }

    switch (sae_app_info.proprietary_b->pgn)
    {
    case PGN_BATTERY_SERIAL:
        printf("Found BATTERY_SERIAL\r\n");
        memcpy(MockType6BMS::get_instance()->bms_info.serial, sae_app_info.proprietary_b->data, 8);
        break;
    case PGN_BATTERY_MV:
        MockType6BMS::get_instance()->battery_telemetry.voltage = (double)((double)(get_uint32_lsb(sae_app_info.proprietary_b->data)))/1000.0;
        printf("Found Batt voltage: %f\r\n", MockType6BMS::get_instance()->battery_telemetry.voltage);
        break;
    case PGN_BATTERY_MA:
        printf("Found MA\r\n");
        MockType6BMS::get_instance()->battery_telemetry.current = (double)((double)(get_uint32_lsb(sae_app_info.proprietary_b->data)))/1000.0;
        break;
    case PGN_BATTERY_TEMP_MAX:
        printf("Found TEMP_MAX\r\n");
        MockType6BMS::get_instance()->battery_telemetry.cell_temp = (double)((double)(get_uint32_lsb(sae_app_info.proprietary_b->data)))/10.0;
        break;
    case PGN_BATTERY_TEMP_MIN:
        printf("Found TEMP_MIN\r\n");
        MockType6BMS::get_instance()->battery_telemetry.environment_temp = (double)((double)(get_uint32_lsb(sae_app_info.proprietary_b->data)))/10.0;
        break;
    case PGN_BATTERY_WARNING_FLAGS:
        printf("Found WARNING_FLAGS\r\n");
        MockType6BMS::get_instance()->battery_telemetry.warning_flag = get_uint16_lsb(sae_app_info.proprietary_b->data);
        break;
    case PGN_BATTERY_PROTECTION_FLAGS:
        printf("Found PROTECTION_FLAGS\r\n");
        MockType6BMS::get_instance()->battery_telemetry.protection_flag = get_uint16_lsb(sae_app_info.proprietary_b->data);
        break;
    case PGN_BATTERY_FAULT_FLAGS:
        printf("Found FAULT_FLAGS\r\n");
        MockType6BMS::get_instance()->battery_telemetry.fault_status = get_uint16_lsb(sae_app_info.proprietary_b->data);
        break;
    case PGN_BATTERY_SOC:
        printf("Found SOC\r\n");
        MockType6BMS::get_instance()->battery_telemetry.soc = (double)(sae_app_info.proprietary_b->data[0]);
        break;
    case PGN_BATTERY_SOH:
        printf("Found SOH\r\n");
        MockType6BMS::get_instance()->battery_telemetry.soh = (double)(sae_app_info.proprietary_b->data[0]);
        break;
    
    default:
        break;
    }
}

void open_sae_cb_delay(uint8_t delay_ms)
{
	k_sleep(K_MSEC((uint32_t)delay_ms));
}

void open_sae_cb_send(uint32_t ID, uint8_t DLC, uint8_t data[]) {
    uint8_t tx_data[SLCAN_MAX_FRAME_LEN] = {0};
	can_msg_t tmp;

	tmp.dlc = DLC;
	tmp.id.val = ID;
	tmp.id.ide = CAN_ID_EXT_ENUM;
	tmp.remote = CAN_RTR_DATA_ENUM;
	memcpy(tmp.data, data, 8);

    can_msg_to_slcan(&tmp, (char *)tx_data, SLCAN_MAX_FRAME_LEN);
    printf("open_sae_cb_send: %s\r\n", tx_data);
	MockType6BMS::get_instance()->uart_interface.write(tx_data, strlen((char *)tx_data));
}

void open_sae_cb_read(uint32_t* ID, uint8_t data[], bool* is_new_data) {
    char slcan_frame[100] = {0};
	unsigned int ret = MockType6BMS::get_instance()->uart_interface.read((uint8_t *)slcan_frame, 100);
    *is_new_data = false;

    if (ret > 0)
    {
        can_msg_t tmp;
        int decode_ret = slcan_to_can_msg(slcan_frame, &tmp);

        if (decode_ret == 0)
        {
            *ID = tmp.id.val;
            memcpy(data, tmp.data, tmp.dlc);
            *is_new_data = true;
        }
    }
    else
    {
        printf("open_sae_cb_read: no read data\r\n");
    }
}

unsigned int read_bms_pgn(uint32_t pgn, uint32_t sleep_ms)
{
    Open_SAE_J1939_Listen_For_Messages(&(MockType6BMS::get_instance()->j1939_dev));
    SAE_J1939_Send_Request(&(MockType6BMS::get_instance()->j1939_dev), BMS_SAE_ADDRESS, pgn);
    k_sleep(K_MSEC(sleep_ms));
    return Open_SAE_J1939_Listen_For_Messages(&(MockType6BMS::get_instance()->j1939_dev));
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
    SAE_J1939_Set_Application_Callback_Function(Callback_Function_Application_f);
    printf("MockType6BMS application callback function set\r\n");
    CAN_Set_Callback_Functions(open_sae_cb_send, open_sae_cb_read, NULL, open_sae_cb_delay);
    printf("MockType6BMS static callback functions set\r\n");
    j1939_dev.information_this_ECU.this_ECU_address = BATT_CONTROLLER_SAE_ADDRESS;
    j1939_dev.from_other_ecu_proprietary.proprietary_B[0].pgn = PGN_BATTERY_MV;
	j1939_dev.from_other_ecu_proprietary.proprietary_B[0].total_bytes = 8;
	j1939_dev.from_other_ecu_proprietary.proprietary_B[0].from_ecu_address = BMS_SAE_ADDRESS;
    printf("read bms pgn start\r\n");
    read_bms_pgn(PGN_BATTERY_SERIAL, 100);
    printf("read bms pgn complete\r\n");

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