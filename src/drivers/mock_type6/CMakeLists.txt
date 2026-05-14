target_include_directories(app PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Open-SAE-J1939/Src/Open_SAE_J1939
    ${CMAKE_CURRENT_SOURCE_DIR}/../phyInterface
    ${CMAKE_CURRENT_SOURCE_DIR}/../uart
    ${CMAKE_CURRENT_SOURCE_DIR}/../batteryInterface
    ${CMAKE_CURRENT_SOURCE_DIR}/../
    ${CMAKE_CURRENT_SOURCE_DIR}/
)

target_sources(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/bms_sae_pgn_spn_utils.c
    ${CMAKE_CURRENT_SOURCE_DIR}/mock_type6.cpp
)