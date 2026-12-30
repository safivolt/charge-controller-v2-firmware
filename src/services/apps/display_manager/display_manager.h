#ifndef _CHARGE_CONTROLLER_DISPLAY_MANAGER_H
#define _CHARGE_CONTROLLER_DISPLAY_MANAGER_H

#include "fsm.h"

#include <string>

#include <fsm_signals.h>
#include <display_ui.h>

/* How long the welcome page progress bar takes before the next page is shown. */
#define DISPLAY_MANAGER_WELCOME_DURATION_MS 3000

/* How long the charge complete page stays up before returning to the home page. */
#define DISPLAY_MANAGER_CHARGE_COMPLETE_DURATION_MS 20000

/* How long the error page stays up before returning to the home page. */
#define DISPLAY_MANAGER_ERROR_DURATION_MS 30000

/* Failed meter readings in a row, about 1.5 s apart, before the home error page is shown */
#define DISPLAY_MANAGER_METER_FAULT_READINGS 3

/* Default support line shown on the error page; change it with set_support_phone() */
#define DISPLAY_MANAGER_SUPPORT_PHONE "+254 719 881 926"

/**
 * @brief Display Manager States
 */
typedef enum display_manager_states {
    DISPLAY_MANAGER_WELCOME,
    DISPLAY_MANAGER_HOME_PAGE,
    DISPLAY_MANAGER_HOME_ERROR_PAGE,
    DISPLAY_MANAGER_CHARGING_PAGE,
    DISPLAY_MANAGER_CHARGE_COMPLETE_PAGE,
    DISPLAY_MANAGER_ERROR_PAGE,
    DISPLAY_MANAGER_FIRMWARE_UPDATE_PAGE,
    DISPLAY_MANAGER_MAX_STATES,
}display_manager_states_t;

/**
 * @brief Display Manager Application Class
 *
 * Owns the LVGL display and decides which page is on screen:
 *
 *   Welcome --(3 s)--> Home, or Charging if a session is already running
 *   Home <--hub offline or meter not read / both working again--> HomeError
 *   Home, HomeError --CHARGING_STARTED--> Charging
 *   Charging --CHARGING_STOPPED--> ChargeComplete --(30 s)--> Home
 *   Charging --CHARGING_ERROR--> Error --(60 s)--> Home
 *   Every way to Home leads to HomeError instead while there is a fault
 *   ChargeComplete --CHARGING_STARTED--> Charging
 *   Error --CHARGING_STARTED--> Charging
 *   any page --show_firmware_update()--> FirmwareUpdate (after the welcome page ends);
 *   it stays up through the countdown until the charger restarts
 */
class DisplayManager : public FStateMachine {

    private:
        /* True once the display hardware is up; the FSM does nothing without it */
        bool _display_ready = false;

        /* Uptime at which the current state was entered */
        int64_t _state_entry_ms = 0;

        /* Status bar strings, built once at init */
        char _serial[24] = {0};
        char _fw_version[16] = {0};

        /* Latest meter reading; kept while the welcome page is up */
        double _meter_kwh = 0.0;
        bool _meter_kwh_valid = false;

        /* Session data from the charge manager, kept for the charge complete page */
        double _session_energy_kwh = 0.0;
        int64_t _session_duration_ms = 0;

        /* Amount in KSh the session was started for, the most the pages show; 0 = no maximum */
        double _session_max_amount_ksh = 0.0;

        /* Price in KSh per kWh: the default from init() until the hub sends one */
        double _price_kwh = __builtin_nan("");

        /* Price of the current or last session. Follows _price_kwh while charging, then stays,
         * so that a new price does not change the total of a finished session */
        double _session_price_kwh = __builtin_nan("");

        /* Hub link state shown in the status bar, from the hub app's ONLINE / OFFLINE signals.
         * Offline until the first heartbeat arrives */
        bool _online = false;

        /* True from the hub app's OFFLINE signal until the next heartbeat. Unlike !_online it is
         * false at start-up, until the hub has had time to send its first heartbeat */
        bool _hub_lost = false;

        /* Failed meter readings since the last good one */
        unsigned int _meter_failures = 0;

        /* A signal has already asked for another page than Home / HomeError */
        bool _leaving_home = false;

        /* Firmware update state (no OTA source yet) */
        bool _update_available = true;
        uint8_t _update_percent = 100;

        /* True between the charge manager's CHARGING_STARTED and CHARGING_STOPPED/ERROR */
        bool _charging = false;

        /* Vehicle battery, 0-5 bars, from the battery controller's state of charge */
        uint8_t _battery_level = 1;
        bool _fully_charged = false;

        /* Device health shown on the error page: true = OK, false = fault
         * Set only from the signals of the charger, meter and battery controllers
         */

        /* False from a charger controller error until the charger starts in a later session */
        bool _controller_ok = true;

        /* False from a failed meter reading until the next good one after the error page closes */
        bool _meter_ok = true;

        /* False from a battery controller error until the battery starts in a later session */
        bool _bms_ok = true;

        /* Support phone number on the error page */
        std::string _support_phone = DISPLAY_MANAGER_SUPPORT_PHONE;

        /* Firmware update page contents, set by show_firmware_update() */
        std::string _fw_update_current = "v1.0.9";
        std::string _fw_update_new = "v1.0.10";
        uint32_t _fw_update_countdown_ms = 10000;

        /* Set by show_firmware_update(); taken on the next run tick */
        bool _fw_update_pending = false;

        /**
         * @brief Static contents shared by the status-bar pages
         */
        display_ui_home_info_t _page_info() const;

        /**
         * @brief Push meter reading, price and update state to the home page
         */
        void _refresh_home();

