#pragma once
#include "led_control.h"
#include <stdbool.h>
#include <stdint.h>

#define ZIGBEE_MAX_LEDS 8

// Initializes the Zigbee radio, registers all devices, and starts networking
void zigbee_init_and_start(led_control_t *leds[], int num_leds);

// Reports the On/Off state for a specific LED endpoint
void zigbee_report_onoff_state(uint8_t endpoint, bool state);
