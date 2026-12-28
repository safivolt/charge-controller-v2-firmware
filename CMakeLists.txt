# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)


#
# Firmware Semantic Version
# Single source of truth
#

set(FW_VERSION_MAJOR 1)
set(FW_VERSION_MINOR 0)
set(FW_VERSION_PATCH 10)

set(FW_VERSION
    "${FW_VERSION_MAJOR}.${FW_VERSION_MINOR}.${FW_VERSION_PATCH}+0"
)


#
# Generate MCUboot signing configuration
#

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/version.conf.in
    ${CMAKE_BINARY_DIR}/version.conf
    @ONLY
)


#
# Inject generated config before Zephyr initialization
#

set(CONF_FILE
    ${CMAKE_CURRENT_SOURCE_DIR}/prj.conf
    ${CMAKE_BINARY_DIR}/version.conf
)


#
# Zephyr initializes the ARM toolchain here
#

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

project(charge-controller)


#
# Export firmware version to C/C++
#

add_compile_definitions(
    ZEPHYR_BUILD

    FW_VERSION_MAJOR=${FW_VERSION_MAJOR}
    FW_VERSION_MINOR=${FW_VERSION_MINOR}
    FW_VERSION_PATCH=${FW_VERSION_PATCH}

    FW_VERSION_STRING="${FW_VERSION}"
)


add_subdirectory(FSM/state_machine)
add_subdirectory(FSM/dispatcher)

add_subdirectory(safi-talk/hardwareInterface)
add_subdirectory(safi-talk/hardwareInterface/zephyr/uart)
add_subdirectory(safi-talk/protocolInterface)
add_subdirectory(safi-talk/dataInterface)
add_subdirectory(safi-talk/common)

add_subdirectory(src/utils/device_uid)
add_subdirectory(src/ui)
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
add_subdirectory(src/drivers/EM118091Meter)
add_subdirectory(src/drivers/gpioInterface)
add_subdirectory(src/drivers/powerControl)
add_subdirectory(src/drivers/uart)
add_subdirectory(src/drivers/modbus)
add_subdirectory(src/drivers/can)
add_subdirectory(src/drivers/chargerInterface)
add_subdirectory(src/drivers/chargerInterface/mockChargerInterface)
add_subdirectory(src/drivers/ystechCharger)
add_subdirectory(src/drivers/safivoltIntegrationModule)

add_subdirectory(src/services/controllers/battery_controller)
add_subdirectory(src/services/controllers/charger_controller)
add_subdirectory(src/services/controllers/meter_controller)

add_subdirectory(src/services/apps/charge_manager)
add_subdirectory(src/services/apps/hub_app)
add_subdirectory(src/services/apps/display_manager)


target_sources(app PRIVATE 
    src/main.cpp
   
)

# If you need mcuboot utilities
#zephyr_library_link_libraries(MCUBOOT_BOOTUTIL)

