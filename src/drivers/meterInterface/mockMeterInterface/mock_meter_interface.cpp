#include <zephyr/logging/log.h>
#include <mock_meter_interface.h>

#define UPDATE_TELEMETRY_INTERVAL_MSEC (1000)

LOG_MODULE_REGISTER(cc_mock_meter, LOG_LEVEL_DBG);

static atomic_t work_enabled = ATOMIC_INIT(0);

MockMeterInterface::MockMeterInterface(){

}

unsigned int MockMeterInterface::open(){

    k_work_init_delayable(&data_updater, update_telemetry);

    atomic_set(&work_enabled, 1);

    int ret = k_work_schedule(&data_updater, K_MSEC(UPDATE_TELEMETRY_INTERVAL_MSEC));
    if (ret < 0) {
        LOG_ERR("Failed to schedule work: %d", ret);
        return METER_ERROR_OPEN;
    }

    _mock_meter_telemetry = {0};

    _meter_start_time = k_uptime_get();

    return METER_OK;
}

unsigned int MockMeterInterface::get_telemetry(meter_telemetry_t &telemetry){
    telemetry = _mock_meter_telemetry;
    return METER_OK;
}


unsigned int MockMeterInterface::close(){

    return METER_OK;
}

void MockMeterInterface::update_telemetry(struct k_work *work){

    if (!atomic_get(&work_enabled)) {
        LOG_WRN("Work disabled, not rescheduling");
        return;
    }

    MockMeterInterface::get_instance()->_mock_meter_telemetry.voltage = 240.567;
    MockMeterInterface::get_instance()->_mock_meter_telemetry.current = 10.54;
    MockMeterInterface::get_instance()->_mock_meter_telemetry.power_factor = 0.99;
    MockMeterInterface::get_instance()->_mock_meter_telemetry.kwh = ( MockMeterInterface::get_instance()->_mock_meter_telemetry.voltage *
                                                                        MockMeterInterface::get_instance()->_mock_meter_telemetry.current *
                                                                        MockMeterInterface::get_instance()->_mock_meter_telemetry.power_factor * 
                                                                        (k_uptime_get() - MockMeterInterface::get_instance()->_meter_start_time) / 3600000.0 );

    k_work_schedule(&MockMeterInterface::get_instance()->data_updater, K_MSEC(UPDATE_TELEMETRY_INTERVAL_MSEC));

}

MockMeterInterface::~MockMeterInterface(){

}

MockMeterInterface* MockMeterInterface::get_instance(){
    static MockMeterInterface _mock_meter_telemetry;
    return &_mock_meter_telemetry;
}