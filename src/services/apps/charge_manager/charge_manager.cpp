#include <zephyr/logging/log.h>

#include <charge_manager.h>

#include <event_dispatcher.h>

LOG_MODULE_REGISTER(cc_charge_manager, LOG_LEVEL_DBG);

#define CHARGE_CONTROLLER_PRECHARGING_WAIT_TIME 10000
#define CHARGE_CONTROLLER_POSTCHARGING_WAIT_TIME 10000
#define CHARGE_CONTROLLER_MOCK_CHARGING_DURATION 30000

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
    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGE_MANAGER_START_CHARGING);
    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGE_MANAGER_STOP_CHARGING);

    k_event_init(&_response_signal_evt);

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
        
        case FSM_SIGNAL_CHARGE_MANAGER_START_CHARGING:
            FSM_TRANS(charge_manager_states::CHARGE_MANAGER_PRE_CHARGING);
            break;

        case FSM_RUN_SIGNAL:
            break;
    };
}

STATE_DEFINE(ChargeManager, PreCharging, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:

            state_timer = k_uptime_get();

            k_event_clear(&_response_signal_evt, BIT(response_events::RESPONSE_EVENT_BATTERY_CONTROLLER_STARTED) | BIT(response_events::RESPONSE_EVENT_CHARGER_CONTROLLER_STARTED));

            /* Dispatch signal for charge controller and battery controller to start charging session */
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_BATTERY_CONTROLLER_START));
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_CHARGER_CONTROLLER_START));

            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_STARTED:
            k_event_post(&_response_signal_evt, BIT(response_events::RESPONSE_EVENT_BATTERY_CONTROLLER_STARTED));
            LOG_INF("Battery started, flags now: 0x%x", k_event_test(&_response_signal_evt, UINT32_MAX));
            break;

        case FSM_SIGNAL_CHARGER_CONTROLLER_STARTED:
            k_event_post(&_response_signal_evt, BIT(response_events::RESPONSE_EVENT_CHARGER_CONTROLLER_STARTED));
            LOG_INF("Charger started, flags now: 0x%x", k_event_test(&_response_signal_evt, UINT32_MAX));
            break;

        case FSM_RUN_SIGNAL:

            if((k_uptime_get() - state_timer) >= CHARGE_CONTROLLER_PRECHARGING_WAIT_TIME){
                LOG_ERR("Precharge timeout");
                FSM_TRANS(charge_manager_states::CHARGE_MANAGER_ERROR);
                return;
            }

            if(k_event_test(&_response_signal_evt, 
                            BIT(response_events::RESPONSE_EVENT_BATTERY_CONTROLLER_STARTED) | BIT(response_events::RESPONSE_EVENT_CHARGER_CONTROLLER_STARTED))
                             == (BIT(response_events::RESPONSE_EVENT_BATTERY_CONTROLLER_STARTED) |
                                BIT(response_events::RESPONSE_EVENT_CHARGER_CONTROLLER_STARTED))){
                FSM_TRANS(charge_manager_states::CHARGE_MANAGER_CHARGING);
                return;
            }
            break;
    };
}

STATE_DEFINE(ChargeManager, Charging, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            state_timer = k_uptime_get();
            break;
        
        case FSM_EXIT_SIGNAL:
            /* Dispatch signal for charge controller and battery controller to stop running */
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_BATTERY_CONTROLLER_STOP));
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_CHARGER_CONTROLLER_STOP));

            break;
        
        case FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY:
            break;

        case FSM_SIGNAL_CHARGER_CONTROLLER_GET_TELEMETRY:
            break;

        case FSM_SIGNAL_CHARGE_MANAGER_STOP_CHARGING:
            FSM_TRANS(charge_manager_states::CHARGE_MANAGER_POST_CHARGING);
            break;

        case FSM_RUN_SIGNAL:
            /* Charge for a set period and time and stop */
            if((k_uptime_get() - state_timer) >= CHARGE_CONTROLLER_MOCK_CHARGING_DURATION){
                FSM_TRANS(charge_manager_states::CHARGE_MANAGER_POST_CHARGING);
                return;
            }
            break;
    };
}

STATE_DEFINE(ChargeManager, PostCharging, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            state_timer = k_uptime_get();

            k_event_clear(&_response_signal_evt, BIT(response_events::RESPONSE_EVENT_BATTERY_CONTROLLER_STOPPED) | BIT(response_events::RESPONSE_EVENT_CHARGER_CONTROLLER_STOPPED));
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_STOPPED:
            k_event_post(&_response_signal_evt, BIT(response_events::RESPONSE_EVENT_BATTERY_CONTROLLER_STOPPED));
            LOG_INF("Battery stopped, flags now: 0x%x", k_event_test(&_response_signal_evt, UINT32_MAX));
            break;

        case FSM_SIGNAL_CHARGER_CONTROLLER_STOPPED:
            k_event_post(&_response_signal_evt, BIT(response_events::RESPONSE_EVENT_CHARGER_CONTROLLER_STOPPED));
            LOG_INF("Charger stopped, flags now: 0x%x", k_event_test(&_response_signal_evt, UINT32_MAX));
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_ERROR:
            LOG_WRN("Received battery status");
            break;

        case FSM_RUN_SIGNAL:

            if((k_uptime_get() - state_timer) >= CHARGE_CONTROLLER_POSTCHARGING_WAIT_TIME){
                LOG_ERR("Postcharge timeout");
                FSM_TRANS(charge_manager_states::CHARGE_MANAGER_ERROR);
                return;
            }

            if(k_event_test(&_response_signal_evt, 
                            BIT(response_events::RESPONSE_EVENT_BATTERY_CONTROLLER_STOPPED) | BIT(response_events::RESPONSE_EVENT_CHARGER_CONTROLLER_STOPPED)
                            )  == (BIT(response_events::RESPONSE_EVENT_BATTERY_CONTROLLER_STOPPED) |
                                            BIT(response_events::RESPONSE_EVENT_CHARGER_CONTROLLER_STOPPED))){
                FSM_TRANS(charge_manager_states::CHARGE_MANAGER_DONE);
                return;
            }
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
            LOG_WRN("Charging session done");
            FSM_TRANS(charge_manager_states::CHARGE_MANAGER_IDLE);
            break;
    };
}

STATE_DEFINE(ChargeManager, Error, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_BATTERY_CONTROLLER_STOP));
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_CHARGER_CONTROLLER_STOP));
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            LOG_ERR("Charging session error");
            FSM_TRANS(charge_manager_states::CHARGE_MANAGER_IDLE);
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
    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGE_MANAGER_START_CHARGING);
    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGE_MANAGER_STOP_CHARGING);

}