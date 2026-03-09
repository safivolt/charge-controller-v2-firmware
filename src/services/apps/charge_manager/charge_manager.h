#ifndef _CHARGE_CONTROLLER_CHARGE_MANAGER_H
#define _CHARGE_CONTROLLER_CHARGE_MANAGER_H

#include "fsm.h"

#include <fsm_signals.h>

typedef enum charge_manager_states {
    CHARGE_MANAGER_IDLE,
    CHARGE_MANAGER_PRE_CHARGING,
    CHARGE_MANAGER_CHARGING,
    CHARGE_MANAGER_POST_CHARGING,
    CHARGE_MANAGER_DONE,
    CHARGE_MANAGER_ERROR,
    CHARGE_MANAGER_MAX_STATES
}charge_manager_states_t;


class ChargeManager : public FStateMachine {

    private:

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