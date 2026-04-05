#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "freertos/FreeRTOS.h"

/*
 * Minimal mock of esp_zigbee_core.h for host-based unit testing.
 * Provides just enough types, enums, and function stubs to compile
 * and test zigbee_setup.c in isolation.
 */

typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
#ifndef ESP_ERROR_CHECK
#define ESP_ERROR_CHECK(x) (void)(x)
#endif

/* ---- ZCL Cluster/Attribute IDs ---- */
#define ESP_ZB_ZCL_CLUSTER_ID_ON_OFF       0x0006
#define ESP_ZB_ZCL_CLUSTER_ID_IDENTIFY     0x0003
#define ESP_ZB_ZCL_CLUSTER_ID_BASIC        0x0000
#define ESP_ZB_ZCL_CLUSTER_SERVER_ROLE     0
#define ESP_ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID   0x0000
#define ESP_ZB_ZCL_ATTR_IDENTIFY_IDENTIFY_TIME_ID 0x0000
#define ESP_ZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID 0x0004
#define ESP_ZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID 0x0005

/* ---- Network/Profile IDs ---- */
#define ESP_ZB_AF_HA_PROFILE_ID            0x0104
#define ESP_ZB_HA_ON_OFF_LIGHT_DEVICE_ID   0x0100
#define ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK 0x07FFF800
#define ESP_ZB_BDB_MODE_INITIALIZATION     0
#define ESP_ZB_BDB_MODE_NETWORK_STEERING   1
#define ZB_RADIO_MODE_NATIVE               0
#define ZB_HOST_CONNECTION_MODE_NONE       0
#define ESP_ZB_DEVICE_TYPE_ED              0
#define ESP_ZB_ED_AGING_TIMEOUT_64MIN      64

/* ---- APS addressing ---- */
#define ESP_ZB_APS_ADDR_MODE_16_ENDP_PRESENT 0x02
#define ESP_ZB_ZCL_CMD_DIRECTION_TO_CLI      0x01

/* ---- Callback IDs ---- */
typedef enum {
    ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID = 0,
} esp_zb_core_action_callback_id_t;

/* ---- Signal types ---- */
typedef enum {
    ESP_ZB_ZDO_SIGNAL_SKIP_STARTUP = 0,
    ESP_ZB_BDB_SIGNAL_DEVICE_FIRST_START,
    ESP_ZB_BDB_SIGNAL_DEVICE_REBOOT,
    ESP_ZB_BDB_SIGNAL_STEERING,
} esp_zb_app_signal_type_t;

/* ---- Opaque list types (we just use void* internally) ---- */
typedef void esp_zb_ep_list_t;
typedef void esp_zb_cluster_list_t;
typedef void esp_zb_attribute_list_t;

/* ---- Config structs ---- */
typedef struct {
    struct { int radio_mode; } radio_config;
    struct { int host_connection_mode; } host_config;
} esp_zb_platform_config_t;

typedef struct {
    int ed_timeout;
    int keep_alive;
} esp_zb_zed_cfg_t;

typedef struct {
    int esp_zb_role;
    bool install_code_policy;
    union {
        esp_zb_zed_cfg_t zed_cfg;
    } nwk_cfg;
} esp_zb_cfg_t;

typedef struct {
    uint8_t endpoint;
    uint16_t app_profile_id;
    uint16_t app_device_id;
    uint8_t app_device_version;
} esp_zb_endpoint_config_t;

/* ---- Callback message types ---- */
typedef struct {
    uint8_t src_endpoint;
    uint8_t dst_endpoint;
    uint16_t cluster;
    union {
        uint16_t addr_short;
    } dst_addr_u;
} esp_zb_zcl_cmd_info_t;

typedef struct {
    void *value;
    uint16_t size;
} esp_zb_zcl_attr_data_t;

typedef struct {
    uint16_t id;
    esp_zb_zcl_attr_data_t data;
} esp_zb_zcl_attr_info_t;

typedef struct {
    esp_zb_zcl_cmd_info_t info;
    esp_zb_zcl_attr_info_t attribute;
} esp_zb_zcl_set_attr_value_message_t;

typedef struct {
    uint32_t *p_app_signal;
    esp_err_t esp_err_status;
} esp_zb_app_signal_t;

