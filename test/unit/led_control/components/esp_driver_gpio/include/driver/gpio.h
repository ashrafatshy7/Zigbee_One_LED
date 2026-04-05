#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef enum {
    GPIO_NUM_0 = 0,
    GPIO_NUM_1 = 1,
    GPIO_NUM_2 = 2,
    GPIO_NUM_3 = 3,
    GPIO_NUM_4 = 4,
    GPIO_NUM_5 = 5,
    GPIO_NUM_NC = -1,
} gpio_num_t;

typedef enum {
    GPIO_MODE_DISABLE = 0,
    GPIO_MODE_INPUT = 1,
    GPIO_MODE_OUTPUT = 2,
} gpio_mode_t;

typedef enum {
    GPIO_PULLUP_ONLY,
    GPIO_PULLDOWN_ONLY,
    GPIO_PULLUP_PULLDOWN,
    GPIO_FLOATING,
} gpio_pull_mode_t;

typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1

typedef esp_err_t (*gpio_reset_pin_cb_t)(gpio_num_t);
typedef esp_err_t (*gpio_set_direction_cb_t)(gpio_num_t, gpio_mode_t);
typedef esp_err_t (*gpio_set_level_cb_t)(gpio_num_t, uint32_t);
typedef int (*gpio_get_level_cb_t)(gpio_num_t);
typedef esp_err_t (*gpio_set_pull_mode_cb_t)(gpio_num_t, gpio_pull_mode_t);

extern gpio_reset_pin_cb_t gpio_reset_pin_mock;
extern gpio_set_direction_cb_t gpio_set_direction_mock;
extern gpio_set_level_cb_t gpio_set_level_mock;
extern gpio_get_level_cb_t gpio_get_level_mock;
extern gpio_set_pull_mode_cb_t gpio_set_pull_mode_mock;

esp_err_t gpio_reset_pin(gpio_num_t gpio_num);
esp_err_t gpio_set_direction(gpio_num_t gpio_num, gpio_mode_t mode);
esp_err_t gpio_set_level(gpio_num_t gpio_num, uint32_t level);
int gpio_get_level(gpio_num_t gpio_num);
esp_err_t gpio_set_pull_mode(gpio_num_t gpio_num, gpio_pull_mode_t pull);
