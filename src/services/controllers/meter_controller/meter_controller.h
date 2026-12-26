#ifndef _CHARGER_CONTROLLER_METER_CONTROLLER_H
#define _CHARGER_CONTROLLER_METER_CONTROLLER_H

#include "fsm.h"
#include <fsm_signals.h>
#include <meter_interface.h>

typedef enum meter_controller_states {
    METER_CONTROLLER_IDLE,
    METER_CONTROLLER_ACTIVE,
    METER_CONTROLLER_DONE,
    METER_CONTROLLER_ERROR,
    METER_CONTROLLER_MAX_STATES
}meter_controller_states_t;

/**
 * @brief Event to transmit meter telemetry
 */
class MeterTelemetryEvent : public FSMEvent {
    public:
        MeterTelemetryEvent(meter_telemetry_t telemetry) : FSMEvent(cc_fsm_signals::FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY),
          telemetry(telemetry) {}

        meter_telemetry_t telemetry;
};

class MeterController : public FStateMachine {

    private:
        /* Interface to communicate with an energy meter */
        MeterInterface* _meter_interface = nullptr;

        /* maximum number of states of the state machine */
        unsigned int ST_MAX_STATES = meter_controller_states::METER_CONTROLLER_MAX_STATES;

        STATE_DECLARE(MeterController, Idle, FSMEvent);
        STATE_DECLARE(MeterController, Active, FSMEvent);
        STATE_DECLARE(MeterController, Done, FSMEvent);
        STATE_DECLARE(MeterController, Error, FSMEvent);

        BEGIN_STATE_MAP
        STATE_MAP_ENTRY(&Idle)
        STATE_MAP_ENTRY(&Active)
        STATE_MAP_ENTRY(&Done)
        STATE_MAP_ENTRY(&Error)
        END_STATE_MAP

        /**
         * @brief Construct a new Meter Controller object
         * 
         */
        MeterController();


    public:

        /**
         * @brief Initialize State Machine
         * 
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
         * @brief Get the default instance of the Meter Controller
         * 
         * @return MeterController* default instance of the meter controller
         */
        static MeterController* get_instance();

        /**
         * @brief Destroy the Meter Controller object
         * 
         */
        ~MeterController();

};


#endif //_CHARGER_CONTROLLER_METER_CONTROLLER_H