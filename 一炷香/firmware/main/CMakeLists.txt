idf_component_register(
    SRCS
        "app_main.c"
        "board_display.c"
        "board_input.c"
        "board_store.c"
        "../../src/yzx_keys.c"
        "../../src/yzx_session.c"
        "../../src/yzx_geom.c"
        "../../src/yzx_sin.c"
        "../../src/yzx_draw.c"
        "../../src/yzx_font.c"
        "../../src/yzx_font_data.c"
        "../../src/yzx_bg_desk.c"
        "../../src/yzx_bg_burned.c"
    INCLUDE_DIRS "." "../../include"
    REQUIRES esp_lcd esp_timer driver esp_adc nvs_flash
)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Wno-unused-parameter)
