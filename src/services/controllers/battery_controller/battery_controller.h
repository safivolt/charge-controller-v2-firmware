#ifndef _CHARGE_CONTROLLER_BATTERY_CONTROLLER_H
#define _CHARGE_CONTROLLER_BATTERY_CONTROLLER_H

#include <fsm.h>
#include <battery_interface.h>
#include <fsm_signals.h>

typedef enum battery_controller_states {
    BATTERY_CONTROLLER_IDLE,
    BATTERY_CONTROLLER_CONFIG,
    BATTERY_CONTROLLER_ACTIVE,
    BATTERY_CONTROLLER_DONE,
    BATTERY_CONTROLLER_ERROR,
    BATTERY_CONTROLLER_MAX_STATES
}battery_controller_states_t;


/**
 * @brief Event to transmit bettery telemetry
 * 
 */
class BatteryTelemetryEvent : public FSMEvent {
    public:
        BatteryTelemetryEvent(const battery_telemetry_t& telemetry)
        : FSMEvent(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY),
          telemetry(telemetry) {}

        BatteryTelemetryEvent(battery_telemetry_t&& telemetry)
        : FSMEvent(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY),
          telemetry(std::move(telemetry)) {}
          
        battery_telemetry_t telemetry;
};

/**
 * @brief Event to transmit controller error
 * 
 */
class BatteryControllerErrorEvent : public FSMEvent {
    public:
        BatteryControllerErrorEvent(unsigned int error) : FSMEvent(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_ERROR),
                                                            error(error){

        }
        unsigned int error;
};

/**
 * @brief Current context of the battery controller
 * 
 */
typedef struct battery_controller_ctx {
    unsigned int status;
}battery_controller_ctx_t;

/**
 * @brief Status of the battery controller
 * 
 */
enum battery_controller_status : unsigned int {
    BATTERY_CONTROLLER_OK,
    BATTERY_CONTROLLER_ERROR_INIT,
    BATTERY_CONTROLLER_ERROR_READ,
};

class BatteryController : public FStateMachine {

    private:
        /* Interface to handle communication with battery */
        BatteryInterface* battery_interface;

        /* Store the telemetry received */
        battery_telemetry_t telemetry;

        /* Current context of the battery controller */
        battery_controller_ctx_t ctx;

        /* State duration tracker */
        int64_t state_timer = 0;

        /* Battery reads that failed in a row */
        unsigned int read_failures = 0;

        /* Uptime of the last battery read */
        int64_t last_read_ms = 0;

        /* STOP received while still connecting to the battery */
        bool stop_requested = false;

        /* Maximum number of states of the state machine*/
        unsigned int ST_MAX_STATES = BATTERY_CONTROLLER_MAX_STATES;

        STATE_DECLARE(BatteryController, Idle, FSMEvent)
        STATE_DECLARE(BatteryController, Config, FSMEvent)
        STATE_DECLARE(BatteryController, Active, FSMEvent)
        STATE_DECLARE(BatteryController, Done, FSMEvent)
        STATE_DECLARE(BatteryController, Error, FSMEvent)

        BEGIN_STATE_MAP
        STATE_MAP_ENTRY(&Idle)
        STATE_MAP_ENTRY(&Config)
        STATE_MAP_ENTRY(&Active)
        STATE_MAP_ENTRY(&Done)
        STATE_MAP_ENTRY(&Error)
        END_STATE_MAP

        /**
         * @brief Construct a new Battery Controller object
         * 
         */
        BatteryController();

        /**
         * @brief Dump battery telemetry to the serial console
         * 
         * @param t battery telemetry
         */
        void dump_battery_telemetry(battery_telemetry_t *t);

        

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
         * @brief Get the default instance of BatteryController
         * 
         * @return MotorController* default instance of battery controller
         */
        static BatteryController* get_instance();

        /**
         * @brief Destroy the Motor Controller object
         * 
         */
        ~BatteryController();



};

#endif //_CHARGE_CONTROLLER_BATTERY_CONTROLLER