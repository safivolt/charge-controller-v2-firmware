#include <zephyr/logging/log.h>
#include <zephyr/kernel.h>

#include <inttypes.h>
#include <math.h>
#include <zephyr/sys/printk.h>

#include <display_manager.h>
#include <display_ui.h>
#include <device_uid.h>
#include <meter_controller.h>
#include <battery_controller.h>
#include <charge_manager.h>
#include <hub_app.h>

LOG_MODULE_REGISTER(cc_display_manager, LOG_LEVEL_DBG);

#define SUPPORT_PHONE_NUMBER "+254 719 881 926"

/* Battery bars on the charging pages */
#define DISPLAY_MANAGER_BATTERY_BARS 5

/* Price in KSh per kWh used from start-up until the hub sends one in a heartbeat */
#define DEFAULT_PRICE_PER_KWH 50.00


/* Signals the display manager listens to */
static const cc_fsm_signals display_manager_signals[] = {
    cc_fsm_signals::FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY,
    cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY,
    cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_STARTED,
    cc_fsm_signals::FSM_SIGNAL_BATTERY_CONTROLLER_ERROR,
    cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_STARTED,
    cc_fsm_signals::FSM_SIGNAL_CHARGER_CONTROLLER_ERROR,
    cc_fsm_signals::FSM_SIGNAL_METER_CONTROLLER_ERROR,
    cc_fsm_signals::FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STARTED,
    cc_fsm_signals::FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STOPPED,
    cc_fsm_signals::FSM_SIGNAL_CHARGE_MANAGER_CHARGING_ERROR,
    cc_fsm_signals::FSM_SIGNAL_CHARGE_MANAGER_SESSION_DATA,
    cc_fsm_signals::FSM_SIGNAL_ONLINE,
    cc_fsm_signals::FSM_SIGNAL_OFFLINE,
    cc_fsm_signals::FSM_SIGNAL_HUB_PRICE,
};

static const char* display_manager_state_parser(unsigned int state){

    switch(state){
        case display_manager_states::DISPLAY_MANAGER_WELCOME:
            return "DISPLAY_MANAGER_WELCOME";
        case display_manager_states::DISPLAY_MANAGER_HOME_PAGE:
            return "DISPLAY_MANAGER_HOME_PAGE";
        case display_manager_states::DISPLAY_MANAGER_HOME_ERROR_PAGE:
            return "DISPLAY_MANAGER_HOME_ERROR_PAGE";
        case display_manager_states::DISPLAY_MANAGER_CHARGING_PAGE:
            return "DISPLAY_MANAGER_CHARGING_PAGE";
        case display_manager_states::DISPLAY_MANAGER_CHARGE_COMPLETE_PAGE:
            return "DISPLAY_MANAGER_CHARGE_COMPLETE_PAGE";
        case display_manager_states::DISPLAY_MANAGER_ERROR_PAGE:
            return "DISPLAY_MANAGER_ERROR_PAGE";
        case display_manager_states::DISPLAY_MANAGER_FIRMWARE_UPDATE_PAGE:
            return "DISPLAY_MANAGER_FIRMWARE_UPDATE_PAGE";
        default:
            return "UNKNOWN_STATE";
    };

    return "UNKNOWN";
}

DisplayManager::DisplayManager() : FStateMachine(display_manager_states::DISPLAY_MANAGER_MAX_STATES,
                                                display_manager_states::DISPLAY_MANAGER_WELCOME,
                                                "DISPLAY_MANAGER_FSM",
                                                display_manager_state_parser)
{

}

fsm_error_t DisplayManager::init(){

    fsm_error_t err = FStateMachine::init();

    if(display_ui_init() != 0){
        _display_ready = false;
        return FSM_ERROR;
    }

    _display_ready = true;
    _price_kwh = DEFAULT_PRICE_PER_KWH;
    _session_price_kwh = _price_kwh;

    set_support_phone(SUPPORT_PHONE_NUMBER);

    /* Shown in decimal. Elsewhere the UID is logged in hex */
    snprintk(_serial, sizeof(_serial), "%" PRIu32, (uint32_t) cc_get_device_uid());
    snprintk(_fw_version, sizeof(_fw_version), "v%d.%d.%d",
             FW_VERSION_MAJOR, FW_VERSION_MINOR, FW_VERSION_PATCH);

    for(cc_fsm_signals sig : display_manager_signals){
        subscribe_signal(sig);
    }

    return err;
}

