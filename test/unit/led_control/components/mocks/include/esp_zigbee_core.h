#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef enum {
    ESP_ZB_ZDO_SIGNAL_SKIP_STARTUP,
    ESP_ZB_BDB_SIGNAL_DEVICE_FIRST_START,
    ESP_ZB_BDB_SIGNAL_DEVICE_REBOOT,
    ESP_ZB_BDB_SIGNAL_STEERING,
} esp_zb_app_signal_type_t;

typedef struct {
    uint32_t *p_app_signal;
    int esp_err_status;
} esp_zb_app_signal_t;

typedef enum {
    ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID,
} esp_zb_core_action_callback_id_t;

void esp_zb_init(void *cfg);
void esp_zb_start(bool force);
void esp_zb_stack_main_loop(void);
void esp_zb_core_action_handler_register(void *handler);
void esp_zb_set_primary_network_channel_set(uint32_t mask);
void esp_zb_platform_config(void *cfg);
void esp_zb_device_register(void *ep_list);
void *esp_zb_ep_list_create(void);
void esp_zb_bdb_start_top_level_commissioning(int mode);
bool esp_zb_bdb_is_factory_new(void);

#define ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK 0xFFFFFFFF
#define ESP_ZB_BDB_MODE_INITIALIZATION 0
#define ESP_ZB_BDB_MODE_NETWORK_STEERING 1
#define ZB_RADIO_MODE_NATIVE 0
#define ZB_HOST_CONNECTION_MODE_NONE 0
#define ESP_ZB_DEVICE_TYPE_ED 0
#define ESP_ZB_ED_AGING_TIMEOUT_64MIN 64
#define ESP_ZB_AF_HA_PROFILE_ID 0x0104
#define ESP_ZB_HA_ON_OFF_LIGHT_DEVICE_ID 0x0100