/* ---- Report command struct ---- */
typedef struct {
    struct {
        uint8_t src_endpoint;
        uint8_t dst_endpoint;
        union {
            uint16_t addr_short;
        } dst_addr_u;
    } zcl_basic_cmd;
    uint8_t address_mode;
    uint16_t clusterID;
    uint16_t attributeID;
    uint8_t direction;
} esp_zb_zcl_report_attr_cmd_t;

/* ---- On/Off Light config ---- */
typedef struct {
    int dummy;
} esp_zb_on_off_light_cfg_t;

#define ESP_ZB_DEFAULT_ON_OFF_LIGHT_CONFIG() { .dummy = 0 }

/* ---- Action handler callback type ---- */
typedef esp_err_t (*esp_zb_core_action_callback_t)(
    esp_zb_core_action_callback_id_t callback_id, const void *message);

/* ---- API function declarations ---- */
esp_err_t esp_zb_platform_config(esp_zb_platform_config_t *config);
void esp_zb_init(esp_zb_cfg_t *cfg);
esp_zb_ep_list_t *esp_zb_ep_list_create(void);
esp_zb_cluster_list_t *esp_zb_on_off_light_clusters_create(
    esp_zb_on_off_light_cfg_t *cfg);
esp_zb_attribute_list_t *esp_zb_cluster_list_get_cluster(
    esp_zb_cluster_list_t *clusters, uint16_t cluster_id, uint8_t role);
esp_err_t esp_zb_basic_cluster_add_attr(
    esp_zb_attribute_list_t *attr_list, uint16_t attr_id, void *value);
esp_err_t esp_zb_ep_list_add_ep(
    esp_zb_ep_list_t *ep_list, esp_zb_cluster_list_t *clusters,
    esp_zb_endpoint_config_t config);
esp_err_t esp_zb_device_register(esp_zb_ep_list_t *ep_list);
void esp_zb_core_action_handler_register(esp_zb_core_action_callback_t cb);
esp_err_t esp_zb_set_primary_network_channel_set(uint32_t mask);
esp_err_t esp_zb_start(bool autostart);
void esp_zb_lock_acquire(TickType_t timeout);
void esp_zb_lock_release(void);
esp_err_t esp_zb_zcl_set_attribute_val(
    uint8_t endpoint, uint16_t cluster_id, uint8_t role,
    uint16_t attr_id, void *value, bool check);
esp_err_t esp_zb_zcl_report_attr_cmd_req(esp_zb_zcl_report_attr_cmd_t *cmd);
esp_err_t esp_zb_bdb_start_top_level_commissioning(uint8_t mode);
bool esp_zb_bdb_is_factory_new(void);
void esp_zb_stack_main_loop(void);

/* ---- Signal handler (implemented by application) ---- */
void esp_zb_app_signal_handler(esp_zb_app_signal_t *signal_struct);

/* ---- Mock recording/inspection ---- */

typedef struct {
    /* Track calls for verification */
    int platform_config_count;
    int init_count;
    int ep_list_create_count;
    int clusters_create_count;
    int ep_add_count;
    int device_register_count;
    int action_handler_register_count;
    int channel_set_count;
    int start_count;
    int lock_acquire_count;
    int lock_release_count;
    int set_attr_val_count;
    int report_attr_count;
    int bdb_commission_count;
    int bdb_is_factory_new_count;
    int cluster_get_count;
    int basic_cluster_add_attr_count;

    /* Captured callback for testing */
    esp_zb_core_action_callback_t captured_action_handler;

    /* Last set_attribute_val args */
    uint8_t last_set_attr_endpoint;
    uint16_t last_set_attr_cluster;
    uint16_t last_set_attr_id;
    bool last_set_attr_bool_value;

    /* Last report args */
    uint8_t last_report_src_endpoint;
    uint16_t last_report_cluster;
    uint16_t last_report_attr;

    /* Last BDB commissioning mode */
    uint8_t last_bdb_mode;

    /* Return value for bdb_is_factory_new */
    bool factory_new_return;

    /* Last endpoint config for ep_list_add_ep */
    esp_zb_endpoint_config_t last_ep_config;

    /* Return value for report_attr */
    esp_err_t report_attr_return;
} zigbee_mock_state_t;

extern zigbee_mock_state_t zb_mock;
void zigbee_mock_reset(void);
