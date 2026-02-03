#include <zephyr/logging/log.h>

#include <battery_controller.h>


LOG_MODULE_REGISTER(cc_bat_controller, LOG_LEVEL_DBG);

BatteryController::BatteryController(): FStateMachine(battery_controller_states::BATTERY_CONTROLLER_MAX_STATES,
                                                        battery_controller_states::BATTERY_CONTROLLER_IDLE,
                                                        "BATTERY_CONTROLLER_FSM")
{

}

fsm_error_t BatteryController::init(){

    fsm_error_t err = FStateMachine::init();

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

        case FSM_RUN_SIGNAL:
            FSM_TRANS(battery_controller_states::BATTERY_CONTROLLER_CONFIG);
            break;
    };


}

STATE_DEFINE(BatteryController, Config, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            break;
    };
    
}

STATE_DEFINE(BatteryController, Active, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            break;
    };
    
}

STATE_DEFINE(BatteryController, Error, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            break;
    };
    
}

BatteryController* BatteryController::get_instance(){

    static BatteryController battery_controller;
    return &battery_controller;
}

BatteryController::~BatteryController(){

}