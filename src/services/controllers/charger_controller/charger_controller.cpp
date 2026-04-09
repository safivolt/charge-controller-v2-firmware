#include <zephyr/logging/log.h>

#include <charger_controller.h>
#include <ystech_charger.h>
#include <mock_charger_interface.h>

#include <event_dispatcher.h>

#define CHARGER_CONTROLLER_ACTIVE_DURATION 30000

LOG_MODULE_REGISTER(cc_charger_controller, LOG_LEVEL_DBG);

static const char* charger_controller_state_parser(unsigned int state){

    switch(state){
        case charger_controller_states::CHARGER_CONTROLLER_IDLE:
            return "CHARGER_CONTROLLER_IDLE";
        case charger_controller_states::CHARGER_CONTROLLER_ACTIVE:
            return "CHARGER_CONTROLLER_ACTIVE";
        case charger_controller_states::CHARGER_CONTROLLER_DONE:
            return "CHARGER_CONTROLLER_DONE";
        case charger_controller_states::CHARGER_CONTROLLER_ERROR:
            return "CHARGER_CONTROLLER_ERROR";
        default:
            return "UNKNOWN_STATE";
    };

    return "UNKNOWN";
}

ChargerController::ChargerController() : FStateMachine(charger_controller_states::CHARGER_CONTROLLER_MAX_STATES,
                                                        charger_controller_states::CHARGER_CONTROLLER_IDLE,
                                                        "CHARGER_CONTROLLER_FSM",
                                                    charger_controller_state_parser)
{

}

fsm_error_t ChargerController::init(){

    fsm_error_t err = FStateMachine::init();

    charger_interface = MockChargerInterface::get_instance();

    if(charger_interface->open() != CHARGER_OK){
        LOG_ERR("Failed to open connection to charger");
        return FSM_ERROR;
    }

    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_START);
    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_STOP);
    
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

        case FSM_SIGNAL_CHARGER_CONTROLLER_START:
            FSM_TRANS(charger_controller_states::CHARGER_CONTROLLER_ACTIVE);
            return;

        case FSM_RUN_SIGNAL:
            break;
    };
}

STATE_DEFINE(ChargerController, Active, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_STARTED));
            
            if(charger_interface->start() != CHARGER_OK){
                LOG_ERR("Failed to start charger");
            }
            break;
        
        case FSM_EXIT_SIGNAL:

            if(charger_interface->stop() != CHARGER_OK){
                LOG_ERR("Failed to stop charger");
            }
            break;

        case FSM_SIGNAL_CHARGER_CONTROLLER_STOP:
            FSM_TRANS(charger_controller_states::CHARGER_CONTROLLER_DONE);
            return;

        case FSM_RUN_SIGNAL:

            break;
    };

}

STATE_DEFINE(ChargerController, Done, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_STOPPED));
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
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_ERROR));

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
    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_START);
    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_STOP);
}