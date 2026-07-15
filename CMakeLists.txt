# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

# Firmware Semantic Version
project(charge-controller
    VERSION 1.0.3
)

# Expose the firmware version to C/C++
add_compile_definitions(
    ZEPHYR_BUILD
    FW_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    FW_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    FW_VERSION_PATCH=${PROJECT_VERSION_PATCH}
    FW_VERSION_STRING="${PROJECT_VERSION}"
)


add_subdirectory(FSM/state_machine)
add_subdirectory(FSM/dispatcher)

add_subdirectory(safi-talk/hardwareInterface)
add_subdirectory(safi-talk/hardwareInterface/zephyr/uart)
add_subdirectory(safi-talk/protocolInterface)
add_subdirectory(safi-talk/dataInterface)
add_subdirectory(safi-talk/common)

add_subdirectory(src/utils/device_uid)
# add_subdirectory(src/storage/hub_db)

add_subdirectory(src/fsm)
add_subdirectory(src/drivers)
add_subdirectory(src/drivers/bsp)
add_subdirectory(src/drivers/ecobodaaBMS)
add_subdirectory(src/drivers/phyInterface)
add_subdirectory(src/drivers/batteryInterface)
add_subdirectory(src/drivers/batteryInterface/mockBatteryInterface)
add_subdirectory(src/drivers/meterInterface)
add_subdirectory(src/drivers/meterInterface/mockMeterInterface)
add_subdirectory(src/drivers/uart)
add_subdirectory(src/drivers/modbus)
add_subdirectory(src/drivers/can)
add_subdirectory(src/drivers/chargerInterface)
add_subdirectory(src/drivers/chargerInterface/mockChargerInterface)
add_subdirectory(src/drivers/ystechCharger)

add_subdirectory(src/services/controllers/battery_controller)
add_subdirectory(src/services/controllers/charger_controller)
add_subdirectory(src/services/controllers/meter_controller)

add_subdirectory(src/services/apps/charge_manager)
add_subdirectory(src/services/apps/hub_app)


target_sources(app PRIVATE 
    src/main.cpp
)

