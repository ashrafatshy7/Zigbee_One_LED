#include "driver/gpio.h"
#include "esp_zigbee_core.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include <stdio.h>

#include "led_control.h"
#include "zigbee_setup.h"

static led_control_t led = {.gpio = 9, .button_gpio = 18};

static led_control_t *all_leds[] = {&led};
static const int NUM_LEDS = 1;

static void init_button_pin(gpio_num_t pin) {
  if (pin >= 0) {
    gpio_reset_pin(pin);
    gpio_set_direction(pin, GPIO_MODE_INPUT);
    gpio_set_pull_mode(pin, GPIO_PULLUP_ONLY);
  }
}

#ifndef UNIT_TEST_MODE
void application_task(void *pvParameters) {
  // Arrays to track the state and timing of each button
  uint32_t press_start_time[ZIGBEE_MAX_LEDS] = {0};
  bool is_pressing[ZIGBEE_MAX_LEDS] = {false};
  bool long_press_handled[ZIGBEE_MAX_LEDS] = {false};

  while (1) {
    uint32_t current_time = xTaskGetTickCount() * portTICK_PERIOD_MS;

    for (int i = 0; i < NUM_LEDS; i++) {
      led_control_t *led = all_leds[i];
      if (led->button_gpio < 0)
        continue;

      // Get current physical state (0 = pressed down because of pullup)
      int current_state = gpio_get_level(led->button_gpio);

      // Condition 1: Button was JUST pressed down
      if (current_state == 0 && led->button_last_state == 1) {
        is_pressing[i] = true;
        press_start_time[i] = current_time;
        long_press_handled[i] = false;
      }

      // Condition 2: Button is CURRENTLY being held down
      else if (current_state == 0 && is_pressing[i]) {
        // Check if 5000ms (5 seconds) have passed
        if (!long_press_handled[i] &&
            (current_time - press_start_time[i] >= 5000)) {
          printf("\n--- LONG PRESS DETECTED (5s) ---\n");
          printf("Factory resetting Zigbee Network...\n");

          long_press_handled[i] =
              true; // Prevent this from triggering repeatedly

          // This wipes network data and reboots the ESP32.
          // On the next boot, it will be "factory new" and enter pairing mode!
          esp_zb_factory_reset();
        }
      }

      // Condition 3: Button was JUST released
      else if (current_state == 1 && led->button_last_state == 0) {
        // If it was released BEFORE 5 seconds, treat it as a short press
        if (is_pressing[i] && !long_press_handled[i]) {
          uint32_t press_duration = current_time - press_start_time[i];

          // 50ms debounce check so accidental electrical noise doesn't trigger
          // it
          if (press_duration > 50) {
            bool new_state = led_control_toggle_main(led);
            printf("Physical Button (LED %d) Short Press! State: %d\n", i + 1,
                   new_state);
            zigbee_report_onoff_state(i + 1, new_state);
          }
        }
        is_pressing[i] = false; // Reset pressing state
      }

      // Save state for the next loop iteration
      led->button_last_state = current_state;
    }

    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void app_main(void) {
  esp_err_t err = nvs_flash_init();
  if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
      err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    nvs_flash_erase();
    nvs_flash_init();
  }

  // Initialize all LEDs + their buttons
  for (int i = 0; i < NUM_LEDS; i++) {
    led_control_init(all_leds[i]);
    all_leds[i]->button_last_state = 1; // Pullup default
    init_button_pin(all_leds[i]->button_gpio);
  }

  zigbee_init_and_start(all_leds, NUM_LEDS);

  xTaskCreate(application_task, "app_task", 4096, NULL, 5, NULL);

  esp_zb_stack_main_loop();
}
#endif
