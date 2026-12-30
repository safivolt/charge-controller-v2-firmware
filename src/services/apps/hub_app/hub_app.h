#ifndef _CHARGE_CONTROLLER_HUB_APP_H
#define _CHARGE_CONTROLLER_HUB_APP_H

#include "fsm.h"

#include <fsm_signals.h>

#include <safitalk_interface.h>
#include <battery_interface.h>
#include <meter_interface.h>
#include <data_interface.h>


enum hub_app_errors : unsigned int {
    HUB_APP_OK,
    HUB_APP_ERROR_TRANSMIT_FAIL,
    HUB_APP_ERROR_PARSING,
};

/**
 * @brief Hub App States
 */
typedef enum hub_app_states {
    HUB_APP_IDLE,
    HUB_APP_RUN,
    HUB_APP_ERROR,
    HUB_APP_MAX_STATES,
}hub_app_states_t;

/**
 * @brief Store battery telemetry data
 */
typedef struct battery_telemetry_data {
    battery_telemetry_t telemetry;
    int64_t timestamp;
}battery_telemetry_data_t;

/**
 * @brief Store meter telemetry data
 */
typedef struct meter_telemetry_data {
    meter_telemetry_t telemetry;
    int64_t timestamp;
}meter_telemetry_data_t;

/**
 * @brief Store data required by the hub
 */
typedef struct hub_data{
    battery_telemetry_data_t _battery_telemetry;
    meter_telemetry_data_t _meter_telemetry;
    safitalk_charge_state_t _charge_state; /* kept until the next session starts */
}hub_data_t;

/**
 * @brief Event sent when a heartbeat from the hub has a price per kWh
 */
class HubPriceEvent : public FSMEvent {

    public:
        HubPriceEvent(double price_kwh) : FSMEvent(cc_fsm_signals::FSM_SIGNAL_HUB_PRICE),
                                                                        price_kwh(price_kwh)
        {

        }

        double price_kwh; /* KSh per kWh, always more than 0 */
};

/* Function callback to assist in getting frame data */
typedef unsigned int (*packet_callback_t)(uint8_t* buffer, uint8_t &len);

/**
 * @brief Hub Application Class
 */
class HubApp : public FStateMachine {

    private:
        /* Safitalk communication interface */
        SafiTalkInterface* _safitalk = nullptr;

        /* charge controller device uid */
        uint64_t _device_uid;

        /* Data to be shared with the Hub */
        hub_data_t _hub_data = {};

        /* Uptime of the last heartbeat from the hub (or of start-up, before the first one) */
        int64_t _last_heartbeat_ms = 0;

        /* True once FSM_SIGNAL_OFFLINE has been sent, until the next heartbeat */
        bool _offline_reported = false;

        /* Maximum number of states of the state machine */
        unsigned int ST_MAX_STATES = hub_app_states::HUB_APP_MAX_STATES;

        STATE_DECLARE(HubApp, Idle, FSMEvent);
        STATE_DECLARE(HubApp, Run, FSMEvent);
        STATE_DECLARE(HubApp, Error, FSMEvent);

        BEGIN_STATE_MAP
        STATE_MAP_ENTRY(&Idle)
        STATE_MAP_ENTRY(&Run)
        STATE_MAP_ENTRY(&Error)
        END_STATE_MAP

        /**
         * @brief Construct a new Hub App object
         * 
         */
        HubApp();

        /**
         * @brief Acknowledge a command frame
         * 
         * @param cb function to fetch reponse data
         * @return unsigned int 
         */
        unsigned int ack_frame(packet_callback_t cb);

        /**
         * @brief Store the charge state sent by the charge manager, for the heartbeat
         * 
         * @param ev received event
         */
        void _store_charge_state(const FSMEvent* ev);

        /**
         * @brief Send the price per kWh of a heartbeat command, if it has one, as a signal
         * 
         * @param ctx context of the received command
         */
        void _handle_heartbeat_data(const safitalk_rx_ctx_t &ctx);

        /**
         * @brief Handle the response of a heartbeat command;
         * 
         * @param ctx context of the received command
         * @return unsigned int  hub_app_error
         */
        unsigned int _handle_heartbeat_comand(safitalk_rx_ctx_t ctx);

        /**
         * @brief Handle response to start charging command
         * 
         * @param ctx context of the received command
         * @return unsigned int hub_app_error
         */
        unsigned int _handle_start_charging_command(safitalk_rx_ctx_t ctx);

        /**
         * @brief Handle response to stop charging command
         * 
         * @param ctx context of the received command
         * @return unsigned int hub_app_error
         */
        unsigned int _handle_stop_charging_command(safitalk_rx_ctx_t ctx);

        /**
         * @brief Handle response to charge status command
         * 
         * @param ctx context of the received command
         * @return unsigned int hub_app_error
         */
        unsigned int _handle_charge_status_command(safitalk_rx_ctx_t ctx);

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
         * @brief Get the default instance of the Hub App
         * 
         * @return HubApp* default instance of the Hub App
         */
        static HubApp* get_instance();

        /**
         * @brief Destroy the Hub App object
         * 
         */
        ~HubApp();

};

#endif //_CHARGE_CONTROLLER_HUB_APP_H
