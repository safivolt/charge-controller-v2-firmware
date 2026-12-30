# ChargeController Build


### Install Zephyr and create Charge Controller controller project using `Nix`

> N/B: Ensure `nix` has been installed into your system and the command `nix-shell` is available on your terminal. If not available please follow the installation guide [here](https://nix.dev/install-nix.html)
> 

## First Install

Clone the repository https://github.com/safivolt/zephyrproject

1. Run the command `nix-shell` in your `zephyrproject` directory.

```jsx
$ nix-shell
```

2. Watch the `Nix` magic. This might take a while during the first execution since it installs the entire zephyr sdk and initializes a west workspace

3. Once complete you should be able to access the nix-shell with the charge controller project cloned to your `zephyrproject/zephyr` directory.

4. Lets have fun while creating the `charge-controller` firmware. Remember `Good software is grown, not built` . 

5. Now anytime you cant to build your software, navigate to the `zephyrproject` directory, run `nix-shell` command and you’ll have your ebvironment all setup. Navigate to `zephyrproject/zephyr/charge_controller_v2_firmware`

### Build Command

#### 1. Build your zephyr application

```bash
$ west build -p always -b nucleo_f429zi
```

#### 2. Flash both bootloader and application firmware

Install `intelhex` python module.

```bash
$ pip3 install intelhex
```

merge the application binary to the bootloader

```bash
$ python3 -m intelhex.scripts.hexmerge -o build/zephyr/merged.hex \
    bootloader/bootloader.hex \
    build/zephyr/zephyr.signed.hex \
    --overlap=replace
    
 Or
 
 
 $ python3 ~/.local/bin/hexmerge.py \
    -o build/zephyr/merged.hex \
    bootloader/bootloader.hex \
    build/zephyr/zephyr.signed.hex \
    --overlap=replace
    
or

$ python3 ../../.venv/bin/hexmerge.py \
    -o build/zephyr/merged.hex \
    bootloader/bootloader.hex \
    build/zephyr/zephyr.signed.hex \
    --overlap=replace
```

Flash the firmware

```bash
$ west flash --hex-file build/zephyr/merged.hex --runner openocd
```

Flash only the signed image 

```json
$ west flash \
    --runner openocd \
    --hex-file build/zephyr/zephyr.signed.hex
```

### CI builds (GitHub Actions)

`.github/workflows/firmware.yml` runs on every push or merge to these branches:

| Branch | Result |
|--------|--------|
| `develop` | Builds the firmware |
| `staging`, `main` | Builds the firmware, uploads the artifacts below and publishes the signed image to ThingsBoard |

Each artifact contains a `.hex` and a `.bin` file. Download them from the run's page under the `Actions` tab.

| Artifact | Contents | `.bin` flash address |
|----------|----------|----------------------|
| `bootloader-...` | Prebuilt MCUboot from `bootloader/` | `0x08000000` |
| `signed-...` | Signed application image | `0x08020000` |
| `merged-...` | Bootloader and signed image, for a blank board | `0x08000000` |

The signed `.hex` is added to the OTA packages on https://devices.safivolt.africa:

| Branch | File | Device profile |
|--------|------|----------------|
| `staging` | `charge-controller-staging-v<version>.hex` | `ChargeControllerStaging` |
| `main` | `charge-controller-v<version>.hex` | `ChargeController` |

The version comes from `CMakeLists.txt`. Raise it before each merge to `staging` or `main`: ThingsBoard keeps one package per version, so the upload fails if that version was already published from another commit. The package is only uploaded; assign it to the profile or a device in ThingsBoard to start an update.

The repository needs four secrets:

- `CC_MCUBOOT_SIGNING_KEY` - The full text of `certs/charge_controller_rsa.pem`. It must match the key built into the bootloader.
- `SUBMODULES_TOKEN` - A GitHub token with read access to the contents of this repository, `FSM` and `safi-talk`.
- `THINGSBOARD_USERNAME`, `THINGSBOARD_PASSWORD` - The login of a ThingsBoard tenant administrator.

### Display (ST7796S + LVGL)

A 480x320 ST7796S TFT is driven over `spi4` using Zephyr's MIPI-DBI SPI driver and LVGL (see `boards/nucleo_f429zi.overlay` and `src/ui/`).

| LCD pin  | Nucleo pin |
|----------|-----------|
| CS       | PE11      |
| SCK      | PE12      |
| SDO/MISO | PE13      |
| SDI/MOSI | PE14      |
| DC/RS    | PD15      |
| RESET    | PA3       |
| LED      | 3V3       |

PE13 is the board's TIM1_CH3 PWM output, so `pwm1` is disabled in the overlay.

LVGL is trimmed to the label widget to fit the 256 KB MCUboot slot. Re-enable widgets in `prj.conf` as the UI grows and watch the `FLASH` usage line of the build.

### Emulate in Renode

The screen is emulated by a custom peripheral (`renode/ST7796S.cs`) wired to `spi4` (added to the platform, as stock Renode lacks it) and the DC/CS/RESET GPIOs (`renode/st7796s_display.repl`). From this directory, after building:

```bash
$ renode charge_controller.resc
```

A window titled `spi4.lcd` shows the screen. To grab it headless (e.g. in CI), use the Renode monitor:

```
(charger_controller) sysbus.spi4.lcd SaveScreenshot @/tmp/lcd.png
```

# State Machines

## Hub App

Handles communiacation (Data Exchange) between the `charge controller` and the `Hub controller` . The protocol of commuication is currently `safitalk` .

### States

The current system states are as below 

```cpp
/**
 * @brief Hub App States
 */
typedef enum hub_app_states {
    HUB_APP_IDLE,
    HUB_APP_RUN,
    HUB_APP_ERROR,
    HUB_APP_MAX_STATES,
}hub_app_states_t;
```

#### Idle State

Handles any configurations required before the state machine is ready to start receiving communication from a `Hub Controller` .

Currently falls through to Run state

#### Run State

This is where the magic happens. It listens on the `safitalk` interface for commands and uses handlers to get the relevant data and `ACK` response sent to the `hub`. It also listens to signals (Events) that have the data needed to formulate its responses.

The subscibed sigals include :

- FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY - Contains telemetry data from the `Battery Controller.`
- FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY - Contains telemetry from the `Meter Controller`.

The heartbeat command from the `hub` can contain the price per kWh: a `uint64_t`, multiplied by 100 (KSh 72.50 is sent as 7250). It is passed on with FSM_SIGNAL_HUB_PRICE. Without data, or with a price of 0, the current price stays.

#### Error State

Logs occurence of an error and transitions the State Machine back to Idle.

The `HubApp` also stores the latest timestamped data from the various controllers (Meter, Battery, Charger). Data has an expiry period of 30 seconds. If the data timestamps shows is expired then a false status is sent along with the data.

```cpp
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
}hub_data_t;
```

## Charge Manager

Runs a charging session from start to finish. It starts and stops the `Battery Controller` and the `Charger Controller`, tracks the energy delivered and the session time, and ends the session when the requested amount is reached or the `hub` sends a stop command.

It also switches on the power of the RS485 and CAN transceivers in `init()`. They stay on in every state.

### States

```cpp
/**
 * @brief Charge Manager States
 */
typedef enum charge_manager_states {
    CHARGE_MANAGER_IDLE,
    CHARGE_MANAGER_PRE_CHARGING,
    CHARGE_MANAGER_CHARGING,
    CHARGE_MANAGER_POST_CHARGING,
    CHARGE_MANAGER_DONE,
    CHARGE_MANAGER_ERROR,
    CHARGE_MANAGER_MAX_STATES
}charge_manager_states_t;
```

A normal session goes through `Idle -> PreCharging -> Charging -> PostCharging -> Done -> Idle`.

#### Idle State

Clears the data of the previous session and waits for a start command. The latest meter reading is stored, so that it can be used as the starting point of the next session.

- FSM_SIGNAL_CHARGE_MANAGER_START_CHARGING - Contains the charge type (time or kWh) and the amount. Moves to PreCharging.
- FSM_SIGNAL_CHARGE_MANAGER_STOP_CHARGING - Logged and ignored, since no session is running.

#### PreCharging State

Sends the start signals to the `Battery Controller` and the `Charger Controller`, then waits for both to report that they have started. Moves to Charging once both have, or to Error after 20 seconds.

- FSM_SIGNAL_BATTERY_CONTROLLER_STARTED
- FSM_SIGNAL_CHARGER_CONTROLLER_STARTED

#### Charging State

Sends `FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STARTED` on entry, then `FSM_SIGNAL_CHARGE_MANAGER_SESSION_DATA` (energy and duration) on every run. On exit it sends the stop signals to both controllers.

Moves to PostCharging when:

- the session time reaches the requested time (time sessions)
- the energy delivered goes above the requested kWh (kWh sessions)
- `FSM_SIGNAL_CHARGE_MANAGER_STOP_CHARGING` is received

Other signals handled:

- FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY - Used to calculate the energy delivered since the session started.
- FSM_SIGNAL_CHARGER_CONTROLLER_ERROR - Moves to Error.

> N/B: `FSM_SIGNAL_BATTERY_CONTROLLER_ERROR` is not handled in this state, so a battery fault does not end the session.

#### PostCharging State

Waits for both controllers to report that they have stopped. Moves to Done once both have, or to Error after 20 seconds.

- FSM_SIGNAL_BATTERY_CONTROLLER_STOPPED
- FSM_SIGNAL_CHARGER_CONTROLLER_STOPPED
- FSM_SIGNAL_CHARGER_CONTROLLER_ERROR - The charger did not confirm that it stopped. Moves to Error.
- FSM_SIGNAL_BATTERY_CONTROLLER_ERROR - Logged only.

#### Done State

Sends `FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STOPPED` and transitions back to Idle.

#### Error State

Sends the stop signals to both controllers and `FSM_SIGNAL_CHARGE_MANAGER_CHARGING_ERROR`, then transitions back to Idle.

## Battery Controller

Handles communication with the battery through the `BatteryInterface`. It only talks to the battery during a charging session, and shares the telemetry with the other state machines.

### States

```cpp
/**
 * @brief Battery Controller States
 */
typedef enum battery_controller_states {
    BATTERY_CONTROLLER_IDLE,
    BATTERY_CONTROLLER_CONFIG,
    BATTERY_CONTROLLER_ACTIVE,
    BATTERY_CONTROLLER_DONE,
    BATTERY_CONTROLLER_ERROR,
    BATTERY_CONTROLLER_MAX_STATES
}battery_controller_states_t;
```

#### Idle State

Waits for `FSM_SIGNAL_BATTERY_CONTROLLER_START` from the `Charge Manager`, then moves to Config.

#### Config State

Opens the connection to the battery, and retries on every run until it succeeds. Moves to Active on success, or to Error after 5 seconds.

#### Active State

Sends `FSM_SIGNAL_BATTERY_CONTROLLER_STARTED` on entry. It then reads the battery on every run and sends the result in `FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY`. A failed read moves it to Error.

- FSM_SIGNAL_BATTERY_CONTROLLER_STOP - Moves to Done.

#### Done State

Closes the connection, sends `FSM_SIGNAL_BATTERY_CONTROLLER_STOPPED` and transitions back to Idle.

#### Error State

Closes the connection, sends `FSM_SIGNAL_BATTERY_CONTROLLER_ERROR` with the cause (`BATTERY_CONTROLLER_ERROR_INIT` or `BATTERY_CONTROLLER_ERROR_READ`) and transitions back to Idle.

## Charger Controller

Starts, monitors and stops the charger through the `ChargerInterface`.

### States

```cpp
/**
 * @brief Charger Controller States
 */
typedef enum charger_controller_states {
    CHARGER_CONTROLLER_IDLE,
    CHARGER_CONTROLLER_ACTIVE,
    CHARGER_CONTROLLER_DONE,
    CHARGER_CONTROLLER_ERROR,
    CHARGER_CONTROLLER_MAX_STATES
}charger_controller_states_t;
```

#### Idle State

Closes the connection to the charger on entry and waits for `FSM_SIGNAL_CHARGER_CONTROLLER_START` from the `Charge Manager`. The connection is opened on the way out: if that succeeds it moves to Active, otherwise to Error.

#### Active State

Sends `FSM_SIGNAL_CHARGER_CONTROLLER_STARTED` and starts the charger on entry. It then checks the charger status on every run. After a 2 second grace period, any status other than `CHARGER_STATUS_OK` is treated as a fault and moves it to Error.

- FSM_SIGNAL_CHARGER_CONTROLLER_STOP - Stops the charger. Moves to Done once the charger has stopped, or to Error if the stop fails.

#### Done State

Sends `FSM_SIGNAL_CHARGER_CONTROLLER_STOPPED` and transitions back to Idle.

#### Error State

Sends `FSM_SIGNAL_CHARGER_CONTROLLER_ERROR` and transitions back to Idle.

## Meter Controller

Reads the energy meter through the `MeterInterface`. It runs all the time, not only during a charging session, and does not subscribe to any signals.

### States

```cpp
/**
 * @brief Meter Controller States
 */
typedef enum meter_controller_states {
    METER_CONTROLLER_IDLE,
    METER_CONTROLLER_ACTIVE,
    METER_CONTROLLER_DONE,
    METER_CONTROLLER_ERROR,
    METER_CONTROLLER_MAX_STATES
}meter_controller_states_t;
```

#### Idle State

Opens the connection to the meter. Moves to Active on success, otherwise to Error.

#### Active State

Reads the voltage, current, power factor and kWh on every run and sends them in `FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY`. A failed read moves it to Error.

#### Done State

Transitions back to Idle. Not currently used, since no state moves to it.

#### Error State

Transitions back to Idle, which opens the connection again. The meter is therefore retried until it responds.

## Display Manager

Chooses the page shown on the screen and keeps its values up to date. The pages themselves are drawn in `src/ui/`. If the display fails to start, this state machine does not run.

### States

```cpp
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
```

The subscribed signals include :

- FSM_SIGNAL_METER_CONTROLLER_GET_TELEMETRY - Meter reading for the home page.
- FSM_SIGNAL_BATTERY_CONTROLLER_GET_TELEMETRY - State of charge, shown as battery bars.
- FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STARTED, FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STOPPED and FSM_SIGNAL_CHARGE_MANAGER_CHARGING_ERROR - Change the page.
- FSM_SIGNAL_METER_CONTROLLER_ERROR - A meter reading failed.
- FSM_SIGNAL_CHARGE_MANAGER_SESSION_DATA - Energy and duration of the current session.
- FSM_SIGNAL_ONLINE and FSM_SIGNAL_OFFLINE - Connection to the `hub`, shown in the status bar.
- FSM_SIGNAL_HUB_PRICE - Price per kWh, shown on the home and charging pages and used for the session amount. `DEFAULT_PRICE_PER_KWH` is used from every start-up until the first one arrives.

#### Welcome State

Shows the welcome page for 3 seconds, then moves to HomePage, or to ChargingPage if a session is already running. Data received in the meantime is kept for the next page.

#### HomePage State

Shows the meter reading and the price per kWh.

- FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STARTED - Moves to ChargingPage.
- FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STOPPED or FSM_SIGNAL_CHARGE_MANAGER_CHARGING_ERROR - Moves to ErrorPage.
- FSM_SIGNAL_OFFLINE, or 3 failed meter readings in a row - Moves to HomeErrorPage.

#### HomeErrorPage State

The home page with a blinking warning icon and "Charger error". Handles the same signals as HomePage, and moves back to it once the `hub` is online and the meter is read again. The other pages lead here instead of to HomePage while there is a fault.

#### ChargingPage State

Shows the battery level, the energy delivered and the cost of the session so far.

- FSM_SIGNAL_CHARGE_MANAGER_CHARGING_STOPPED - Moves to ChargeCompletePage.
- FSM_SIGNAL_CHARGE_MANAGER_CHARGING_ERROR - Moves to ErrorPage.

#### ChargeCompletePage State

Shows the session totals for 20 seconds, then moves to HomePage. A new session moves it to ChargingPage straight away.

#### ErrorPage State

Shows the status of the controller, meter and BMS with the support phone number for 30 seconds, then moves to HomePage. A new session moves it to ChargingPage straight away.

#### FirmwareUpdatePage State

Shows the current and new firmware versions with a countdown to the restart. Any page except Welcome moves here after `show_firmware_update()` is called. Nothing calls it yet, and no state follows this one, since the controller is expected to restart.
