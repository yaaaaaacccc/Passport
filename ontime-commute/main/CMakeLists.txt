idf_component_register(
    SRCS "app_main.c"
         "game_logic.c"
         "ride_logic.c"
         "ride_view.c"
         "game_ui.c"
         "input_queue.c"
         "gold_bank.c"
         "cardid_sn.c"
         "audio_beep.c"
         "wifi_sta.c"
         "blufi_prov.c"
         "blufi_security.c"
         "serial_console.c"
    INCLUDE_DIRS "."
    REQUIRES bsp lvgl esp_lvgl_port bt esp_wifi esp_event esp_netif nvs_flash
             esp_timer console mbedtls esp_hw_support
)

target_sources(${COMPONENT_LIB} PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../assets/fonts/font_ui_14.c"
    "${CMAKE_CURRENT_LIST_DIR}/../assets/ui/ui_art.c"
    "${CMAKE_CURRENT_LIST_DIR}/../assets/ui/ui_art.S"
)
target_include_directories(${COMPONENT_LIB} PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../assets/ui"
)