fsm_error_t DisplayManager::run(){

    /* No panel, nothing to draw: LVGL has no display to render to */
    if(!_display_ready){
        return FSM_OK;
    }

    return FStateMachine::run();
}

void DisplayManager::set_support_phone(const std::string& phone){
    _support_phone = phone;
}

void DisplayManager::show_firmware_update(const std::string& current_version,
                                          const std::string& new_version, uint32_t countdown_s){

    /* Keep the countdown in uint32 milliseconds (~49 days) */
    const uint32_t max_s = UINT32_MAX / 1000U;

    _fw_update_current = current_version.empty() ? std::string(_fw_version) : current_version;
    _fw_update_new = new_version;
    _fw_update_countdown_ms = ((countdown_s > max_s) ? max_s : countdown_s) * 1000U;
    _fw_update_pending = true;
}

void DisplayManager::_show_firmware_update(){

    const display_ui_home_info_t info = _page_info();

    _fw_update_pending = false;

    display_ui_show_firmware_update_page(&info, _fw_update_current.c_str(),
                                         _fw_update_new.c_str());
    _state_entry_ms = k_uptime_get();
    _refresh_firmware_update();

    LOG_INF("Firmware update %s -> %s, restart in %u s", _fw_update_current.c_str(),
            _fw_update_new.c_str(), (unsigned int)(_fw_update_countdown_ms / 1000U));
}

void DisplayManager::_refresh_firmware_update(){

    const int64_t elapsed_ms = k_uptime_get() - _state_entry_ms;
    const uint32_t remaining_ms = (elapsed_ms >= (int64_t)_fw_update_countdown_ms)
                                      ? 0U
                                      : _fw_update_countdown_ms - (uint32_t)elapsed_ms;

    display_ui_firmware_update_update(remaining_ms, _fw_update_countdown_ms,
                                      _online, _update_available, _update_percent);
}

bool DisplayManager::_take_firmware_update_request(){

    if(!_fw_update_pending){
        return false;
    }

    FSM_TRANS(display_manager_states::DISPLAY_MANAGER_FIRMWARE_UPDATE_PAGE);
    return true;
}

bool DisplayManager::_store_meter_reading(const FSMEvent* ev){

    /* No RTTI: the signal identifies the event type */
    if(ev == nullptr || ev->sig != FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY){
        return false;
    }

    const MeterTelemetryEvent* meter_event = static_cast<const MeterTelemetryEvent*>(ev);

    _meter_kwh = meter_event->telemetry.kwh;
    _meter_kwh_valid = true;
    _meter_ok = true;
    _meter_failures = 0;

    return true;
}

bool DisplayManager::_store_battery_telemetry(const FSMEvent* ev){

    /* No RTTI: the signal identifies the event type */
    if(ev == nullptr || ev->sig != FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY){
        return false;
    }

    const BatteryTelemetryEvent* battery_event = static_cast<const BatteryTelemetryEvent*>(ev);
    double soc = battery_event->telemetry.soc;

    if(!isfinite(soc)){
        return false;
    }

    soc = (soc < 0.0) ? 0.0 : (soc > 100.0) ? 100.0 : soc;

    /* One bar per started 20%: 1-20% -> 1 bar ... 81-100% -> 5 bars */
    _battery_level = (uint8_t) ceil(soc / (100.0 / DISPLAY_MANAGER_BATTERY_BARS));
    _fully_charged = soc >= 100.0;

    return true;
}

bool DisplayManager::_store_device_state(const FSMEvent* ev){

    if(ev == nullptr){
        return false;
    }

    switch(ev->sig){
        case FSM_SIGNAL_BATTERY_CONTROLLER_STARTED:
            _bms_ok = true;
            return true;

        case FSM_SIGNAL_BATTERY_CONTROLLER_ERROR:
            _bms_ok = false;
            return true;

        /* The page has no charger card: its faults are shown on the controller's */
        case FSM_SIGNAL_CHARGER_CONTROLLER_STARTED:
            _controller_ok = true;
            return true;

        case FSM_SIGNAL_CHARGER_CONTROLLER_ERROR:
            _controller_ok = false;
            return true;

        /* Set back to OK by the next reading, in _store_meter_reading() */
        case FSM_SIGNAL_METER_CONTROLLER_ERROR:
            _meter_ok = false;
            _meter_failures++;
            return true;

        default:
            return false;
    }
}

