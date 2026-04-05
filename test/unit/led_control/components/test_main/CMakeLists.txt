idf_component_register(
    SRCS "test_main_logic.c"
    INCLUDE_DIRS "."
                 "${CMAKE_SOURCE_DIR}/../../../components/led_control/include"
                 "${CMAKE_SOURCE_DIR}/../../../components/zigbee_setup/include"
                 "${CMAKE_SOURCE_DIR}/components/mocks/include"
    REQUIRES unity esp_driver_gpio freertos
    WHOLE_ARCHIVE
)
