#include <zephyr/logging/log.h>

#include <ecobodaa_bms.h>
#include <config.h>


LOG_MODULE_REGISTER(cc_bms_ecobodaa, LOG_LEVEL_DBG);

EcobodaaBMS::EcobodaaBMS(const struct device* uart_dev) : uart_interface((struct device *) uart_dev),
                                                        modbus_interface(&uart_interface, MODBUS_MODE_MASTER){

}

unsigned int EcobodaaBMS::init(){

    int ret = modbus_interface.init();

    if(ret != MODBUS_OK){
        LOG_ERR("Failed to init modbus interface, Error %d", ret);
        return BATT_ERROR_INIT;
    }

    /* Read the static battery information */
    /* Read Serial */

    modbus_op_ctx_t ctx;
    modbus_op_resp_t resp;
    unsigned int err;

    ctx = {
        .id = ECOBODAA_BMS_ADDRESS,
        .function_code = ECOBODAA_BMS_READ_FUNCTION_CODE,
        .address = ECOBODAA_BMS_REGISTER_SERIAL,
        .bytes = ECOBODAA_BMS_REGISTER_SERIAL_NUM
    };

    err = modbus_interface.execute_transaction(ctx, resp);

    if(err != MODBUS_OK ){
        LOG_ERR("Failed to get BMS serial, Err %d", ret);
        return BATT_ERROR_READ;
    }

    memcpy(bms_info.serial, resp.data, resp.size);

    ctx = {0};
    resp = {0};

    ctx = {
        .id = ECOBODAA_BMS_ADDRESS,
        .function_code = ECOBODAA_BMS_READ_FUNCTION_CODE,
        .address = ECOBODAA_BMS_REGISTER_MODEL,
        .bytes = ECOBODAA_BMS_REGISTER_MODEL_NUM
    };

    err = modbus_interface.execute_transaction(ctx, resp);

    if(err != MODBUS_OK ){
        LOG_ERR("Failed to get BMS model, Err %d", ret);
        return BATT_ERROR_READ;
    }

    memcpy(bms_info.model, resp.data, resp.size);

    return BATT_OK;
}

unsigned int EcobodaaBMS::read(battery_telemetry_t &telemetry){

    modbus_op_ctx_t ctx;
    modbus_op_resp_t resp;
    unsigned int err;

     ctx = {
        .id = ECOBODAA_BMS_ADDRESS,
        .function_code = ECOBODAA_BMS_READ_FUNCTION_CODE,
        .address = ECOBODAA_BMS_REGISTER_VOLTAGE,
        .bytes = 10
    };

    err = modbus_interface.execute_transaction(ctx, resp);

    if(err != MODBUS_OK ){
        LOG_ERR("Failed to get BMS model, Err %d", err);
        return BATT_ERROR_READ;
    }

    telemetry.info = bms_info;

    telemetry.voltage = (resp.data[1] | resp.data[0] << 8) * 10 / 1000;
    telemetry.current = (resp.data[3] | resp.data[2] << 8) * 10 / 1000;
    telemetry.cell_temp = (resp.data[7] | resp.data[6] << 8) * 0.1;
    telemetry.environment_temp = (resp.data[9] | resp.data[8] << 8 ) * 0.1;
    telemetry.warning_flag = (resp.data[11] | resp.data[10] << 8);
    telemetry.protection_flag =  (resp.data[13] | resp.data[12] << 8);
    telemetry.fault_status = (resp.data[15] | resp.data[14] << 8);
    telemetry.soc = (resp.data[17] | resp.data[16] << 8) * 0.1;
    telemetry.soh = (resp.data[19] | resp.data[18] << 8) * 0.1;

    return BATT_OK;
}

unsigned int EcobodaaBMS::write(battery_config_t config){

    return BATT_OK;
}

unsigned int EcobodaaBMS::close(){

    return BATT_OK;
}

unsigned int EcobodaaBMS::get_battery_serial(char* buffer, uint8_t size){

    return BATT_OK;
}

EcobodaaBMS* EcobodaaBMS::get_instance(){
    static EcobodaaBMS ecobodaa_bms(modbus_slave_uart_dev);
    return &ecobodaa_bms;
}