        /**
         * @brief Which of the two home pages to show
         *
         * @return DISPLAY_MANAGER_HOME_ERROR_PAGE while the hub is offline or the meter cannot
         *         be read, otherwise DISPLAY_MANAGER_HOME_PAGE
         */
        display_manager_states_t _home_page_state() const;

        /**
         * @brief Handle every signal but the entry of the Home and HomeError states
         *
         * @param ev received event
         */
        void _handle_home_event(const FSMEvent* ev);

        /**
         * @brief Push battery, session energy/amount and status to the charging page
         */
        void _refresh_charging();

        /**
         * @brief Push battery, session energy/amount and status to the charge complete page
         */
        void _refresh_charge_complete();

        /**
         * @brief Push device health and status bar state to the error page
         */
        void _refresh_error();

        /**
         * @brief Build the firmware update page and restart its countdown
         */
        void _show_firmware_update();

        /**
         * @brief Push the countdown and status bar state to the firmware update page
         */
        void _refresh_firmware_update();

        /**
         * @brief Move to the firmware update page if show_firmware_update() was called
         *
         * @return true if a transition was started; the caller should stop handling the tick
         */
        bool _take_firmware_update_request();

        /**
         * @brief Session amount in KSh: energy x price, up to the amount the session was
         *        started for (if any); NaN while the price is unknown
         */
        double _session_amount_ksh() const;

        /**
         * @brief Track the charge manager's CHARGING_STARTED / STOPPED / ERROR signals
         *
         * @param ev received event
         * @return true if the event was a charging state signal
         */
        bool _store_charging_state(const FSMEvent* ev);

        /**
         * @brief Cache a meter telemetry event's kWh reading
         *
         * @param ev received event
         * @return true if the event carried a reading
         */
        bool _store_meter_reading(const FSMEvent* ev);

        /**
         * @brief Cache a battery telemetry event's state of charge as bars
         *
         * @param ev received event
         * @return true if the event carried a reading
         */
        bool _store_battery_telemetry(const FSMEvent* ev);

        /**
         * @brief Track the device states of the error page, from the STARTED / ERROR signals
         *        of the battery, charger and meter controllers
         *
         * @param ev received event
         * @return true if the event was a device state signal
         */
        bool _store_device_state(const FSMEvent* ev);

        /**
         * @brief Cache a charge session data event's energy and duration
         *
         * @param ev received event
         * @return true if the event carried session data
         */
        bool _store_session_data(const FSMEvent* ev);

        /**
         * @brief Track the hub app's ONLINE / OFFLINE signals
         *
         * @param ev received event
         * @return true if the link state changed, so the status bar needs redrawing
         */
        bool _store_link_state(const FSMEvent* ev);

        /**
         * @brief Keep the price per kWh sent by the hub
         *
         * @param ev received event
         * @return true if the price changed, so the pages that show it need redrawing
         */
        bool _store_price(const FSMEvent* ev);

        /* Maximum number of states of the state machine */
        unsigned int ST_MAX_STATES = display_manager_states::DISPLAY_MANAGER_MAX_STATES;

        STATE_DECLARE(DisplayManager, Welcome, FSMEvent);
        STATE_DECLARE(DisplayManager, HomePage, FSMEvent);
        STATE_DECLARE(DisplayManager, HomeErrorPage, FSMEvent);
        STATE_DECLARE(DisplayManager, ChargingPage, FSMEvent);
        STATE_DECLARE(DisplayManager, ChargeCompletePage, FSMEvent);
        STATE_DECLARE(DisplayManager, ErrorPage, FSMEvent);
        STATE_DECLARE(DisplayManager, FirmwareUpdatePage, FSMEvent);

        BEGIN_STATE_MAP
        STATE_MAP_ENTRY(&Welcome)
        STATE_MAP_ENTRY(&HomePage)
        STATE_MAP_ENTRY(&HomeErrorPage)
        STATE_MAP_ENTRY(&ChargingPage)
        STATE_MAP_ENTRY(&ChargeCompletePage)
        STATE_MAP_ENTRY(&ErrorPage)
        STATE_MAP_ENTRY(&FirmwareUpdatePage)
        END_STATE_MAP

        /**
         * @brief Construct a new Display Manager object
         *
         */
        DisplayManager();

    public:

        /**
         * @brief Initialize State Machine and the display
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
         * @brief Set the support phone number shown on the error page
         *
         * Takes effect the next time the error page is shown. Only digits, '+'
         * and spaces can be drawn (font subset); an empty string shows "--".
         * Call from the same thread that calls run().
         *
         * @param phone support phone number, e.g. "+254 719 881 926"
         */
        void set_support_phone(const std::string& phone);

        /**
         * @brief Show the firmware update page with a restart countdown
         *
         * The page replaces the current one on the next run tick (or when the
         * welcome page ends) and stays up; the countdown is display only, the
         * restart itself is up to the caller. Calling again while the page is
         * shown redraws it and restarts the countdown.
         * Versions may only use "v0123456789.-" (font subset).
         * Call from the same thread that calls run().
         *
         * @param current_version installed firmware, e.g. "v1.4.2"; "" uses the
         *                        running build's version
         * @param new_version     firmware about to be installed, e.g. "v1.5.0"
         * @param countdown_s     seconds until the restart, shown as "Restarting in N s"
         */
        void show_firmware_update(const std::string& current_version,
                                  const std::string& new_version, uint32_t countdown_s);

        /**
         * @brief Get the default instance of the Display Manager
         *
         * @return DisplayManager* default instance of the Display Manager
         */
        static DisplayManager* get_instance();

        /**
         * @brief Destroy the Display Manager object
         *
         */
        ~DisplayManager();

};

#endif //_CHARGE_CONTROLLER_DISPLAY_MANAGER_H
