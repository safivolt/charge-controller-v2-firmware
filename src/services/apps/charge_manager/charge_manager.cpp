#include <zephyr/logging/log.h>

#include <charge_manager.h>
#include <event_dispatcher.h>
#include <battery_controller.h>

#include <config.h>

#include <string.h>

LOG_MODULE_REGISTER(cc_charge_manager, LOG_LEVEL_DBG);

#define CHARGE_CONTROLLER_PRECHARGING_WAIT_TIME 20000
#define CHARGE_CONTROLLER_POSTCHARGING_WAIT_TIME 20000
#define CHARGE_CONTROLLER_MOCK_CHARGING_DURATION 30000

/* Time without a good meter reading that ends a session. One reading takes about 2 s */
#define CHARGE_CONTROLLER_METER_TIMEOUT_MS 10000

/* Time for the RS485 power control pin to reach its level before it is read back */
#define RS485_POWER_PIN_SETTLE_US 10


static const char* charge_manager_state_parser(unsigned int state){

    switch(state){
        case charge_manager_states::CHARGE_MANAGER_IDLE:
            return "CHARGE_MANAGER_IDLE";
        case charge_manager_states::CHARGE_MANAGER_PRE_CHARGING:
            return "CHARGE_MANAGER_PRE_CHARGING";
        case charge_manager_states::CHARGE_MANAGER_CHARGING:
            return "CHARGE_MANAGER_CHARGING";
        case charge_manager_states::CHARGE_MANAGER_POST_CHARGING:
            return "CHARGE_MANAGER_POST_CHARGING";
        case charge_manager_states::CHARGE_MANAGER_DONE:
            return "CHARGE_MANAGER_DONE";
        case charge_manager_states::CHARGE_MANAGER_ERROR:
            return "CHARGE_MANAGER_ERROR";
        default:
            return "UNKNOWN_STATE";
    };

    return "UNKNOWN";
}

ChargeManager::ChargeManager(): FStateMachine(charge_manager_states::CHARGE_MANAGER_MAX_STATES,
                                                    charge_manager_states::CHARGE_MANAGER_IDLE,
                                                    "CHARGE_MANAGER_FSM",
                                                    charge_manager_state_parser),
                                RS485_power_ctrl(rs485_pwr_ctrl_dev),
                                CAN_pwr_ctrl(can_pwr_ctrl_dev)
                                                    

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
    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY);

    k_event_init(&_response_signal_evt);

    /* The RS485 and CAN transceivers stay powered from here on, in every state */
    if(RS485_power_ctrl.set_pin_state(rs485_pwr_ctrl_pin, true) != CC_GPIO_OK){
        LOG_ERR("Failed to enable RS485 power control");
        err = FSM_ERROR;
    }

    if(CAN_pwr_ctrl.set_pin_state(can_pwr_ctrl_pin, true) != CC_GPIO_OK){
        LOG_ERR("Failed to enable CAN power control");
        err = FSM_ERROR;
    }

    return err;
}

fsm_error_t ChargeManager::run(){

    return FStateMachine::run();
}

void ChargeManager::_reset_charge_state(){

    _charge_state = charge_state_t::CHARGE_STATE_OK;
    FSMEventDispatcher::get_instance()->dispatch(std::make_shared<ChargeStateEvent>(_charge_state));
}

void ChargeManager::_set_charge_error(charge_state_t state){

    if(_charge_state != charge_state_t::CHARGE_STATE_OK){
        return;
    }

    _charge_state = state;
    FSMEventDispatcher::get_instance()->dispatch(std::make_shared<ChargeStateEvent>(_charge_state));
}

