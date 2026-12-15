# Zigbee On/Off Light (ESP32-C6)

A Zigbee end device in C, built on ESP-IDF 5.5 and the ESP Zigbee SDK. It controls one LED or relay from Zigbee (for example Home Assistant through ZHA or Zigbee2MQTT) and from a physical push button. Both paths stay in sync.

## What it does

- Joins a Zigbee network by network steering, retries if no network is found, and remembers the network in NVS.
- Exposes an On/Off Light endpoint with the On/Off and Identify clusters.
- A FreeRTOS task polls the button with debounce, toggles the LED and reports the new state to the coordinator.
- Identify blinks the LED in its own task, so the main loop never blocks.

## Code layout

| Path | What it does |
|---|---|
| `main/Zigbee_One_LED.c` | Pin setup, button task, app entry point |
| `components/zigbee_setup/` | Zigbee stack start, commissioning signals, ZCL attribute callbacks, state reporting |
| `components/led_control/` | GPIO on/off and the non-blocking Identify blink |

Pins are set in `main/Zigbee_One_LED.c` (LED on GPIO 9, button on GPIO 18).

## Build

```bash
idf.py set-target esp32c6
idf.py build flash monitor
```

This was the first step toward [smart_light_shutter](https://github.com/ashrafatshy7/smart_light_shutter), which adds shutters and multiple endpoints.
