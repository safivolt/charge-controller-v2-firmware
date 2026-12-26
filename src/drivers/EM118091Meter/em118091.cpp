#include <zephyr/logging/log.h>

#include <em118091.h>
#include <config.h>

LOG_MODULE_REGISTER(cc_meter_em118091, LOG_LEVEL_DBG);

#define EM118091_MODBUS_ID              0x01
#define EM118091_READ_FUNCTION_CODE     0x03    /* Read Holding Registers */

/* Register addresses (each register is 16 bits) */
#define EM118091_VOLTAGE_ADDR           0x0100  /* INT32 (3+3) V   */
#define EM118091_CURRENT_ADDR           0x0102  /* INT32 (2+3) A   */
#define EM118091_POWER_FACTOR_ADDR      0x010B  /* INT16 (1+3)     */
#define EM118091_KWH_ADDR               0x010E  /* INT32 (6+2) kWh, positive total active energy */

/* Block 1: 0x0100 (voltage) .. 0x010B (power factor) inclusive */
#define EM118091_BLOCK1_START           EM118091_VOLTAGE_ADDR
#define EM118091_BLOCK1_NUM_REGS        (EM118091_POWER_FACTOR_ADDR - EM118091_VOLTAGE_ADDR + 1)

/* Block 2: positive total active energy */
#define EM118091_KWH_NUM_REGS           2

/* Byte offset of a register within a block response */
#define EM118091_OFFSET(addr, start)    (((addr) - (start)) * 2)

/* Scaling factors from the decimal places in the register map */
#define EM118091_VOLTAGE_SCALE          1000.0  /* 3 decimals */
#define EM118091_CURRENT_SCALE          1000.0  /* 3 decimals */
#define EM118091_POWER_FACTOR_SCALE     1000.0  /* 3 decimals */
#define EM118091_KWH_SCALE              100.0   /* 2 decimals */

/**
 * @brief Decode a big-endian signed 32-bit value (high word first)
 */
static int32_t em118091_get_int32(const uint8_t *data)
{
    return (int32_t)(((uint32_t)data[0] << 24) |
                     ((uint32_t)data[1] << 16) |
                     ((uint32_t)data[2] << 8)  |
                      (uint32_t)data[3]);
}

/**
 * @brief Decode a big-endian signed 16-bit value
 */
static int16_t em118091_get_int16(const uint8_t *data)
{
    return (int16_t)(((uint16_t)data[0] << 8) | (uint16_t)data[1]);
}


EM118091Meter::EM118091Meter(const struct device* uart_dev) : uart_interface((struct device *)uart_dev),
                                                                de_ctrl(rs485_2_de_dev),
                                                                re_ctrl(rs485_2_re_dev),
                                                                modbus_interface(&uart_interface, MODBUS_MODE_MASTER,
                                                                                 &de_ctrl, rs485_2_de_pin,
                                                                                 &re_ctrl, rs485_2_re_pin) {
    // Constructor implementation
}

unsigned int EM118091Meter::open() {

    int ret = modbus_interface.init();
    if(ret != MODBUS_OK){
        LOG_ERR("Failed to init modbus interface, Error %d", ret);
        return METER_ERROR_INIT;
    }

    return METER_OK;
}

unsigned int EM118091Meter::get_telemetry(meter_telemetry_t &telemetry) {

    modbus_op_ctx_t ctx;
    modbus_op_resp_t resp;
    unsigned int err;

    /* Read voltage, current, power and power factor in one transaction */
    ctx = {
        .id = EM118091_MODBUS_ID,
        .function_code = EM118091_READ_FUNCTION_CODE,
        .address = EM118091_BLOCK1_START,
        .bytes = EM118091_BLOCK1_NUM_REGS /* Number of registers */
    };

    err = modbus_interface.execute_transaction(ctx, resp);

    if(err != MODBUS_OK){
        LOG_ERR("Failed to read meter measurements, Err %d", err);
        return METER_ERROR_READ;
    }

    if(resp.size < EM118091_BLOCK1_NUM_REGS * 2){
        LOG_ERR("Short meter response: %d bytes, expected %d", resp.size, EM118091_BLOCK1_NUM_REGS * 2);
        return METER_ERROR_READ;
    }

    int32_t raw_voltage = em118091_get_int32(&resp.data[EM118091_OFFSET(EM118091_VOLTAGE_ADDR, EM118091_BLOCK1_START)]);
    int32_t raw_current = em118091_get_int32(&resp.data[EM118091_OFFSET(EM118091_CURRENT_ADDR, EM118091_BLOCK1_START)]);
    int16_t raw_pf      = em118091_get_int16(&resp.data[EM118091_OFFSET(EM118091_POWER_FACTOR_ADDR, EM118091_BLOCK1_START)]);

    /* Read positive total active energy */
    ctx = {
        .id = EM118091_MODBUS_ID,
        .function_code = EM118091_READ_FUNCTION_CODE,
        .address = EM118091_KWH_ADDR,
        .bytes = EM118091_KWH_NUM_REGS
    };

    resp = {0};

    err = modbus_interface.execute_transaction(ctx, resp);

    if(err != MODBUS_OK){
        LOG_ERR("Failed to read meter energy, Err %d", err);
        return METER_ERROR_READ;
    }

    if(resp.size < EM118091_KWH_NUM_REGS * 2){
        LOG_ERR("Short meter response: %d bytes, expected %d", resp.size, EM118091_KWH_NUM_REGS * 2);
        return METER_ERROR_READ;
    }

    int32_t raw_kwh = em118091_get_int32(&resp.data[0]);

    /* Only update the caller's telemetry once every read has succeeded */
    telemetry.voltage      = raw_voltage / EM118091_VOLTAGE_SCALE;
    telemetry.current      = raw_current / EM118091_CURRENT_SCALE;
    telemetry.power_factor = raw_pf / EM118091_POWER_FACTOR_SCALE;
    telemetry.kwh          = raw_kwh / EM118091_KWH_SCALE;

    return METER_OK;
}

unsigned int EM118091Meter::close() {

    unsigned int ret = METER_OK;

    if(uart_interface.close() != PHY_OK){
        LOG_ERR("Failed to close uart interface");
        ret = METER_ERROR_CLOSE;
    }

    return ret;
}

EM118091Meter* EM118091Meter::get_instance() {
    static EM118091Meter meter_instance(modbus_meter_uart_dev);
    return &meter_instance;
}
