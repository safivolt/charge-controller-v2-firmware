#ifndef _CHARGE_CONTROLLER_BATTERY_CONTROLLER_H
#define _CHARGE_CONTROLLER_BATTERY_CONTROLLER_H

#include "fsm.h"

typedef enum battery_controller_states {
    BATTERY_CONTROLLER_IDLE,
    BATTERY_CONTROLLER_CONFIG,
    BATTERY_CONTROLLER_ACTIVE,
    BATTERY_CONTROLLER_ERROR,
    BATTERY_CONTROLLER_MAX_STATES
}battery_controller_states_t;


class BatteryController : public FStateMachine {

    private:
        /* State duration tracker */
        unsigned long long state_timer = 0;

        /* Maximum number of states of the state machine*/
        unsigned int ST_MAX_STATES = BATTERY_CONTROLLER_MAX_STATES;

        STATE_DECLARE(BatteryController, Idle, FSMEvent)
        STATE_DECLARE(BatteryController, Config, FSMEvent)
        STATE_DECLARE(BatteryController, Active, FSMEvent)
        STATE_DECLARE(BatteryController, Error, FSMEvent)

        BEGIN_STATE_MAP
        STATE_MAP_ENTRY(&Idle)
        STATE_MAP_ENTRY(&Config)
        STATE_MAP_ENTRY(&Active)
        STATE_MAP_ENTRY(&Error)
        END_STATE_MAP

        /**
         * @brief Construct a new Battery Controller object
         * 
         */
        BatteryController();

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