#include <zephyr/logging/log.h>

#include <meter_controller.h>

LOG_MODULE_REGISTER(cc_meter_controller, LOG_LEVEL_DBG);

MeterController::MeterController(): FStateMachine(meter_controller_states::METER_CONTROLLER_MAX_STATES,
                                                    meter_controller_states::METER_CONTROLLER_IDLE,
                                                    "METER_CONTROLLER_FSM")
{

}

fsm_error_t MeterController::init(){

    fsm_error_t err = FStateMachine::init();

    return err;
}

fsm_error_t MeterController::run(){

    return FStateMachine::run();
}

STATE_DEFINE(MeterController, Idle, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            break;
    };
}

STATE_DEFINE(MeterController, Active, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            break;
    };
}

STATE_DEFINE(MeterController, Done, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            break;
    };
}

STATE_DEFINE(MeterController, Error, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            break;
    };
}

MeterController* MeterController::get_instance(){

    static MeterController meter_controller;
    return &meter_controller;
}

MeterController::~MeterController(){

}