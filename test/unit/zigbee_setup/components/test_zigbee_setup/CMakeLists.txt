idf_component_register(
    SRCS "test_zigbee_setup.c"
         "${CMAKE_SOURCE_DIR}/../../../components/led_control/led_control.c"
    INCLUDE_DIRS "."
                 "${CMAKE_SOURCE_DIR}/../../../components/led_control/include"
                 "${CMAKE_SOURCE_DIR}/../../../components/zigbee_setup/include"
    REQUIRES unity esp_zigbee esp_driver_gpio freertos
    WHOLE_ARCHIVE
)
