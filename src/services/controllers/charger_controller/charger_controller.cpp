#include <zephyr/logging/log.h>

#include <charger_controller.h>

LOG_MODULE_REGISTER(cc_charger_controller, LOG_LEVEL_DBG);

ChargerController::ChargerController() : FStateMachine(charger_controller_states::CHARGER_CONTROLLER_MAX_STATES,
                                                        charger_controller_states::CHARGER_CONTROLLER_IDLE,
                                                        "CHARGER_CONTROLLER_FSM")
{

}

fsm_error_t ChargerController::init(){

    fsm_error_t err = FStateMachine::init();

    return err;
}

fsm_error_t ChargerController::run(){

    return FStateMachine::run();
}

STATE_DEFINE(ChargerController, Idle, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            break;
    };
}

STATE_DEFINE(ChargerController, Active, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            break;
    };


}

STATE_DEFINE(ChargerController, Done, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            break;
    };


}

STATE_DEFINE(ChargerController, Error, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            break;
    };


}

ChargerController* ChargerController::get_instance(){

    static ChargerController charger_controller;
    return &charger_controller;
}

ChargerController::~ChargerController(){
    
}