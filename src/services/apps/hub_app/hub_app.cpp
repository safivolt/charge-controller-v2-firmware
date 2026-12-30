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

#include <stdio.h>
#include <stdlib.h>

LOG_MODULE_REGISTER(cc_hub_app, LOG_LEVEL_DBG);

/* Time without a heartbeat from the hub after which FSM_SIGNAL_OFFLINE is sent */
#define HUB_HEARTBEAT_TIMEOUT_MS 20000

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
        case safitalk_charge_type::SAFITALK_CHARGE_TYPE_TIME:
            return charge_type::CHARGE_TYPE_TIME;
        case safitalk_charge_type::SAFITALK_CHARGE_TYPE_KWH:
            return charge_type::CHARGE_TYPE_KWH;
        default:
            break;
    };

    return 0XFF;
}

static safitalk_charge_state_t _charge_manager_to_safitalk_charge_state(charge_state_t state){

    switch(state){
        case charge_state_t::CHARGE_STATE_METER_ERROR:
            return safitalk_charge_state_t::SAFITALK_CHARGE_STATE_METER_ERROR;
        case charge_state_t::CHARGE_STATE_CHARGER_ERROR:
            return safitalk_charge_state_t::SAFITALK_CHARGE_STATE_CHARGER_ERROR;
        case charge_state_t::CHARGE_STATE_BATTERY_ERROR:
            return safitalk_charge_state_t::SAFITALK_CHARGE_STATE_BATTERY_ERROR;
        default:
            break;
    };

    return safitalk_charge_state_t::SAFITALK_CHARGE_STATE_OK;
}

/* The battery interface stores the serial as text, 8 hex digits for the SIM. 0 if it is not a hex number */
static uint32_t _battery_serial_to_number(const char* serial){

    char* end = nullptr;
    unsigned long number = strtoul(serial, &end, 16);

    return (*end == '\0') ? (uint32_t) number : 0;
}

HubApp::HubApp() : FStateMachine(hub_app_states::HUB_APP_MAX_STATES,
                                    hub_app_states::HUB_APP_IDLE,
                                    "HUB_APP_FSM",
                                    hub_app_state_parser)
{

}

fsm_error_t HubApp::init(){

    fsm_error_t err = FStateMachine::init();

    _device_uid = cc_get_device_uid();

    /* Counts from start-up, so that OFFLINE is also sent if no heartbeat ever arrives */
    _last_heartbeat_ms = k_uptime_get();

    _safitalk = SafiTalkInterface::get_instance();

    if(_safitalk->open() != SAFITALK_OK){
        return FSM_ERROR;
    }

    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY);
    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY);
    subscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGE_MANAGER_CHARGE_STATE);

    return err;
}


fsm_error_t HubApp::run(){

    return FStateMachine::run();
}

void HubApp::_store_charge_state(const FSMEvent* ev){

    _hub_data._charge_state = _charge_manager_to_safitalk_charge_state(static_cast<const ChargeStateEvent*>(ev)->state);
}

STATE_DEFINE(HubApp, Idle, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        /* Handled in every state: it is sent only once per change */
        case FSM_SIGNAL_CHARGE_MANAGER_CHARGE_STATE:
            _store_charge_state(ev);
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

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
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

        case FSM_SIGNAL_CHARGE_MANAGER_CHARGE_STATE:
            _store_charge_state(ev);
            break;

        case FSM_RUN_SIGNAL:
            /* Report the hub link lost once, after HUB_HEARTBEAT_TIMEOUT_MS without a heartbeat */
            if(!_offline_reported && (k_uptime_get() - _last_heartbeat_ms) >= HUB_HEARTBEAT_TIMEOUT_MS){
                LOG_WRN("No heartbeat from hub for %d ms, offline", HUB_HEARTBEAT_TIMEOUT_MS);
                FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_OFFLINE));
                _offline_reported = true;
            }

            /* Check if there are available frames from the hub */
            if(_safitalk->frame_available()){

                LOG_WRN("packet on safitalk interface");

                ret = _safitalk->receive_frame(receive_ctx);
                if(ret != SAFITALK_OK){
                    LOG_ERR("Failed to receive frame from safitalk interface, Err : %d", ret);
                    FSM_TRANS(hub_app_states::HUB_APP_ERROR);
                    return;
                }

                printf("[RX], op: %d, device_uid: 0x%016" PRIX64 ", session_uid: 0x%016" PRIX64 ", data_len: %d\t", receive_ctx.op, receive_ctx.device_uid, receive_ctx.session_uid, receive_ctx.data_len);
                /* Validate the serial of the received message */
                if(receive_ctx.device_uid != _device_uid){
                    return;
                }

                switch(receive_ctx.op){
                    case safitalk_commands::SAFITALK_CMD_HEARTBEAT:
                        _last_heartbeat_ms = k_uptime_get();
                        _offline_reported = false;
                        FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_ONLINE));

                        _handle_heartbeat_data(receive_ctx);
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

        case FSM_SIGNAL_CHARGE_MANAGER_CHARGE_STATE:
            _store_charge_state(ev);
            break;

        case FSM_RUN_SIGNAL:
            FSM_TRANS(hub_app_states::HUB_APP_IDLE);
            break;
    };
}

unsigned int HubApp::ack_frame(packet_callback_t cb){

    
    return HUB_APP_OK;
}

