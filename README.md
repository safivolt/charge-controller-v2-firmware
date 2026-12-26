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

### Display (ST7796S + LVGL)

A 480x320 ST7796S TFT is driven over `spi4` using Zephyr's MIPI-DBI SPI driver and LVGL (see `boards/nucleo_f429zi.overlay` and `src/ui/`).

| LCD pin  | Nucleo pin |
|----------|-----------|
| CS       | PE11      |
| SCK      | PE12      |
| SDO/MISO | PE13      |
| SDI/MOSI | PE14      |
| DC/RS    | PD15      |
| RESET    | PF12      |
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
- 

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