STATE_DEFINE(ChargeManager, Idle, FSMEvent){

    const ChargeStartEvent* _charge_start_event = nullptr;
    const MeterTelemetryEvent* _meter_telemetry_event = nullptr;

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            memset( (void*) &session_ctx, 0, sizeof(session_ctx));
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY:

            _meter_telemetry_event = static_cast<const MeterTelemetryEvent*>(ev);

            if(_meter_telemetry_event == nullptr){
                LOG_ERR("Failed to parse meter telemetry data");
            }

            _meter_telemetry = _meter_telemetry_event->telemetry;

            break;

        case FSM_SIGNAL_CHARGE_MANAGER_STOP_CHARGING:
            LOG_WRN("Received stop charging signal while in idle state");
            break;
        
        case FSM_SIGNAL_CHARGE_MANAGER_START_CHARGING:

            LOG_DBG("Received start charging signal");

            _charge_start_event = static_cast<const ChargeStartEvent*>(ev);

            if(_charge_start_event == nullptr){
                FSM_TRANS(charge_manager_states::CHARGE_MANAGER_ERROR);
                return;
            }
            
            session_ctx._start_charge_data = _charge_start_event->data;
            _reset_charge_state();

            if(session_ctx._start_charge_data.type == charge_type::CHARGE_TYPE_KWH){
                LOG_DBG("Starting charging session for %f kWh", session_ctx._start_charge_data.charge_kwh);
            }else if(session_ctx._start_charge_data.type == charge_type::CHARGE_TYPE_TIME){
                LOG_DBG("Starting charging session for %lld ms", session_ctx._start_charge_data.charge_time_ms);
            }else{
                LOG_ERR("Invalid charge type"); 
            }

            LOG_DBG("Session amount: %f", session_ctx._start_charge_data.amount);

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
            break;

        case FSM_SIGNAL_CHARGER_CONTROLLER_STARTED:
           k_event_post(&_response_signal_evt, BIT(response_events::RESPONSE_EVENT_CHARGER_CONTROLLER_STARTED));
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_ERROR:
            LOG_ERR("Battery controller error %u, charging not started", static_cast<const BatteryControllerErrorEvent*>(ev)->error);

            /* The run signal follows in this same pass: it must not see the battery as started */
            k_event_clear(&_response_signal_evt, BIT(response_events::RESPONSE_EVENT_BATTERY_CONTROLLER_STARTED));
            _set_charge_error(charge_state_t::CHARGE_STATE_BATTERY_ERROR);
            FSM_TRANS(charge_manager_states::CHARGE_MANAGER_ERROR);
            return;

        case FSM_SIGNAL_CHARGER_CONTROLLER_ERROR:
            LOG_ERR("Charger error, charging not started");

            /* As above: the run signal must not see the charger as started */
            k_event_clear(&_response_signal_evt, BIT(response_events::RESPONSE_EVENT_CHARGER_CONTROLLER_STARTED));
            _set_charge_error(charge_state_t::CHARGE_STATE_CHARGER_ERROR);
            FSM_TRANS(charge_manager_states::CHARGE_MANAGER_ERROR);
            return;

        case FSM_RUN_SIGNAL:

            if((k_uptime_get() - state_timer) >= CHARGE_CONTROLLER_PRECHARGING_WAIT_TIME){
                LOG_ERR("Precharge timeout");

                /* Blame the one that did not start */
                _set_charge_error(k_event_test(&_response_signal_evt, BIT(response_events::RESPONSE_EVENT_CHARGER_CONTROLLER_STARTED)) == 0
                                      ? charge_state_t::CHARGE_STATE_CHARGER_ERROR
                                      : charge_state_t::CHARGE_STATE_BATTERY_ERROR);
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

    const MeterTelemetryEvent* _meter_telemetry_event = nullptr;
    const BatteryTelemetryEvent* _battery_telemetry_event = nullptr;

    switch(ev->sig){

        case FSM_ENTRY_SIGNAL:

            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STARTED));
            state_timer = k_uptime_get();
            last_meter_reading_ms = state_timer;
            session_ctx.start_kwh = _meter_telemetry.kwh;

            LOG_DBG("Starting charging session at %f kWh", session_ctx.start_kwh);

            break;
        
        case FSM_EXIT_SIGNAL:
            /* Dispatch signal for charge controller and battery controller to stop running */
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_BATTERY_CONTROLLER_STOP));
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_CHARGER_CONTROLLER_STOP));

            break;
        
        case FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY:
            _battery_telemetry_event = static_cast<const BatteryTelemetryEvent*>(ev);
            
            break;

        case FSM_SIGNAL_CHARGER_CONTROLLER_GET_TELEMETRY:
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_ERROR:
            LOG_ERR("Battery controller error %u, ending the charging session", static_cast<const BatteryControllerErrorEvent*>(ev)->error);
            _set_charge_error(charge_state_t::CHARGE_STATE_BATTERY_ERROR);
            FSM_TRANS(charge_manager_states::CHARGE_MANAGER_ERROR);
            return;

        case FSM_SIGNAL_CHARGER_CONTROLLER_ERROR:
            LOG_ERR("Charger fault, ending the charging session");
            _set_charge_error(charge_state_t::CHARGE_STATE_CHARGER_ERROR);
            FSM_TRANS(charge_manager_states::CHARGE_MANAGER_ERROR);
            return;

        case FSM_SIGNAL_CHARGE_MANAGER_STOP_CHARGING:
            LOG_WRN("Received stop charging signal");
            FSM_TRANS(charge_manager_states::CHARGE_MANAGER_POST_CHARGING);
            return;
        
        case FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY:

            _meter_telemetry_event = static_cast<const MeterTelemetryEvent*>(ev);

            if(_meter_telemetry_event == nullptr){
                LOG_ERR("Failed to parse meter telemetry data");
            }

            _meter_telemetry = _meter_telemetry_event->telemetry;
            last_meter_reading_ms = k_uptime_get();

            session_ctx.energy_delivered = _meter_telemetry.kwh - session_ctx.start_kwh;

            if(session_ctx._start_charge_data.type == charge_type::CHARGE_TYPE_KWH){
               // LOG_DBG("Charging session progress: %f kWh / %f kWh", (session_ctx.energy_delivered), session_ctx._start_charge_data.charge_kwh);

                if((session_ctx.energy_delivered) > session_ctx._start_charge_data.charge_kwh){
                    FSM_TRANS(charge_manager_states::CHARGE_MANAGER_POST_CHARGING);
                    return;
                }
            }

            break;

        case FSM_RUN_SIGNAL:
            session_ctx.session_duration = (k_uptime_get() - state_timer);

            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<ChargeSessionDataEvent>(session_ctx.energy_delivered, session_ctx.session_duration,
                                                                                             session_ctx._start_charge_data.amount));

            /* Without the meter the energy is unknown, and a kWh limit would never be reached */
            if((k_uptime_get() - last_meter_reading_ms) >= CHARGE_CONTROLLER_METER_TIMEOUT_MS){
                LOG_ERR("No meter reading for %d ms, ending the charging session", CHARGE_CONTROLLER_METER_TIMEOUT_MS);
                _set_charge_error(charge_state_t::CHARGE_STATE_METER_ERROR);
                FSM_TRANS(charge_manager_states::CHARGE_MANAGER_ERROR);
                return;
            }

            if(session_ctx._start_charge_data.type == charge_type::CHARGE_TYPE_TIME){
                if(session_ctx.session_duration >= (int64_t) session_ctx._start_charge_data.charge_time_ms){
                    FSM_TRANS(charge_manager_states::CHARGE_MANAGER_POST_CHARGING);
                    return;
                }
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
            break;

        case FSM_SIGNAL_CHARGER_CONTROLLER_STOPPED:
            k_event_post(&_response_signal_evt, BIT(response_events::RESPONSE_EVENT_CHARGER_CONTROLLER_STOPPED));
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_ERROR:
            LOG_ERR("Received battery controller error status");
            _set_charge_error(charge_state_t::CHARGE_STATE_BATTERY_ERROR);
            break;

        case FSM_SIGNAL_CHARGER_CONTROLLER_ERROR:
            LOG_ERR("Charger did not confirm that it stopped");
            _set_charge_error(charge_state_t::CHARGE_STATE_CHARGER_ERROR);
            FSM_TRANS(charge_manager_states::CHARGE_MANAGER_ERROR);
            return;

        case FSM_RUN_SIGNAL:

            if((k_uptime_get() - state_timer) >= CHARGE_CONTROLLER_POSTCHARGING_WAIT_TIME){
                LOG_ERR("Postcharge timeout");

                /* Blame the one that did not stop */
                _set_charge_error(k_event_test(&_response_signal_evt, BIT(response_events::RESPONSE_EVENT_CHARGER_CONTROLLER_STOPPED)) == 0
                                      ? charge_state_t::CHARGE_STATE_CHARGER_ERROR
                                      : charge_state_t::CHARGE_STATE_BATTERY_ERROR);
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
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STOPPED));
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            FSM_TRANS(charge_manager_states::CHARGE_MANAGER_IDLE);
            break;
    };
}

STATE_DEFINE(ChargeManager, Error, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_BATTERY_CONTROLLER_STOP));
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_CHARGER_CONTROLLER_STOP));
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_CHARGE_MANAGER_CHARGING_ERROR));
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
    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY);

    /* The only place where transceiver power is turned off */
    if(CAN_pwr_ctrl.set_pin_state(can_pwr_ctrl_pin, false) != CC_GPIO_OK){
        LOG_ERR("Failed to disable CAN power control");
    }

    if(RS485_power_ctrl.set_pin_state(rs485_pwr_ctrl_pin, false) != CC_GPIO_OK){
        LOG_ERR("Failed to disable RS485 power control");
    }

}