bool DisplayManager::_store_session_data(const FSMEvent* ev){

    /* No RTTI: the signal identifies the event type */
    if(ev == nullptr || ev->sig != FSM_SIGNAL_CHARGE_MANAGER_SESSION_DATA){
        return false;
    }

    const ChargeSessionDataEvent* session_event = static_cast<const ChargeSessionDataEvent*>(ev);

    /* A meter that steps back must not show negative energy */
    _session_energy_kwh = (session_event->energy_kwh > 0.0) ? session_event->energy_kwh : 0.0;
    _session_duration_ms = session_event->duration;
    _session_max_amount_ksh = session_event->amount;

    return true;
}

bool DisplayManager::_store_charging_state(const FSMEvent* ev){

    if(ev == nullptr){
        return false;
    }

    switch(ev->sig){
        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STARTED:
            /* New session: forget the previous one's totals */
            _charging = true;
            _session_energy_kwh = 0.0;
            _session_duration_ms = 0;
            _session_max_amount_ksh = 0.0;
            _session_price_kwh = _price_kwh;
            return true;

        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STOPPED:
        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_ERROR:
            _charging = false;
            return true;

        default:
            return false;
    }
}

bool DisplayManager::_store_link_state(const FSMEvent* ev){

    if(ev == nullptr){
        return false;
    }

    bool online;

    switch(ev->sig){
        case FSM_SIGNAL_ONLINE:
            online = true;
            break;
        case FSM_SIGNAL_OFFLINE:
            online = false;
            break;
        default:
            return false;
    }

    _hub_lost = !online;

    /* ONLINE arrives with every heartbeat: only a change needs a redraw */
    if(online == _online){
        return false;
    }

    _online = online;
    return true;
}

bool DisplayManager::_store_price(const FSMEvent* ev){

    /* No RTTI: the signal identifies the event type */
    if(ev == nullptr || ev->sig != FSM_SIGNAL_HUB_PRICE){
        return false;
    }

    const double price_kwh = static_cast<const HubPriceEvent*>(ev)->price_kwh;

    /* The price arrives with every heartbeat: only a change needs a redraw */
    if(price_kwh == _price_kwh){
        return false;
    }

    LOG_INF("Price per kWh %.2f -> %.2f", _price_kwh, price_kwh);
    _price_kwh = price_kwh;

    if(_charging){
        _session_price_kwh = price_kwh;
    }

    return true;
}

display_ui_home_info_t DisplayManager::_page_info() const {

    const display_ui_home_info_t info = {
        .serial = _serial,
        .fw_version = _fw_version,
    };

    return info;
}

double DisplayManager::_session_amount_ksh() const {

    /* NaN price (unknown tariff) gives a NaN amount, shown as "--" */
    const double amount_ksh = _session_energy_kwh * _session_price_kwh;

    /* Never show more than the session was started for */
    if(_session_max_amount_ksh > 0.0 && amount_ksh > _session_max_amount_ksh){
        return _session_max_amount_ksh;
    }

    return amount_ksh;
}

void DisplayManager::_refresh_home(){

    display_ui_home_update(_meter_kwh_valid ? _meter_kwh : (double)NAN, _price_kwh,
                           _online, _update_available, _update_percent);
}

void DisplayManager::_refresh_charging(){

    display_ui_charging_update(_battery_level, _fully_charged, _session_energy_kwh,
                               _session_amount_ksh(), _session_price_kwh, _online,
                               _update_available, _update_percent);
}

void DisplayManager::_refresh_charge_complete(){

    display_ui_charge_complete_update(_battery_level, _session_energy_kwh, _session_amount_ksh(),
                                      _online, _update_available, _update_percent);
}

void DisplayManager::_refresh_error(){

    display_ui_error_update(_controller_ok, _meter_ok, _bms_ok,
                            _online, _update_available, _update_percent);
}

