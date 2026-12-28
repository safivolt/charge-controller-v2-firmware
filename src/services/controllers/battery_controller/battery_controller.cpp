#include <zephyr/logging/log.h>

#include <battery_controller.h>
#include <ecobodaa_bms.h>
#include <mock_battery_interface.h>
#include <SIM.h>

#include <event_dispatcher.h>

#define BATTERY_CONTROLLER_STATE_WAIT_DURATION 5000

/* Time between battery reads */
#define BATTERY_CONTROLLER_READ_INTERVAL_MS 1000

/* Failed reads in a row that are reported as an error */
#define BATTERY_CONTROLLER_MAX_READ_FAILURES 3


LOG_MODULE_REGISTER(cc_bat_controller, LOG_LEVEL_DBG);

static const char* battery_controller_state_parser(unsigned int state){

    switch(state){
        case battery_controller_states::BATTERY_CONTROLLER_IDLE:
            return "BATTERY_CONTROLLER_IDLE";
        case battery_controller_states::BATTERY_CONTROLLER_CONFIG:
            return "BATTERY_CONTROLLER_CONFIG";
        case battery_controller_states::BATTERY_CONTROLLER_ACTIVE:
            return "BATTERY_CONTROLLER_ACTIVE";
        case battery_controller_states::BATTERY_CONTROLLER_DONE:
            return "BATTERY_CONTROLLER_DONE";
        case battery_controller_states::BATTERY_CONTROLLER_ERROR:
            return "BATTERY_CONTROLLER_ERROR";
        default:
            return "UNKNOWN_STATE";
    };

    return "UNKNOWN";
}

BatteryController::BatteryController(): FStateMachine(battery_controller_states::BATTERY_CONTROLLER_MAX_STATES,
                                                        battery_controller_states::BATTERY_CONTROLLER_IDLE,
                                                        "BATTERY_CONTROLLER_FSM",
                                                    battery_controller_state_parser)
{

}

fsm_error_t BatteryController::init(){

    fsm_error_t err = FStateMachine::init();

    //battery_interface = MockBatteryInterface::get_instance();
    battery_interface = SIM::get_instance();

    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_START);
    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_STOP);

    return err;
}

fsm_error_t BatteryController::run(){

    return FStateMachine::run();
}

STATE_DEFINE(BatteryController, Idle, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_START:
            FSM_TRANS(battery_controller_states::BATTERY_CONTROLLER_CONFIG);
            break;

        case FSM_RUN_SIGNAL:
            break;
    };


}

STATE_DEFINE(BatteryController, Config, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            ctx.status = battery_controller_status::BATTERY_CONTROLLER_OK;
            state_timer = k_uptime_get();
            stop_requested = false;
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_STOP:
            stop_requested = true;
            break;

        case FSM_RUN_SIGNAL:

            if(stop_requested){
                FSM_TRANS(battery_controller_states::BATTERY_CONTROLLER_DONE);
                return;
            }

            if((k_uptime_get() - state_timer) >= BATTERY_CONTROLLER_STATE_WAIT_DURATION){
                ctx.status = battery_controller_status::BATTERY_CONTROLLER_ERROR_INIT;
                FSM_TRANS(battery_controller_states::BATTERY_CONTROLLER_ERROR);
            }

            if( battery_interface->init() == BATT_OK){
                FSM_TRANS(battery_controller_states::BATTERY_CONTROLLER_ACTIVE);
                return;
            }
            break;
    };
    
}

STATE_DEFINE(BatteryController, Active, FSMEvent){

    battery_telemetry_t telemetry;

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            ctx.status = battery_controller_status::BATTERY_CONTROLLER_OK;
            read_failures = 0;
            last_read_ms = k_uptime_get() - BATTERY_CONTROLLER_READ_INTERVAL_MS; /* first read right away */
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_STARTED));
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_STOP:
            FSM_TRANS(battery_controller_states::BATTERY_CONTROLLER_DONE);
            break;

        case FSM_RUN_SIGNAL:

            if((k_uptime_get() - last_read_ms) < BATTERY_CONTROLLER_READ_INTERVAL_MS){
                break;
            }
            last_read_ms = k_uptime_get();

            if(battery_interface->read(telemetry) == BATT_OK){

                read_failures = 0;

                //dump_battery_telemetry(&telemetry);                
                FSMEventDispatcher::get_instance()->dispatch(std::make_shared<BatteryTelemetryEvent>(std::move(telemetry)));


            }else if(++read_failures >= BATTERY_CONTROLLER_MAX_READ_FAILURES){
                LOG_ERR("Battery read failed %u times in a row", read_failures);
                ctx.status = battery_controller_status::BATTERY_CONTROLLER_ERROR_READ;
                FSM_TRANS(battery_controller_states::BATTERY_CONTROLLER_ERROR);
                return;
            }
            
            break;
    };
    
}

STATE_DEFINE(BatteryController, Done, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            battery_interface->close();
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_STOPPED));
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            FSM_TRANS(battery_controller_states::BATTERY_CONTROLLER_IDLE);
            break;
    };
    
}

STATE_DEFINE(BatteryController, Error, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            battery_interface->close();
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<BatteryControllerErrorEvent>(ctx.status));
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            FSM_TRANS(battery_controller_states::BATTERY_CONTROLLER_IDLE);
            break;
    };
    
}

void BatteryController::dump_battery_telemetry(battery_telemetry_t *t)
{
    printk("\n");
    printk("+----------------------+-------------------+\n");
    printk("| Battery Telemetry    | Value             |\n");
    printk("+----------------------+-------------------+\n");
    printk("| Serial               | %s\n", t->info.serial);
    printk("| Model.               | %s        |\n", t->info.model);

    printk("+----------------------+-------------------+\n");
    printk("| Voltage (V)          | %16.3f  |\n", t->voltage);
    printk("| Current (A)          | %16.3f  |\n", t->current);
    printk("| Cell Temp (C)        | %16.2f  |\n", t->cell_temp);
    printk("| Env Temp (C)         | %16.2f  |\n", t->environment_temp);
    printk("| SoC (%%)              | %16.2f  |\n", t->soc);
    printk("| SoH (%%)              | %16.2f  |\n", t->soh);

    printk("+----------------------+-------------------+\n");
    printk("| Warning Flags        | 0x%04X            |\n", t->warning_flag);
    printk("| Protection Flags     | 0x%04X            |\n", t->protection_flag);
    printk("| Fault Status         | 0x%04X            |\n", t->fault_status);

    printk("+----------------------+-------------------+\n");
}

BatteryController* BatteryController::get_instance(){

    static BatteryController battery_controller;
    return &battery_controller;
}

BatteryController::~BatteryController(){

    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_START);
    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_STOP);

}