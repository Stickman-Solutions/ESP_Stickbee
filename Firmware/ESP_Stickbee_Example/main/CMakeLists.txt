if(CONFIG_BOARD_REV2_0)
    set(board_source "../boards/esp_stickbee_rev2-0.c")
else()
    set(board_source "../boards/esp_stickbee_rev1-0.c")
endif()

idf_component_register(
    SRCS
        "main.c"
        "../zigbee/zigbee_funcs.c"
        "../boards/bsp_common.c"
        "${board_source}"
        "../boards/esp_adc.c"
    INCLUDE_DIRS
        "."
        "../zigbee"
        "../boards"
)