STATE_DEFINE(DisplayManager, Welcome, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            display_ui_show_welcome_page(DISPLAY_MANAGER_WELCOME_DURATION_MS, _serial);
            _state_entry_ms = k_uptime_get();
            break;

        case FSM_EXIT_SIGNAL:
            break;

        /* Keep everything for the page that follows the welcome */
        case FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY:
            _store_meter_reading(ev);
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_STARTED:
        case FSM_SIGNAL_BATTERY_CONTROLLER_ERROR:
        case FSM_SIGNAL_CHARGER_CONTROLLER_STARTED:
        case FSM_SIGNAL_CHARGER_CONTROLLER_ERROR:
        case FSM_SIGNAL_METER_CONTROLLER_ERROR:
            _store_device_state(ev);
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY:
            _store_battery_telemetry(ev);
            break;

        case FSM_SIGNAL_CHARGE_MANAGER_SESSION_DATA:
            _store_session_data(ev);
            break;

        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STARTED:
        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STOPPED:
        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_ERROR:
            _store_charging_state(ev);
            break;

        /* The welcome page has no status bar; the next page shows the state */
        case FSM_SIGNAL_ONLINE:
        case FSM_SIGNAL_OFFLINE:
            _store_link_state(ev);
            break;

        case FSM_SIGNAL_HUB_PRICE:
            _store_price(ev);
            break;

        case FSM_RUN_SIGNAL:
            if((k_uptime_get() - _state_entry_ms) >= DISPLAY_MANAGER_WELCOME_DURATION_MS){
                // _fw_update_pending = true;
                // if(_take_firmware_update_request()){
                //     break;
                // }
                FSM_TRANS(_charging ? display_manager_states::DISPLAY_MANAGER_CHARGING_PAGE
                                    : _home_page_state());
            }
            break;
    };
}

display_manager_states_t DisplayManager::_home_page_state() const {

    if(_hub_lost || _meter_failures >= DISPLAY_MANAGER_METER_FAULT_READINGS){
        return display_manager_states::DISPLAY_MANAGER_HOME_ERROR_PAGE;
    }

    return display_manager_states::DISPLAY_MANAGER_HOME_PAGE;
}

void DisplayManager::_handle_home_event(const FSMEvent* ev){

    switch(ev->sig){
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY:
            if(_store_meter_reading(ev)){
                _refresh_home();
                display_ui_meter_received();
            }
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_STARTED:
        case FSM_SIGNAL_BATTERY_CONTROLLER_ERROR:
        case FSM_SIGNAL_CHARGER_CONTROLLER_STARTED:
        case FSM_SIGNAL_CHARGER_CONTROLLER_ERROR:
        case FSM_SIGNAL_METER_CONTROLLER_ERROR:
            _store_device_state(ev);
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY:
            _store_battery_telemetry(ev);
            break;

        case FSM_SIGNAL_CHARGE_MANAGER_SESSION_DATA:
            _store_session_data(ev);
            break;

        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STARTED:
            _store_charging_state(ev);
            _leaving_home = true;
            FSM_TRANS(display_manager_states::DISPLAY_MANAGER_CHARGING_PAGE);
            break;

        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STOPPED:
        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_ERROR:
            _store_charging_state(ev);
            _leaving_home = true;
            FSM_TRANS(display_manager_states::DISPLAY_MANAGER_ERROR_PAGE);
            break;

        case FSM_SIGNAL_ONLINE:
        case FSM_SIGNAL_OFFLINE:
            if(_store_link_state(ev)){
                _refresh_home();
            }
            break;

        case FSM_SIGNAL_HUB_PRICE:
            if(_store_price(ev)){
                _refresh_home();
            }
            break;

        case FSM_RUN_SIGNAL:
            if(_take_firmware_update_request()){
                break;
            }

            /* The run signal follows the others in the same pass: do not undo their page change */
            if(!_leaving_home && _home_page_state() != GetCurrentState()){
                FSM_TRANS(_home_page_state());
            }
            break;
    };
}

STATE_DEFINE(DisplayManager, HomePage, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL: {
            const display_ui_home_info_t info = _page_info();

            display_ui_show_home_page(&info);
            _refresh_home();
            _leaving_home = false;

            _state_entry_ms = k_uptime_get();
            break;
        }

        default:
            _handle_home_event(ev);
            break;
    };
}

