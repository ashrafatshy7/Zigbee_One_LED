#include "driver/gpio.h"
#include <stddef.h>

gpio_reset_pin_cb_t gpio_reset_pin_mock = NULL;
gpio_set_direction_cb_t gpio_set_direction_mock = NULL;
gpio_set_level_cb_t gpio_set_level_mock = NULL;
gpio_get_level_cb_t gpio_get_level_mock = NULL;
gpio_set_pull_mode_cb_t gpio_set_pull_mode_mock = NULL;

esp_err_t gpio_reset_pin(gpio_num_t gpio_num) {
    if (gpio_reset_pin_mock) return gpio_reset_pin_mock(gpio_num);
    return 0;
}

esp_err_t gpio_set_direction(gpio_num_t gpio_num, gpio_mode_t mode) {
    if (gpio_set_direction_mock) return gpio_set_direction_mock(gpio_num, mode);
    return 0;
}

esp_err_t gpio_set_level(gpio_num_t gpio_num, uint32_t level) {
    if (gpio_set_level_mock) return gpio_set_level_mock(gpio_num, level);
    return 0;
}

int gpio_get_level(gpio_num_t gpio_num) {
    if (gpio_get_level_mock) return gpio_get_level_mock(gpio_num);
    return 1; // Default to HIGH (not pressed)
}

esp_err_t gpio_set_pull_mode(gpio_num_t gpio_num, gpio_pull_mode_t pull) {
    if (gpio_set_pull_mode_mock) return gpio_set_pull_mode_mock(gpio_num, pull);
    return 0;
}
