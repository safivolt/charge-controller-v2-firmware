#include <zephyr/logging/log.h>

#include <charge_manager.h>

LOG_MODULE_REGISTER(cc_charge_manager, LOG_LEVEL_DBG);

ChargeManager::ChargeManager(): FStateMachine(charge_manager_states::CHARGE_MANAGER_MAX_STATES,
                                                    charge_manager_states::CHARGE_MANAGER_IDLE,
                                                    "CHARGE_MANAGER_FSM")
{

}

fsm_error_t ChargeManager::init(){

    fsm_error_t err = FStateMachine::init();

    return err;
}

fsm_error_t ChargeManager::run(){

    return FStateMachine::run();
}

STATE_DEFINE(ChargeManager, Idle, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            break;
    };
}

STATE_DEFINE(ChargeManager, PreCharging, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            break;
    };
}

STATE_DEFINE(ChargeManager, Charging, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            break;
    };
}

STATE_DEFINE(ChargeManager, PostCharging, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            break;
    };
}

STATE_DEFINE(ChargeManager, Done, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            break;
    };
}

STATE_DEFINE(ChargeManager, Error, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            break;
    };
}

ChargeManager* ChargeManager::get_instance(){

    static ChargeManager charge_manager;
    return &charge_manager;
}

ChargeManager::~ChargeManager(){

}