STATE_DEFINE(DisplayManager, HomeErrorPage, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL: {
            const display_ui_home_info_t info = _page_info();

            display_ui_show_home_error_page(&info);
            _refresh_home();
            _leaving_home = false;

            LOG_WRN("Home error page: hub %s, meter %s", _hub_lost ? "offline" : "online",
                    (_meter_failures >= DISPLAY_MANAGER_METER_FAULT_READINGS) ? "not read" : "OK");

            _state_entry_ms = k_uptime_get();
            break;
        }

        default:
            _handle_home_event(ev);
            break;
    };
}

STATE_DEFINE(DisplayManager, ChargingPage, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL: {
            const display_ui_home_info_t info = _page_info();

            display_ui_show_charging_page(&info);
            _refresh_charging();

            _state_entry_ms = k_uptime_get();
            break;
        }

        case FSM_EXIT_SIGNAL:
            break;

        case FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY:
            /* Session energy comes from SESSION_DATA; keep the reading for the home
             * page and show that one arrived on the energy card's dots.
             */
            if(_store_meter_reading(ev)){
                display_ui_meter_received();
            }
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_STARTED:
        case FSM_SIGNAL_BATTERY_CONTROLLER_ERROR:
        case FSM_SIGNAL_CHARGER_CONTROLLER_STARTED:
        case FSM_SIGNAL_CHARGER_CONTROLLER_ERROR:
        case FSM_SIGNAL_METER_CONTROLLER_ERROR:
            _store_device_state(ev);
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY:
            if(_store_battery_telemetry(ev)){
                _refresh_charging();
            }
            break;

        case FSM_SIGNAL_CHARGE_MANAGER_SESSION_DATA:
            if(_store_session_data(ev)){
                _refresh_charging();
            }
            break;

        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STARTED:
            _store_charging_state(ev);
            _refresh_charging();
            break;

        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STOPPED:
            _store_charging_state(ev);
            FSM_TRANS(display_manager_states::DISPLAY_MANAGER_CHARGE_COMPLETE_PAGE);
            break;

        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_ERROR:
            LOG_WRN("Charging session error");
            _store_charging_state(ev);
            FSM_TRANS(display_manager_states::DISPLAY_MANAGER_ERROR_PAGE);
            break;

        case FSM_SIGNAL_ONLINE:
        case FSM_SIGNAL_OFFLINE:
            if(_store_link_state(ev)){
                _refresh_charging();
            }
            break;

        case FSM_SIGNAL_HUB_PRICE:
            if(_store_price(ev)){
                _refresh_charging();
            }
            break;

        case FSM_RUN_SIGNAL:
            _take_firmware_update_request();
            break;
    };
}

STATE_DEFINE(DisplayManager, ChargeCompletePage, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL: {
            const display_ui_home_info_t info = _page_info();

            display_ui_show_charge_complete_page(&info);
            _refresh_charge_complete();

            LOG_INF("Session complete: %.3f kWh in %lld s", _session_energy_kwh,
                    _session_duration_ms / 1000);

            _state_entry_ms = k_uptime_get();
            break;
        }

        case FSM_EXIT_SIGNAL:
            break;

        /* The session totals are final; only keep live data for the next page */
        case FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY:
            _store_meter_reading(ev);
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_STARTED:
        case FSM_SIGNAL_BATTERY_CONTROLLER_ERROR:
        case FSM_SIGNAL_CHARGER_CONTROLLER_STARTED:
        case FSM_SIGNAL_CHARGER_CONTROLLER_ERROR:
        case FSM_SIGNAL_METER_CONTROLLER_ERROR:
            _store_device_state(ev);
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY:
            _store_battery_telemetry(ev);
            break;

        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STARTED:
            _store_charging_state(ev);
            FSM_TRANS(display_manager_states::DISPLAY_MANAGER_CHARGING_PAGE);
            break;

        case FSM_SIGNAL_ONLINE:
        case FSM_SIGNAL_OFFLINE:
            if(_store_link_state(ev)){
                _refresh_charge_complete();
            }
            break;

        case FSM_SIGNAL_HUB_PRICE:
            _store_price(ev);
            break;

        case FSM_RUN_SIGNAL:
            if(_take_firmware_update_request()){
                break;
            }
            if((k_uptime_get() - _state_entry_ms) >= DISPLAY_MANAGER_CHARGE_COMPLETE_DURATION_MS){
                FSM_TRANS(_home_page_state());
            }
            break;
    };
}

