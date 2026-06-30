#include <zephyr/logging/log.h>
#include <zephyr/kernel.h>

#include <hub_app.h>
#include <event_dispatcher.h>
#include <device_uid.h>

#include "fsm_signals.h"
#include <battery_controller.h>
#include <meter_controller.h>
#include <charge_manager.h>

#include <data_interface.h>

LOG_MODULE_REGISTER(cc_hub_app, LOG_LEVEL_DBG);

static const char* hub_app_state_parser(unsigned int state){

    switch(state){
        case hub_app_states::HUB_APP_IDLE:
            return "HUB_APP_IDLE";
        case hub_app_states::HUB_APP_RUN:
            return "HUB_APP_RUN";
        case hub_app_states::HUB_APP_ERROR:
            return "HUB_APP_ERROR";
        default:
            return "UNKNOWN_STATE";
    };

    return "UNKNOWN";
}

static unsigned int _safitalk_to_charge_manager_charge_type(safitalk_charge_type_t type){

    switch(type){
        case safitalk_charge_type::CHARGE_TYPE_TIME:
            return charge_type::CHARGE_TYPE_TIME;
        case safitalk_charge_type::CHARGE_TYPE_KWH:
            return charge_type::CHARGE_TYPE_KWH;
        default:
            break;
    };

    return 0XFF;
}

HubApp::HubApp() : FStateMachine(hub_app_states::HUB_APP_MAX_STATES,
                                    hub_app_states::HUB_APP_IDLE,
                                    "HUB_APP_FSM",
                                    hub_app_state_parser)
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
    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY);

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
    const MeterTelemetryEvent* _meter_telemetry_event = nullptr;
    start_charge_data_t _start_data;

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            _start_data = {
                .type = charge_type::CHARGE_TYPE_KWH,
                .charge_time_ms = 0,
                .charge_kwh = 30.34,
            };

            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<ChargeStartEvent>(std::move(_start_data)));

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
        
        case FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY:
            _meter_telemetry_event = static_cast<const MeterTelemetryEvent*>(ev);

            if(_meter_telemetry_event == nullptr){
                FSM_TRANS(hub_app_states::HUB_APP_ERROR);
            }
        
            _hub_data._meter_telemetry.telemetry = _meter_telemetry_event->telemetry;
            _hub_data._meter_telemetry.timestamp = k_uptime_get();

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
    safitalk_data_packet_t data_pckt = {
        .data = ctx.data,
        .len = ctx.data_len
    };

    safitalk_start_charge_cmd_t cmd;

    if(DataInterface::get_instance()->parse_charge_start_packet(data_pckt, cmd) != SAFITALK_DATA_OK){
        return HUB_APP_ERROR_PARSING;
    }

    start_charge_data_t start_charge = {
        .type = _safitalk_to_charge_manager_charge_type(cmd.type),
        .charge_kwh = cmd.kwh / 100.0,
        .charge_time_ms = cmd.duration_ms
    };

    FSMEventDispatcher::get_instance()->dispatch(std::make_shared<ChargeStartEvent>(start_charge));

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
    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY);

}