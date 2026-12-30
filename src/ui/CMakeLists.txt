target_include_directories(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_sources(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/display_ui.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/saficharge_logo.c
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/saficharge_font_price_52.c
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/saficharge_font_value_30.c
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/saficharge_font_value_24.c
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/saficharge_font_value_22.c
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/saficharge_font_text_14.c
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/saficharge_font_text_16.c
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/saficharge_font_text_20.c
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/saficharge_font_small_12.c
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/saficharge_font_arrow_10.c
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/saficharge_font_tick_7.c
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/saficharge_font_icon_22.c
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/saficharge_font_icon_26.c
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/saficharge_font_version_28.c
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/saficharge_icon_sync.c
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/saficharge_icon_warning.c
)
