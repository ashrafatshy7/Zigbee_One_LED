#include "esp_zigbee_core.h"
#include <string.h>

zigbee_mock_state_t zb_mock;

void zigbee_mock_reset(void) {
    memset(&zb_mock, 0, sizeof(zb_mock));
    zb_mock.report_attr_return = ESP_OK;
}

/* ---- Stub implementations that record calls ---- */

esp_err_t esp_zb_platform_config(esp_zb_platform_config_t *config) {
    zb_mock.platform_config_count++;
    (void)config;
    return ESP_OK;
}

void esp_zb_init(esp_zb_cfg_t *cfg) {
    zb_mock.init_count++;
    (void)cfg;
}

esp_zb_ep_list_t *esp_zb_ep_list_create(void) {
    zb_mock.ep_list_create_count++;
    /* Return a non-NULL dummy pointer */
    static int dummy_ep_list;
    return &dummy_ep_list;
}

esp_zb_cluster_list_t *esp_zb_on_off_light_clusters_create(
    esp_zb_on_off_light_cfg_t *cfg) {
    zb_mock.clusters_create_count++;
    (void)cfg;
    static int dummy_clusters;
    return &dummy_clusters;
}

esp_zb_attribute_list_t *esp_zb_cluster_list_get_cluster(
    esp_zb_cluster_list_t *clusters, uint16_t cluster_id, uint8_t role) {
    zb_mock.cluster_get_count++;
    (void)clusters;
    (void)cluster_id;
    (void)role;
    /* Return non-NULL so add_device_identification() proceeds */
    static int dummy_attr_list;
    return &dummy_attr_list;
}

esp_err_t esp_zb_basic_cluster_add_attr(
    esp_zb_attribute_list_t *attr_list, uint16_t attr_id, void *value) {
    zb_mock.basic_cluster_add_attr_count++;
    (void)attr_list;
    (void)attr_id;
    (void)value;
    return ESP_OK;
}

esp_err_t esp_zb_ep_list_add_ep(
    esp_zb_ep_list_t *ep_list, esp_zb_cluster_list_t *clusters,
    esp_zb_endpoint_config_t config) {
    zb_mock.ep_add_count++;
    zb_mock.last_ep_config = config;
    (void)ep_list;
    (void)clusters;
    return ESP_OK;
}

esp_err_t esp_zb_device_register(esp_zb_ep_list_t *ep_list) {
    zb_mock.device_register_count++;
    (void)ep_list;
    return ESP_OK;
}

void esp_zb_core_action_handler_register(esp_zb_core_action_callback_t cb) {
    zb_mock.action_handler_register_count++;
    zb_mock.captured_action_handler = cb;
}

esp_err_t esp_zb_set_primary_network_channel_set(uint32_t mask) {
    zb_mock.channel_set_count++;
    (void)mask;
    return ESP_OK;
}

esp_err_t esp_zb_start(bool autostart) {
    zb_mock.start_count++;
    (void)autostart;
    return ESP_OK;
}

void esp_zb_lock_acquire(TickType_t timeout) {
    zb_mock.lock_acquire_count++;
    (void)timeout;
}

void esp_zb_lock_release(void) {
    zb_mock.lock_release_count++;
}

esp_err_t esp_zb_zcl_set_attribute_val(
    uint8_t endpoint, uint16_t cluster_id, uint8_t role,
    uint16_t attr_id, void *value, bool check) {
    zb_mock.set_attr_val_count++;
    zb_mock.last_set_attr_endpoint = endpoint;
    zb_mock.last_set_attr_cluster = cluster_id;
    zb_mock.last_set_attr_id = attr_id;
    if (value) {
        zb_mock.last_set_attr_bool_value = *(bool *)value;
    }
    (void)role;
    (void)check;
    return ESP_OK;
}

esp_err_t esp_zb_zcl_report_attr_cmd_req(esp_zb_zcl_report_attr_cmd_t *cmd) {
    zb_mock.report_attr_count++;
    if (cmd) {
        zb_mock.last_report_src_endpoint = cmd->zcl_basic_cmd.src_endpoint;
        zb_mock.last_report_cluster = cmd->clusterID;
        zb_mock.last_report_attr = cmd->attributeID;
    }
    return zb_mock.report_attr_return;
}

esp_err_t esp_zb_bdb_start_top_level_commissioning(uint8_t mode) {
    zb_mock.bdb_commission_count++;
    zb_mock.last_bdb_mode = mode;
    return ESP_OK;
}

bool esp_zb_bdb_is_factory_new(void) {
    zb_mock.bdb_is_factory_new_count++;
    return zb_mock.factory_new_return;
}

void esp_zb_stack_main_loop(void) {
    /* no-op */
}
