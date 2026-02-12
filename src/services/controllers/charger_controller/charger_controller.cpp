#include <zephyr/logging/log.h>

#include <charger_controller.h>
#include <ystech_charger.h>

#define CHARGER_CONTROLLER_ACTIVE_DURATION 30000

LOG_MODULE_REGISTER(cc_charger_controller, LOG_LEVEL_DBG);

ChargerController::ChargerController() : FStateMachine(charger_controller_states::CHARGER_CONTROLLER_MAX_STATES,
                                                        charger_controller_states::CHARGER_CONTROLLER_IDLE,
                                                        "CHARGER_CONTROLLER_FSM")
{

}

fsm_error_t ChargerController::init(){

    fsm_error_t err = FStateMachine::init();

    charger_interface = YstechCharger::get_instance();

    if(charger_interface->open() != CHARGER_OK){
        LOG_ERR("Failed to open connection to charger");
        return FSM_ERROR;
    }

    return err;
}

fsm_error_t ChargerController::run(){

    return FStateMachine::run();
}

STATE_DEFINE(ChargerController, Idle, FSMEvent){

    switch(ev->sig){

        case FSM_ENTRY_SIGNAL:
            state_timer = k_uptime_get();
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            if((k_uptime_get() - state_timer) >= CHARGER_CONTROLLER_ACTIVE_DURATION){
                FSM_TRANS(charger_controller_states::CHARGER_CONTROLLER_ACTIVE);
            }
            break;
    };
}

STATE_DEFINE(ChargerController, Active, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            if(charger_interface->start() != CHARGER_OK){
                LOG_ERR("Failed to start charger");
            }

            state_timer = k_uptime_get();
            break;
        
        case FSM_EXIT_SIGNAL:
            if(charger_interface->stop() != CHARGER_OK){
                LOG_ERR("Failed to stop charger");
            }
            break;

        case FSM_RUN_SIGNAL:
            if((k_uptime_get() - state_timer) >= CHARGER_CONTROLLER_ACTIVE_DURATION){
                FSM_TRANS(charger_controller_states::CHARGER_CONTROLLER_DONE);
            }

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
            FSM_TRANS(charger_controller_states::CHARGER_CONTROLLER_IDLE);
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
            FSM_TRANS(charger_controller_states::CHARGER_CONTROLLER_IDLE);
            break;
    };

}

ChargerController* ChargerController::get_instance(){

    static ChargerController charger_controller;
    return &charger_controller;
}

ChargerController::~ChargerController(){
    
}