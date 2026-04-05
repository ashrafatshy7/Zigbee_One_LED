idf_component_register(
    SRCS "integration_test_main.c"
    INCLUDE_DIRS "."
    REQUIRES unity led_control zigbee_setup nvs_flash freertos espressif__esp-zigbee-lib espressif__esp-zboss-lib
)
