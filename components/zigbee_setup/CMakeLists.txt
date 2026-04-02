idf_component_register(
    SRCS "zigbee_setup.c"
    INCLUDE_DIRS "include"
    REQUIRES led_control espressif__esp-zigbee-lib espressif__esp-zboss-lib
)
