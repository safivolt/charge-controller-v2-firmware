# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(charge-controller)

add_compile_definitions(ZEPHYR_BUILD)

add_subdirectory(FSM/state_machine)
add_subdirectory(FSM/dispatcher)

add_subdirectory(safi-talk/hardwareInterface)
add_subdirectory(safi-talk/hardwareInterface/zephyr/uart)
add_subdirectory(safi-talk/ProtocolInterface)

add_subdirectory(src/utils/device_uid)
# add_subdirectory(src/storage/hub_db)

add_subdirectory(src/fsm)
add_subdirectory(src/drivers)
add_subdirectory(src/drivers/bsp)
add_subdirectory(src/drivers/ecobodaaBMS)
add_subdirectory(src/drivers/phyInterface)

add_subdirectory(src/drivers/batteryInterface)
add_subdirectory(src/drivers/uart)

# slcan_utils
target_include_directories(app PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/can_utils/Inc
)
target_include_directories(app PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/slcan_utils
)

# sae_j1939
target_include_directories(app PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/sae_j1939_engine/sae_j1939/Inc
    ${CMAKE_CURRENT_SOURCE_DIR}/sae_j1939_engine/Inc
)

add_subdirectory(src/drivers/mock_type6)
add_subdirectory(src/drivers/batteryInterface/mockBatteryInterface)
add_subdirectory(src/drivers/meterInterface)
add_subdirectory(src/drivers/meterInterface/mockMeterInterface)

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
    slcan_utils/slcan_utils.c
    sae_j1939_engine/sae_j1939/Src/sae_j1939_acknowledgement.c
    sae_j1939_engine/sae_j1939/Src/sae_j1939_id.c
    sae_j1939_engine/sae_j1939/Src/sae_j1939_req.c
    sae_j1939_engine/sae_j1939/Src/sae_j1939_utils.c
    sae_j1939_engine/Src/sae_j1939_request_engine.c
    sae_j1939_engine/Src/sae_j1939_acknowledgement_engine.c
    sae_j1939_engine/Src/sae_j1939_engine.c
)

