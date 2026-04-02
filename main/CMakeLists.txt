idf_component_register(
    SRCS "Zigbee_One_LED.c"
    INCLUDE_DIRS "."
    REQUIRES
        led_control
        zigbee_setup
        driver
        freertos
        nvs_flash
        espressif__esp-zigbee-lib
)
