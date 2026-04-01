#include <zephyr/logging/log.h>
#include <zephyr/kernel.h>

#include <hub_app.h>
#include <event_dispatcher.h>
#include <device_uid.h>

#include "fsm_signals.h"
#include <battery_controller.h>

LOG_MODULE_REGISTER(cc_hub_app, LOG_LEVEL_DBG);

HubApp::HubApp() : FStateMachine(hub_app_states::HUB_APP_MAX_STATES,
                                    hub_app_states::HUB_APP_IDLE,
                                    "HUB_APP_FSM")
{

}

fsm_error_t HubApp::init(){

    fsm_error_t err = FStateMachine::init();

    _device_uid = get_device_uid();

    _safitalk = SafiTalkInterface::get_instance();

    if(_safitalk->open() != SAFITALK_OK){
        return FSM_ERROR;
    }

    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY);

    return err;
}


fsm_error_t HubApp::run(){

    return FStateMachine::run();
}

STATE_DEFINE(HubApp, Idle, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            /**
             * @brief [TODO] Handle any operations required before handling communication with the hub
             * 
             */
            FSM_TRANS(hub_app_states::HUB_APP_RUN);
            break;
    };
}

STATE_DEFINE(HubApp, Run, FSMEvent){
    safitalk_rx_ctx_t receive_ctx;
    unsigned int ret;
    const BatteryTelemetryEvent* _battery_telemetry_event = nullptr; 

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(cc_fsm_signals::FSM_SIGNAL_CHARGE_MANAGER_START_CHARGING));
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY:
            _battery_telemetry_event = static_cast<const BatteryTelemetryEvent*>(ev);

            if(_battery_telemetry_event == nullptr){
                FSM_TRANS(hub_app_states::HUB_APP_ERROR);
                return;
            }

            _hub_data._battery_telemetry.telemetry = _battery_telemetry_event->telemetry;
            _hub_data._battery_telemetry.timestamp = k_uptime_get();
            
            break;

        case FSM_RUN_SIGNAL:
            /* Check if there are available frames from the hub */
            if(_safitalk->frame_available()){

                ret = _safitalk->receive_frame(receive_ctx);
                if(ret != SAFITALK_OK){
                    LOG_ERR("Failed to receive frame from safitalk interface, Err : %d", ret);
                    FSM_TRANS(hub_app_states::HUB_APP_ERROR);
                    return;
                }

                /* Validate the serial of the received message */
                if(receive_ctx.device_uid != _device_uid){
                    return;
                }

                switch(receive_ctx.op){
                    case safitalk_commands::SAFITALK_CMD_HEARTBEAT:
                        _handle_heartbeat_comand(receive_ctx);
                        break;
                    case safitalk_commands::SAFITALK_CMD_CHARGE_STATUS:
                        _handle_charge_status_command(receive_ctx);
                        break;
                    case safitalk_commands::SAFITALK_CMD_START_CHARGING:
                        _handle_start_charging_command(receive_ctx);
                        break;
                    case safitalk_commands::SAFITALK_CMD_STOP_CHARGING:
                        _handle_stop_charging_command(receive_ctx);
                        break;
                    default:
                        break;
                };

            }
            
            break;
    };
}

STATE_DEFINE(HubApp, Error, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            FSM_TRANS(hub_app_states::HUB_APP_IDLE);
            break;
    };
}

unsigned int HubApp::ack_frame(packet_callback_t cb){


    return HUB_APP_OK;
}

unsigned int HubApp::_handle_heartbeat_comand(safitalk_rx_ctx_t ctx){
    
    return HUB_APP_OK;
}

unsigned int HubApp::_handle_charge_status_command(safitalk_rx_ctx_t ctx){

    return HUB_APP_OK;
}

unsigned int HubApp::_handle_start_charging_command(safitalk_rx_ctx_t ctx){
    
    /* Decode and emit event with the start charging data if any */

    /* Send response to command */
    safitalk_cmd_ctx_t transmit_ctx = {
        .command = safitalk_commands::SAFITALK_CMD_ACK,
        .device_uid = get_device_uid(),
        .session_uid = ctx.session_uid,
        .tx_cb = nullptr,
    };

    if (_safitalk->transmit_frame(transmit_ctx) != SAFITALK_OK){
        LOG_ERR("Failed to transmit start charging ack");
        return HUB_APP_ERROR_TRANSMIT_FAIL;
    }



    return HUB_APP_OK;
}

unsigned int HubApp::_handle_stop_charging_command(safitalk_rx_ctx_t ctx){

     /* Send response to command */
    safitalk_cmd_ctx_t transmit_ctx = {
        .command = safitalk_commands::SAFITALK_CMD_ACK,
        .device_uid = get_device_uid(),
        .session_uid = ctx.session_uid,
        .tx_cb = nullptr,
    };

    if (_safitalk->transmit_frame(transmit_ctx) != SAFITALK_OK){
        LOG_ERR("Failed to transmit start charging ack");
        return HUB_APP_ERROR_TRANSMIT_FAIL;
    }

    return HUB_APP_OK;
}

HubApp* HubApp::get_instance(){
    static HubApp hub_app;
    return &hub_app;
}

HubApp::~HubApp(){
    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_GET_TELEMETRY);
}