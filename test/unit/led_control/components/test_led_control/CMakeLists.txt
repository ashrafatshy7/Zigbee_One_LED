idf_component_register(
    SRCS "test_led_control.c"
         "${CMAKE_SOURCE_DIR}/../../../components/led_control/led_control.c"
    INCLUDE_DIRS "."
                 "${CMAKE_SOURCE_DIR}/../../../components/led_control/include"
    REQUIRES unity esp_driver_gpio freertos
    WHOLE_ARCHIVE
)
