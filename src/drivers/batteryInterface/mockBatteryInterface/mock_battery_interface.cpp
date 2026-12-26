#include <zephyr/logging/log.h>

#include <mock_battery_interface.h>
#include <string.h>

#define UPDATE_TELEMETRY_INTERVAL_MSEC (1000)

LOG_MODULE_REGISTER(cc_mock_battery, LOG_LEVEL_DBG);

static atomic_t work_enabled = ATOMIC_INIT(0);

MockBatteryInterface::MockBatteryInterface(){

}

unsigned int MockBatteryInterface::init(){

    char serial[] = "MOCK-0001001";
    char model[] = "MOCK";

    strncpy(_mock_bms_info.serial, serial, (size_t) sizeof(serial) );
    strncpy(_mock_bms_info.model, model, (size_t) sizeof(model));

    _mock_bms_telemetry.info = _mock_bms_info;
    _mock_bms_telemetry.soc = 0;

    k_work_init_delayable(&data_updater, update_telemetry);

    atomic_set(&work_enabled, 1);

    int ret = k_work_schedule(&data_updater, K_MSEC(UPDATE_TELEMETRY_INTERVAL_MSEC));
    if (ret < 0) {
        LOG_ERR("Failed to schedule work: %d", ret);
        return BATT_ERROR_INIT;
    }
    
    return BATT_OK;
}

unsigned int MockBatteryInterface::read(battery_telemetry_t &telemetry){

    telemetry = _mock_bms_telemetry;

    return BATT_OK;
}

unsigned int MockBatteryInterface::write(battery_config_t config){

    return BATT_OK;
}

unsigned int MockBatteryInterface::close(){

    atomic_clear(&work_enabled);

    return BATT_OK;
}

void MockBatteryInterface::update_telemetry(struct k_work *work){

    if (!atomic_get(&work_enabled)) {
        LOG_WRN("Work disabled, not rescheduling");
        return;
    }

    MockBatteryInterface::get_instance()->_mock_bms_telemetry.voltage = 84.00;
    MockBatteryInterface::get_instance()->_mock_bms_telemetry.current = 10.00;
    MockBatteryInterface::get_instance()->_mock_bms_telemetry.cell_temp = -34.50;
    MockBatteryInterface::get_instance()->_mock_bms_telemetry.environment_temp = 25.43;
    MockBatteryInterface::get_instance()->_mock_bms_telemetry.warning_flag = 0;
    MockBatteryInterface::get_instance()->_mock_bms_telemetry.protection_flag = 0;
    MockBatteryInterface::get_instance()->_mock_bms_telemetry.fault_status = 0;
    MockBatteryInterface::get_instance()->_mock_bms_telemetry.soh = 100;

    if(MockBatteryInterface::get_instance()->_mock_bms_telemetry.soc < 100){
       MockBatteryInterface::get_instance()->_mock_bms_telemetry.soc++;
    }



    k_work_schedule(&MockBatteryInterface::get_instance()->data_updater, K_MSEC(UPDATE_TELEMETRY_INTERVAL_MSEC));

}

MockBatteryInterface::~MockBatteryInterface(){

}

MockBatteryInterface* MockBatteryInterface::get_instance(){
    static MockBatteryInterface _mock_battery_interface;
    return &_mock_battery_interface;
}