void HubApp::_handle_heartbeat_data(const safitalk_rx_ctx_t &ctx){

    /* The data is optional: a heartbeat without it keeps the current price */
    if(ctx.data_len == 0){
        return;
    }

    safitalk_data_packet_t data_pckt = {};
    heartbeat_data_t data;

    memcpy(data_pckt.data, ctx.data, ctx.data_len);
    data_pckt.len = ctx.data_len;

    if(DataInterface::get_instance()->parse_heartbeat_data_packet(data_pckt, data) != SAFITALK_DATA_OK){
        LOG_WRN("Heartbeat data too short: %d bytes, price not changed", ctx.data_len);
        return;
    }

    /* No price from the hub: the current one stays */
    if(data.price_per_kwh == 0){
        return;
    }

    FSMEventDispatcher::get_instance()->dispatch(std::make_shared<HubPriceEvent>((double) data.price_per_kwh / 100.0));
}

static safitalk_data_packet_t heartbeat_tx_pckt;

unsigned int HubApp::_handle_heartbeat_comand(safitalk_rx_ctx_t ctx){

    safitalk_heartbeat_telemetry_t telemetry = {
        .firmware_version_major = FW_VERSION_MAJOR,
        .firmware_version_minor = FW_VERSION_MINOR,
        .firmware_version_patch = FW_VERSION_PATCH,
        .is_charging = (uint8_t) (ChargeManager::get_instance()->GetCurrentState() == charge_manager_states::CHARGE_MANAGER_CHARGING || ChargeManager::get_instance()->GetCurrentState() == charge_manager_states::CHARGE_MANAGER_PRE_CHARGING),
        .charging_state = (uint8_t) _hub_data._charge_state,
        .battery_voltage_mv =  (uint32_t) (_hub_data._battery_telemetry.telemetry.voltage *1000),
        .battery_current_ma = (uint32_t) (_hub_data._battery_telemetry.telemetry.current *1000),
        .battery_soc = (uint32_t) _hub_data._battery_telemetry.telemetry.soc,
        .battery_soh = (uint32_t) _hub_data._battery_telemetry.telemetry.soh,
        .battery_cell_temp_c =(uint32_t) _hub_data._battery_telemetry.telemetry.cell_temp,
        .battery_env_temp_c = (uint32_t) _hub_data._battery_telemetry.telemetry.environment_temp,
        .battery_serial = _battery_serial_to_number(_hub_data._battery_telemetry.telemetry.info.serial),
        .meter_voltage_mv = (uint32_t) (_hub_data._meter_telemetry.telemetry.voltage *1000),
        .meter_current_ma = (uint32_t) (_hub_data._meter_telemetry.telemetry.current *1000),
        .meter_kwh = (uint32_t)( _hub_data._meter_telemetry.telemetry.kwh * 100),
        .meter_power_factor = (uint32_t) (_hub_data._meter_telemetry.telemetry.power_factor * 100),

    };

    if(DataInterface::get_instance()->create_heartbeat_packet(telemetry, heartbeat_tx_pckt) != SAFITALK_DATA_OK){
        FSM_TRANS(hub_app_states::HUB_APP_ERROR);
    }

    safitalk_tx_callback cb = [](uint8_t* data, uint8_t &len)->unsigned int {

        
        memcpy(data, heartbeat_tx_pckt.data, heartbeat_tx_pckt.len);
        len = heartbeat_tx_pckt.len;


        return SAFITALK_OK;
    };


    /* Send response to command */
    safitalk_cmd_ctx_t transmit_ctx = {
        .command = safitalk_commands::SAFITALK_CMD_ACK,
        .device_uid = cc_get_device_uid(),
        .session_uid = ctx.session_uid,
        .tx_cb = cb,
    };

    if (_safitalk->transmit_frame(transmit_ctx) != SAFITALK_OK){
        LOG_ERR("Failed to transmit heartbeat ack");
        return HUB_APP_ERROR_TRANSMIT_FAIL;
    }
    
    return HUB_APP_OK;
}

unsigned int HubApp::_handle_charge_status_command(safitalk_rx_ctx_t ctx){

    return HUB_APP_OK;
}

unsigned int HubApp::_handle_start_charging_command(safitalk_rx_ctx_t ctx){
    
    /* Decode and emit event with the start charging data if any */
    safitalk_data_packet_t data_pckt;

    memset(data_pckt.data, 0, sizeof(safitalk_data_packet_t));
    memcpy(data_pckt.data, ctx.data, ctx.data_len);

    data_pckt.len = ctx.data_len;
    
    safitalk_start_charge_cmd_t cmd;

    if(DataInterface::get_instance()->parse_charge_start_packet(data_pckt, cmd) != SAFITALK_DATA_OK){
        return HUB_APP_ERROR_PARSING;
    }

    start_charge_data_t start_charge = {
        .type =  (charge_type_t)_safitalk_to_charge_manager_charge_type(cmd.type),
        .charge_time_ms = cmd.duration_ms,
        .charge_kwh = (double) cmd.kwh / 100.0,
        .amount = (double) cmd.amount / 100.0,
    };

    /* Dispatch a start charging event */
    FSMEventDispatcher::get_instance()->dispatch(std::make_shared<ChargeStartEvent>(std::move(start_charge)));

    /* Send response to command */
    safitalk_cmd_ctx_t transmit_ctx = {
        .command = safitalk_commands::SAFITALK_CMD_ACK,
        .device_uid = cc_get_device_uid(),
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

    /* Dispatch a stop charging event */
    FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(FSM_SIGNAL_CHARGE_MANAGER_STOP_CHARGING));

     /* Send response to command */
    safitalk_cmd_ctx_t transmit_ctx = {
        .command = safitalk_commands::SAFITALK_CMD_ACK,
        .device_uid = cc_get_device_uid(),
        .session_uid = ctx.session_uid,
        .tx_cb = nullptr,
    };

    if (_safitalk->transmit_frame(transmit_ctx) != SAFITALK_OK){
        LOG_ERR("Failed to transmit stop charging ack");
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
    unsubscribe_signal(cc_fsm_signals::FSM_SIGNAL_CHARGE_MANAGER_CHARGE_STATE);

}