STATE_DEFINE(DisplayManager, ErrorPage, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL: {
            const display_ui_home_info_t info = _page_info();

            display_ui_show_error_page(&info, _support_phone.c_str());
            _refresh_error();

            LOG_WRN("Error page: controller %s, meter %s, BMS %s",
                    _controller_ok ? "OK" : "FAULT", _meter_ok ? "OK" : "FAULT",
                    _bms_ok ? "OK" : "FAULT");

            _state_entry_ms = k_uptime_get();
            break;
        }

        case FSM_EXIT_SIGNAL:
            break;

        /* Only the device states are live on this page; keep the rest for the next one */
        case FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY: {
            /* Keep showing a meter fault until the page closes, even if the meter recovers:
             * it may be what ended the session */
            const bool meter_ok = _meter_ok;

            _store_meter_reading(ev);
            _meter_ok = meter_ok;
            break;
        }

        case FSM_SIGNAL_BATTERY_CONTROLLER_STARTED:
        case FSM_SIGNAL_BATTERY_CONTROLLER_ERROR:
        case FSM_SIGNAL_CHARGER_CONTROLLER_STARTED:
        case FSM_SIGNAL_CHARGER_CONTROLLER_ERROR:
        case FSM_SIGNAL_METER_CONTROLLER_ERROR:
            if(_store_device_state(ev)){
                _refresh_error();
            }
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY:
            _store_battery_telemetry(ev);
            break;

        case FSM_SIGNAL_CHARGE_MANAGER_SESSION_DATA:
            _store_session_data(ev);
            break;

        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STARTED:
            _store_charging_state(ev);
            FSM_TRANS(display_manager_states::DISPLAY_MANAGER_CHARGING_PAGE);
            break;

        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STOPPED:
        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_ERROR:
            _store_charging_state(ev);
            break;

        case FSM_SIGNAL_ONLINE:
        case FSM_SIGNAL_OFFLINE:
            if(_store_link_state(ev)){
                _refresh_error();
            }
            break;

        case FSM_SIGNAL_HUB_PRICE:
            _store_price(ev);
            break;

        case FSM_RUN_SIGNAL:
            if(_take_firmware_update_request()){
                break;
            }
            if((k_uptime_get() - _state_entry_ms) >= DISPLAY_MANAGER_ERROR_DURATION_MS){
                FSM_TRANS(_home_page_state());
            }
            break;
    };
}

STATE_DEFINE(DisplayManager, FirmwareUpdatePage, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            _show_firmware_update();
            break;

        case FSM_EXIT_SIGNAL:
            break;

        /* The charger is about to restart; only keep data in case it does not */
        case FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY:
            _store_meter_reading(ev);
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_STARTED:
        case FSM_SIGNAL_BATTERY_CONTROLLER_ERROR:
        case FSM_SIGNAL_CHARGER_CONTROLLER_STARTED:
        case FSM_SIGNAL_CHARGER_CONTROLLER_ERROR:
        case FSM_SIGNAL_METER_CONTROLLER_ERROR:
            _store_device_state(ev);
            break;

        case FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY:
            _store_battery_telemetry(ev);
            break;

        case FSM_SIGNAL_CHARGE_MANAGER_SESSION_DATA:
            _store_session_data(ev);
            break;

        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STARTED:
        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STOPPED:
        case FSM_SIGNAL_CHARGE_MANAGER_CHARGING_ERROR:
            _store_charging_state(ev);
            break;

        /* Shown on the next tick: this page redraws its status bar on every run */
        case FSM_SIGNAL_ONLINE:
        case FSM_SIGNAL_OFFLINE:
            _store_link_state(ev);
            break;

        case FSM_SIGNAL_HUB_PRICE:
            _store_price(ev);
            break;

        case FSM_RUN_SIGNAL:
            /* A new request while shown: redraw with the new versions and countdown */
            if(_fw_update_pending){
                _show_firmware_update();
            } else {
                _refresh_firmware_update();
            }
            break;
    };
}

DisplayManager* DisplayManager::get_instance(){
    static DisplayManager display_manager;
    return &display_manager;
}

DisplayManager::~DisplayManager(){
    for(cc_fsm_signals sig : display_manager_signals){
        unsubscribe_signal(sig);
    }
}
