#ifndef _CHARGE_CONTROLLER_CHARGE_MANAGER_H
#define _CHARGE_CONTROLLER_CHARGE_MANAGER_H

#include <zephyr/kernel.h>
#include "fsm.h"
#include <fsm_signals.h>

#include <meter_controller.h>
#include <power_control.h>

/**
 * @brief Charge Manager states
 */
typedef enum charge_manager_states {
    CHARGE_MANAGER_IDLE,
    CHARGE_MANAGER_PRE_CHARGING,
    CHARGE_MANAGER_CHARGING,
    CHARGE_MANAGER_POST_CHARGING,
    CHARGE_MANAGER_DONE,
    CHARGE_MANAGER_ERROR,
    CHARGE_MANAGER_MAX_STATES
}charge_manager_states_t;

/**
 * @brief Charge manager response events
 */
enum response_events : unsigned int {
    RESPONSE_EVENT_BATTERY_CONTROLLER_STARTED,
    RESPONSE_EVENT_CHARGER_CONTROLLER_STARTED,
    RESPONSE_EVENT_BATTERY_CONTROLLER_STOPPED,
    RESPONSE_EVENT_CHARGER_CONTROLLER_STOPPED
};

/**
 * @brief Type of charging session
 */
typedef enum charge_type {
    CHARGE_TYPE_TIME,
    CHARGE_TYPE_KWH,
}charge_type_t;

/**
 * @brief Result of the current or last charging session
 */
typedef enum charge_state {
    CHARGE_STATE_OK,
    CHARGE_STATE_METER_ERROR,
    CHARGE_STATE_CHARGER_ERROR,
    CHARGE_STATE_BATTERY_ERROR,
}charge_state_t;

/**
 * @brief Data used to start a charging session
 */
typedef struct start_charge_data{
    charge_type_t type;
    uint64_t charge_time_ms;
    double charge_kwh;
    double amount; /* Money the session was started for. 0 if not known */
}start_charge_data_t;

/**
 * @brief Event to handle starting of a charging session
 * 
 */
class ChargeStartEvent : public FSMEvent {

    public: 
        ChargeStartEvent(start_charge_data_t data) : FSMEvent(cc_fsm_signals::FSM_SIGNAL_CHARGE_MANAGER_START_CHARGING),
                                                    data(data)
        {

        }
        
        start_charge_data_t data;
};

/**
 * @brief Event to handle charging session data, including energy delivered, duration and
 *        the amount the session was started for (0 if not known)
 * 
 */
class ChargeSessionDataEvent : public FSMEvent {

    public:
        ChargeSessionDataEvent(double energy_kwh, int64_t duration, double amount) : FSMEvent(cc_fsm_signals::FSM_SIGNAL_CHARGE_MANAGER_SESSION_DATA),
                                                                        energy_kwh(energy_kwh),
                                                                        duration(duration),
                                                                        amount(amount)
        {

        }

        double energy_kwh;
        int64_t duration;
        double amount;
};

/**
 * @brief Event sent when the charge state changes: OK when a session starts, or what made it fail
 * 
 */
class ChargeStateEvent : public FSMEvent {

    public:
        ChargeStateEvent(charge_state_t state) : FSMEvent(cc_fsm_signals::FSM_SIGNAL_CHARGE_MANAGER_CHARGE_STATE),
                                                state(state)
        {

        }

        charge_state_t state;
};

/**
 * @brief Store the context of a charging session
 */
typedef struct charge_session_ctx {
    start_charge_data_t _start_charge_data;
    double start_kwh;
    int64_t session_duration;
    double energy_delivered;
    
}charge_session_ctx_t;

/**
 * @brief Charge Manager state machine class
 */
class ChargeManager : public FStateMachine {

    private:
        /* Event object to store responses from controllers */
        struct k_event _response_signal_evt;

        /* State duration tracker */
        int64_t state_timer = 0;

        /* Uptime of the last good meter reading in the session, or of its start */
        int64_t last_meter_reading_ms = 0;

        /* Result of the current or last session. Kept until the next session starts */
        charge_state_t _charge_state = charge_state_t::CHARGE_STATE_OK;

        PowerControl RS485_power_ctrl;

        /* SIM CAN transceiver power (PG3) */
        PowerControl CAN_pwr_ctrl;

        /* Context of current charging session */
        charge_session_ctx_t session_ctx;

        /* Meter telemetry data */
        meter_telemetry_t _meter_telemetry;

        /* Maximum number of states of the state machine */
        unsigned int ST_MAX_STATES = charge_manager_states::CHARGE_MANAGER_MAX_STATES;

        STATE_DECLARE(ChargeManager, Idle, FSMEvent);
        STATE_DECLARE(ChargeManager, PreCharging, FSMEvent);
        STATE_DECLARE(ChargeManager, Charging, FSMEvent);
        STATE_DECLARE(ChargeManager, PostCharging, FSMEvent);
        STATE_DECLARE(ChargeManager, Done, FSMEvent);
        STATE_DECLARE(ChargeManager, Error, FSMEvent);

        BEGIN_STATE_MAP
        STATE_MAP_ENTRY(&Idle)
        STATE_MAP_ENTRY(&PreCharging)
        STATE_MAP_ENTRY(&Charging)
        STATE_MAP_ENTRY(&PostCharging)
        STATE_MAP_ENTRY(&Done)
        STATE_MAP_ENTRY(&Error)
        END_STATE_MAP
        
        /**
         * @brief Construct a new Charge Manager object
         * 
         */
        ChargeManager();

        /**
         * @brief Set the charge state back to OK for a new session, and send it
         */
        void _reset_charge_state();

        /**
         * @brief Store and send what made the session fail. Only the first error of a session
         *        counts: later ones are usually caused by it
         *
         * @param state error to report
         */
        void _set_charge_error(charge_state_t state);

    public:

        /**
         * @brief Initialize State Machine
         * @return fsm_error_t init return status
         */
        fsm_error_t init();

        /**
         * @brief Run the state machine
         * 
         * @return fsm_error_t  run return status
         */
        fsm_error_t run();

        /**
         * @brief Get the default instance of the charge manager
         * 
         * @return ChargeManager* default instance of the charge manager
         */
        static ChargeManager* get_instance();

        /**
         * @brief Destroy the Charge Manager object
         * 
         */
        ~ChargeManager();

};

#endif //_CHARGE_CONTROLLER_CHARGE_MANAGER_H