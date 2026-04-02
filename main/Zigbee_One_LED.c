#include "driver/gpio.h"
#include "esp_zigbee_core.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include <stdio.h>

#include "led_control.h"
#include "zigbee_setup.h"

static uint32_t last_press_time[1] = {0};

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

static bool check_button(gpio_num_t pin, int *last_state) {
  if (pin < 0)
    return false;
  int current = gpio_get_level(pin);
  bool pressed = (*last_state == 1 && current == 0);
  *last_state = current;
  return pressed;
}

void application_task(void *pvParameters) {
  while (1) {
    // Check LED buttons
    for (int i = 0; i < NUM_LEDS; i++) {
      led_control_t *led = all_leds[i];

      if (check_button(led->button_gpio, &led->button_last_state)) {
        uint32_t current_time = xTaskGetTickCount() * portTICK_PERIOD_MS;

        if (current_time - last_press_time[i] > 200) {
          last_press_time[i] = current_time;

          bool new_state = led_control_toggle_main(led);
          printf("Physical Light Button (LED %d) Pressed! State: %d\n", i + 1,
                 new_state);
          zigbee_report_onoff_state(i + 1, new_state);
        }
      }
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
