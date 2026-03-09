#include <zephyr/logging/log.h>

#include <charge_manager.h>

#include <event_dispatcher.h>

LOG_MODULE_REGISTER(cc_charge_manager, LOG_LEVEL_DBG);

ChargeManager::ChargeManager(): FStateMachine(charge_manager_states::CHARGE_MANAGER_MAX_STATES,
                                                    charge_manager_states::CHARGE_MANAGER_IDLE,
                                                    "CHARGE_MANAGER_FSM")
{

}

fsm_error_t ChargeManager::init(){

    fsm_error_t err = FStateMachine::init();

    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_STARTED);
    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_STARTED);
    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_STOPPED);
    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_STOPPED);
    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY);
    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_GET_TELEMETRY);
    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_ERROR);
    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_ERROR);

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
            /* Dispatch signal for charge controller and battery controller to start charging session */
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_BATTERY_CONTROLLER_START));
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_CHARGER_CONTROLLER_START));

            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_STARTED:
            break;
        
        case FSM_SIGNAL_CHARGER_CONTROLLER_STARTED:
            break;

        case FSM_SIGNAL_CHARGER_CONTROLLER_ERROR;
            break;

        case FSM_SIGNAL_CHARGER_CONTROLLER_ERROR;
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
        
        case FSM_SIGNAL_CHARGER_CONTROLLER_ERROR;
            break;

        case FSM_SIGNAL_CHARGER_CONTROLLER_ERROR;
            break;

        case FSM_RUN_SIGNAL:
            break;
    };
}

STATE_DEFINE(ChargeManager, PostCharging, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            /* Dispatch signal for charge controller and battery controller to stop running */
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_BATTERY_CONTROLLER_STOP));
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_CHARGER_CONTROLLER_STOP));

            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_STOPPED:
            break;
        
        case FSM_SIGNAL_CHARGER_CONTROLLER_STOPPED:
            break;

        case FSM_SIGNAL_CHARGER_CONTROLLER_ERROR;
            break;

        case FSM_SIGNAL_CHARGER_CONTROLLER_ERROR;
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

    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_STARTED);
    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_STARTED);
    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_STOPPED);
    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_STOPPED);
    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY);
    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_GET_TELEMETRY);
    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_ERROR);
    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_ERROR);

}