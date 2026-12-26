#ifndef _CHARGE_CONTROLLER_CHARGER_CONTROLLER_H
#define _CHARGE_CONTROLLER_CHARGER_CONTROLLER_H

#include "fsm.h"
#include <charger_interface.h>

#include <fsm_signals.h>

typedef enum charger_controller_states {
    CHARGER_CONTROLLER_IDLE,
    CHARGER_CONTROLLER_ACTIVE,
    CHARGER_CONTROLLER_DONE,
    CHARGER_CONTROLLER_ERROR,
    CHARGER_CONTROLLER_MAX_STATES
}charger_controller_states_t;


class ChargerController : public FStateMachine {

    private:

        /* State duration tracker */
        int64_t state_timer = 0;

        /* Maximum number of states of the state machine */
        unsigned int ST_MAX_STATES = charger_controller_states::CHARGER_CONTROLLER_MAX_STATES;

        STATE_DECLARE(ChargerController, Idle, FSMEvent);
        STATE_DECLARE(ChargerController, Active, FSMEvent);
        STATE_DECLARE(ChargerController, Done, FSMEvent);
        STATE_DECLARE(ChargerController, Error, FSMEvent);

        BEGIN_STATE_MAP
        STATE_MAP_ENTRY(&Idle)
        STATE_MAP_ENTRY(&Active)
        STATE_MAP_ENTRY(&Done)
        STATE_MAP_ENTRY(&Error)
        END_STATE_MAP

        /**
         * @brief Construct a new Charger Controller object
         * 
         */
        ChargerController();

        /**
         * @brief interface to handle charging;
         * 
         */
        ChargerInterface* charger_interface = nullptr;

        /**
         * @brief Info received from the charger
         * 
         */
        charger_data_t charger_data;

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
         * @brief Get the default instance of the ChargerController
         * 
         * @return ChargerController* default instance of the charger controller
         */
        static ChargerController* get_instance();

        /**
         * @brief Destroy the Charger Controller object
         * 
         */
        ~ChargerController();

};


#endif //_CHARGE_CONTROLLER_CHARGER_CONTROLLER_H