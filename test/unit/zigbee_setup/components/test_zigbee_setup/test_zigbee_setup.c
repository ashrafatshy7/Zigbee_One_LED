#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "unity.h"
#include "esp_zigbee_core.h"
#include "led_control.h"

/*
 * Unit tests for zigbee_setup.c
 *
 * Strategy: We #include the source file directly so we can access static
 * functions (zb_action_handler, find_led_by_endpoint) and static state
 * (s_leds, s_num_leds, s_zigbee_started).
 *
 * All Zigbee API calls are satisfied by the esp_zigbee mock component.
 */
#include "../../../../../components/zigbee_setup/zigbee_setup.c"

/* ---- Test helpers ---- */

static led_control_t test_led1;
static led_control_t test_led2;
static led_control_t test_led3;

static void zigbee_test_setup(void) {
    zigbee_mock_reset();

    memset(&test_led1, 0, sizeof(test_led1));
    memset(&test_led2, 0, sizeof(test_led2));
    memset(&test_led3, 0, sizeof(test_led3));

    test_led1.gpio = 9;
    test_led2.gpio = 10;
    test_led3.gpio = 11;

    /* Reset module statics (we have access since we #included the .c) */
    s_num_leds = 0;
    s_zigbee_started = false;
    memset(s_leds, 0, sizeof(s_leds));
}

/* Helper: set up the internal state as if zigbee_init_and_start was called */
static void setup_with_leds(int count) {
    led_control_t *leds[] = {&test_led1, &test_led2, &test_led3};
    s_num_leds = count;
    for (int i = 0; i < count && i < ZIGBEE_MAX_LEDS; i++) {
        s_leds[i] = leds[i];
    }
    s_zigbee_started = true;
}

/* Helper: build a SET_ATTR_VALUE message for On/Off cluster */
static esp_zb_zcl_set_attr_value_message_t make_onoff_msg(
    uint8_t endpoint, bool value) {
    esp_zb_zcl_set_attr_value_message_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.info.dst_endpoint = endpoint;
    msg.info.cluster = ESP_ZB_ZCL_CLUSTER_ID_ON_OFF;
    msg.attribute.id = ESP_ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID;
    msg.attribute.data.value = &value;
    return msg;
}

/* Helper: build a SET_ATTR_VALUE message for Identify cluster */
static esp_zb_zcl_set_attr_value_message_t make_identify_msg(
    uint8_t endpoint, uint16_t seconds) {
    esp_zb_zcl_set_attr_value_message_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.info.dst_endpoint = endpoint;
    msg.info.cluster = ESP_ZB_ZCL_CLUSTER_ID_IDENTIFY;
    msg.attribute.id = ESP_ZB_ZCL_ATTR_IDENTIFY_IDENTIFY_TIME_ID;
    msg.attribute.data.value = &seconds;
    return msg;
}

/* ============================================================
   CATEGORY 1: find_led_by_endpoint (static, tested indirectly)
   ============================================================ */

TEST_CASE("Zigbee: find_led_by_endpoint - EP 1 maps to LED index 0", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(2);

    led_control_t *result = find_led_by_endpoint(1);
    TEST_ASSERT_EQUAL_PTR(&test_led1, result);
}

TEST_CASE("Zigbee: find_led_by_endpoint - EP 2 maps to LED index 1", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(2);

    led_control_t *result = find_led_by_endpoint(2);
    TEST_ASSERT_EQUAL_PTR(&test_led2, result);
}

TEST_CASE("Zigbee: find_led_by_endpoint - EP 0 returns NULL (ZDO endpoint)", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(2);

    led_control_t *result = find_led_by_endpoint(0);
    TEST_ASSERT_NULL(result);
}

TEST_CASE("Zigbee: find_led_by_endpoint - EP beyond num_leds returns NULL", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(1); /* Only EP 1 exists */

    TEST_ASSERT_NULL(find_led_by_endpoint(2));
    TEST_ASSERT_NULL(find_led_by_endpoint(100));
    TEST_ASSERT_NULL(find_led_by_endpoint(255));
}

TEST_CASE("Zigbee: find_led_by_endpoint - No LEDs registered", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(0);

    TEST_ASSERT_NULL(find_led_by_endpoint(1));
    TEST_ASSERT_NULL(find_led_by_endpoint(0));
}

/* ============================================================
   CATEGORY 2: zb_action_handler — On/Off commands
   ============================================================ */

TEST_CASE("Zigbee: action_handler - On/Off ON sets LED state true", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(1);
    test_led1.state = false;

    bool value = true;
    esp_zb_zcl_set_attr_value_message_t msg = make_onoff_msg(1, value);
    /* Fix: the pointer must remain valid */
    msg.attribute.data.value = &value;

    esp_err_t ret = zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &msg);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    TEST_ASSERT_TRUE(test_led1.state);
}

TEST_CASE("Zigbee: action_handler - On/Off OFF sets LED state false", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(1);
    test_led1.state = true;

    bool value = false;
    esp_zb_zcl_set_attr_value_message_t msg = make_onoff_msg(1, value);
    msg.attribute.data.value = &value;

    zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &msg);
    TEST_ASSERT_FALSE(test_led1.state);
}

TEST_CASE("Zigbee: action_handler - On/Off targets correct LED in multi-LED setup", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(3);
    test_led1.state = false;
    test_led2.state = false;
    test_led3.state = false;

    /* Turn ON LED 2 only */
    bool value = true;
    esp_zb_zcl_set_attr_value_message_t msg = make_onoff_msg(2, value);
    msg.attribute.data.value = &value;

    zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &msg);
    TEST_ASSERT_FALSE(test_led1.state); /* unchanged */
    TEST_ASSERT_TRUE(test_led2.state);  /* changed */
    TEST_ASSERT_FALSE(test_led3.state); /* unchanged */
}

/* ============================================================
   CATEGORY 3: zb_action_handler — Identify commands
   ============================================================ */

TEST_CASE("Zigbee: action_handler - Identify starts identify task", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(1);
    test_led1.identify_task_handle = NULL;

    uint16_t seconds = 3;
    esp_zb_zcl_set_attr_value_message_t msg = make_identify_msg(1, seconds);
    msg.attribute.data.value = &seconds;

    zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &msg);
    /* Identify task should have been started */
    TEST_ASSERT_NOT_NULL(test_led1.identify_task_handle);

    /* Wait for it to finish */
    vTaskDelay(pdMS_TO_TICKS(3500));
    TEST_ASSERT_NULL(test_led1.identify_task_handle);
}

TEST_CASE("Zigbee: action_handler - Identify 0 seconds does NOT start task", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(1);
    test_led1.identify_task_handle = NULL;

    uint16_t seconds = 0;
    esp_zb_zcl_set_attr_value_message_t msg = make_identify_msg(1, seconds);
    msg.attribute.data.value = &seconds;

    zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &msg);
    TEST_ASSERT_NULL(test_led1.identify_task_handle);
}

/* ============================================================
   CATEGORY 4: zb_action_handler — Invalid/edge cases
   ============================================================ */

TEST_CASE("Zigbee: action_handler - Invalid endpoint is silently ignored", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(1);
    test_led1.state = false;

    bool value = true;
    esp_zb_zcl_set_attr_value_message_t msg = make_onoff_msg(99, value);
    msg.attribute.data.value = &value;

    esp_err_t ret = zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &msg);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    TEST_ASSERT_FALSE(test_led1.state); /* unchanged */
}

TEST_CASE("Zigbee: action_handler - EP 0 (ZDO) is silently ignored", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(1);
    test_led1.state = false;

    bool value = true;
    esp_zb_zcl_set_attr_value_message_t msg = make_onoff_msg(0, value);
    msg.attribute.data.value = &value;

    zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &msg);
    TEST_ASSERT_FALSE(test_led1.state);
}

TEST_CASE("Zigbee: action_handler - Unknown cluster is ignored", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(1);
    test_led1.state = false;

    bool value = true;
    esp_zb_zcl_set_attr_value_message_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.info.dst_endpoint = 1;
    msg.info.cluster = 0x9999; /* unknown cluster */
    msg.attribute.id = 0;
    msg.attribute.data.value = &value;

    zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &msg);
    TEST_ASSERT_FALSE(test_led1.state); /* unchanged */
}

TEST_CASE("Zigbee: action_handler - Unknown callback ID is handled", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(1);

    /* Passing a callback ID that doesn't match any case */
    esp_err_t ret = zb_action_handler(999, NULL);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
}

/* ============================================================
   CATEGORY 5: esp_zb_app_signal_handler
   ============================================================ */

TEST_CASE("Zigbee: signal_handler - SKIP_STARTUP triggers BDB init", "[zigbee_setup]") {
    zigbee_test_setup();

    uint32_t signal = ESP_ZB_ZDO_SIGNAL_SKIP_STARTUP;
    esp_zb_app_signal_t sig = {
        .p_app_signal = &signal,
        .esp_err_status = ESP_OK,
    };

    esp_zb_app_signal_handler(&sig);
    TEST_ASSERT_EQUAL(1, zb_mock.bdb_commission_count);
    TEST_ASSERT_EQUAL(ESP_ZB_BDB_MODE_INITIALIZATION, zb_mock.last_bdb_mode);
}

TEST_CASE("Zigbee: signal_handler - FIRST_START factory new starts steering", "[zigbee_setup]") {
    zigbee_test_setup();
    zb_mock.factory_new_return = true;

    uint32_t signal = ESP_ZB_BDB_SIGNAL_DEVICE_FIRST_START;
    esp_zb_app_signal_t sig = {
        .p_app_signal = &signal,
        .esp_err_status = ESP_OK,
    };

    esp_zb_app_signal_handler(&sig);
    TEST_ASSERT_EQUAL(1, zb_mock.bdb_commission_count);
    TEST_ASSERT_EQUAL(ESP_ZB_BDB_MODE_NETWORK_STEERING, zb_mock.last_bdb_mode);
}

TEST_CASE("Zigbee: signal_handler - REBOOT not factory new skips steering", "[zigbee_setup]") {
    zigbee_test_setup();
    zb_mock.factory_new_return = false;

    uint32_t signal = ESP_ZB_BDB_SIGNAL_DEVICE_REBOOT;
    esp_zb_app_signal_t sig = {
        .p_app_signal = &signal,
        .esp_err_status = ESP_OK,
    };

    esp_zb_app_signal_handler(&sig);
    /* Should NOT start commissioning */
    TEST_ASSERT_EQUAL(0, zb_mock.bdb_commission_count);
}

TEST_CASE("Zigbee: signal_handler - FIRST_START with error retries init", "[zigbee_setup]") {
    zigbee_test_setup();

    uint32_t signal = ESP_ZB_BDB_SIGNAL_DEVICE_FIRST_START;
    esp_zb_app_signal_t sig = {
        .p_app_signal = &signal,
        .esp_err_status = ESP_FAIL,
    };

    esp_zb_app_signal_handler(&sig);
    TEST_ASSERT_EQUAL(1, zb_mock.bdb_commission_count);
    TEST_ASSERT_EQUAL(ESP_ZB_BDB_MODE_INITIALIZATION, zb_mock.last_bdb_mode);
}

TEST_CASE("Zigbee: signal_handler - STEERING success does not retry", "[zigbee_setup]") {
    zigbee_test_setup();

    uint32_t signal = ESP_ZB_BDB_SIGNAL_STEERING;
    esp_zb_app_signal_t sig = {
        .p_app_signal = &signal,
        .esp_err_status = ESP_OK,
    };

    esp_zb_app_signal_handler(&sig);
    TEST_ASSERT_EQUAL(0, zb_mock.bdb_commission_count);
}

TEST_CASE("Zigbee: signal_handler - STEERING failure retries steering", "[zigbee_setup]") {
    zigbee_test_setup();

    uint32_t signal = ESP_ZB_BDB_SIGNAL_STEERING;
    esp_zb_app_signal_t sig = {
        .p_app_signal = &signal,
        .esp_err_status = ESP_FAIL,
    };

    esp_zb_app_signal_handler(&sig);
    TEST_ASSERT_EQUAL(1, zb_mock.bdb_commission_count);
    TEST_ASSERT_EQUAL(ESP_ZB_BDB_MODE_NETWORK_STEERING, zb_mock.last_bdb_mode);
}

/* ============================================================
   CATEGORY 6: zigbee_report_onoff_state
   ============================================================ */

TEST_CASE("Zigbee: report_onoff - Before init, call is skipped (guard)", "[zigbee_setup]") {
    zigbee_test_setup();
    s_zigbee_started = false;

    zigbee_report_onoff_state(1, true);
    TEST_ASSERT_EQUAL(0, zb_mock.set_attr_val_count);
    TEST_ASSERT_EQUAL(0, zb_mock.report_attr_count);
    TEST_ASSERT_EQUAL(0, zb_mock.lock_acquire_count);
}

TEST_CASE("Zigbee: report_onoff - After init, sets attribute and reports", "[zigbee_setup]") {
    zigbee_test_setup();
    s_zigbee_started = true;

    zigbee_report_onoff_state(1, true);

    /* Should acquire lock, set attr, release, then report */
    TEST_ASSERT_EQUAL(2, zb_mock.lock_acquire_count); /* set_attr + report */
    TEST_ASSERT_EQUAL(2, zb_mock.lock_release_count);
    TEST_ASSERT_EQUAL(1, zb_mock.set_attr_val_count);
    TEST_ASSERT_EQUAL(1, zb_mock.report_attr_count);

    /* Verify correct args passed */
    TEST_ASSERT_EQUAL(1, zb_mock.last_set_attr_endpoint);
    TEST_ASSERT_EQUAL(ESP_ZB_ZCL_CLUSTER_ID_ON_OFF, zb_mock.last_set_attr_cluster);
    TEST_ASSERT_EQUAL(ESP_ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID, zb_mock.last_set_attr_id);
    TEST_ASSERT_TRUE(zb_mock.last_set_attr_bool_value);

    /* Verify report targets correct endpoint */
    TEST_ASSERT_EQUAL(1, zb_mock.last_report_src_endpoint);
    TEST_ASSERT_EQUAL(ESP_ZB_ZCL_CLUSTER_ID_ON_OFF, zb_mock.last_report_cluster);
}

TEST_CASE("Zigbee: report_onoff - OFF state passes false to attribute", "[zigbee_setup]") {
    zigbee_test_setup();
    s_zigbee_started = true;

    zigbee_report_onoff_state(2, false);

    TEST_ASSERT_EQUAL(2, zb_mock.last_set_attr_endpoint);
    TEST_ASSERT_FALSE(zb_mock.last_set_attr_bool_value);
}

TEST_CASE("Zigbee: report_onoff - Report error is handled gracefully", "[zigbee_setup]") {
    zigbee_test_setup();
    s_zigbee_started = true;
    zb_mock.report_attr_return = ESP_FAIL;

    /* Should not crash even if report fails */
    zigbee_report_onoff_state(1, true);
    TEST_ASSERT_EQUAL(1, zb_mock.report_attr_count);
}

/* ============================================================
   CATEGORY 7: zigbee_init_and_start
   ============================================================ */

TEST_CASE("Zigbee: init_and_start - Registers all LEDs as endpoints", "[zigbee_setup]") {
    zigbee_test_setup();

    led_control_t *leds[] = {&test_led1, &test_led2};
    zigbee_init_and_start(leds, 2);

    /* Verify platform config, init, device registration */
    TEST_ASSERT_EQUAL(1, zb_mock.platform_config_count);
    TEST_ASSERT_EQUAL(1, zb_mock.init_count);
    TEST_ASSERT_EQUAL(1, zb_mock.ep_list_create_count);
    TEST_ASSERT_EQUAL(2, zb_mock.clusters_create_count);
    TEST_ASSERT_EQUAL(2, zb_mock.ep_add_count);
    TEST_ASSERT_EQUAL(1, zb_mock.device_register_count);
    TEST_ASSERT_EQUAL(1, zb_mock.action_handler_register_count);
    TEST_ASSERT_EQUAL(1, zb_mock.start_count);

    /* Verify LED array was stored */
    TEST_ASSERT_EQUAL_PTR(&test_led1, s_leds[0]);
    TEST_ASSERT_EQUAL_PTR(&test_led2, s_leds[1]);
    TEST_ASSERT_EQUAL(2, s_num_leds);
    TEST_ASSERT_TRUE(s_zigbee_started);
}

TEST_CASE("Zigbee: init_and_start - Single LED gets device identification", "[zigbee_setup]") {
    zigbee_test_setup();

    led_control_t *leds[] = {&test_led1};
    zigbee_init_and_start(leds, 1);

    /* Primary endpoint should get device identification (manufacturer + model) */
    TEST_ASSERT_GREATER_THAN(0, zb_mock.cluster_get_count);
    TEST_ASSERT_EQUAL(2, zb_mock.basic_cluster_add_attr_count); /* manufacturer + model */
}

TEST_CASE("Zigbee: init_and_start - Callback is captured and callable", "[zigbee_setup]") {
    zigbee_test_setup();

    led_control_t *leds[] = {&test_led1};
    zigbee_init_and_start(leds, 1);

    /* The action handler should have been captured by our mock */
    TEST_ASSERT_NOT_NULL(zb_mock.captured_action_handler);

    /* Call it via the captured pointer — should work like calling zb_action_handler */
    test_led1.state = false;
    bool value = true;
    esp_zb_zcl_set_attr_value_message_t msg = make_onoff_msg(1, value);
    msg.attribute.data.value = &value;

    esp_err_t ret = zb_mock.captured_action_handler(
        ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &msg);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    TEST_ASSERT_TRUE(test_led1.state);
}

TEST_CASE("Zigbee: init_and_start - Zero LEDs still initializes stack", "[zigbee_setup]") {
    zigbee_test_setup();

    led_control_t *leds[] = {};
    zigbee_init_and_start(leds, 0);

    TEST_ASSERT_EQUAL(1, zb_mock.init_count);
    TEST_ASSERT_EQUAL(0, zb_mock.ep_add_count);
    TEST_ASSERT_EQUAL(0, s_num_leds);
    TEST_ASSERT_TRUE(s_zigbee_started);
}

TEST_CASE("Zigbee: init_and_start - Max LEDs clamped to ZIGBEE_MAX_LEDS", "[zigbee_setup]") {
    zigbee_test_setup();

    /* Try to register more than ZIGBEE_MAX_LEDS */
    led_control_t extra_leds[ZIGBEE_MAX_LEDS + 2];
    led_control_t *led_ptrs[ZIGBEE_MAX_LEDS + 2];
    for (int i = 0; i < ZIGBEE_MAX_LEDS + 2; i++) {
        memset(&extra_leds[i], 0, sizeof(led_control_t));
        extra_leds[i].gpio = i;
        led_ptrs[i] = &extra_leds[i];
    }

    zigbee_init_and_start(led_ptrs, ZIGBEE_MAX_LEDS + 2);

    /* The endpoint registration loop uses num_leds (not clamped), 
       but the s_leds array storage is clamped */
    TEST_ASSERT_EQUAL_PTR(&extra_leds[0], s_leds[0]);
    TEST_ASSERT_EQUAL_PTR(&extra_leds[ZIGBEE_MAX_LEDS - 1],
                          s_leds[ZIGBEE_MAX_LEDS - 1]);
}

/* ============================================================
   CATEGORY 8: Edge Cases & Boundary Conditions
   ============================================================ */

/* -- find_led_by_endpoint boundaries -- */

TEST_CASE("Zigbee: Boundary - find_led EP 255 with 1 LED returns NULL", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(1);

    TEST_ASSERT_NULL(find_led_by_endpoint(255));
}

TEST_CASE("Zigbee: Boundary - find_led EP = num_leds (off-by-one)", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(3);

    /* EP 3 = index 2, which IS valid for 3 LEDs */
    TEST_ASSERT_EQUAL_PTR(&test_led3, find_led_by_endpoint(3));
    /* EP 4 = index 3, which is OUT of bounds */
    TEST_ASSERT_NULL(find_led_by_endpoint(4));
}

TEST_CASE("Zigbee: Boundary - find_led EP = num_leds + 1 (out-of-bounds)", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(2);

    /* EP 3 = index 2, only 2 LEDs registered */
    TEST_ASSERT_NULL(find_led_by_endpoint(3));
}

/* -- Action handler: wrong attribute IDs -- */

TEST_CASE("Zigbee: Edge - On/Off cluster with wrong attribute ID is ignored", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(1);
    test_led1.state = false;

    bool value = true;
    esp_zb_zcl_set_attr_value_message_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.info.dst_endpoint = 1;
    msg.info.cluster = ESP_ZB_ZCL_CLUSTER_ID_ON_OFF;
    msg.attribute.id = 0x9999; /* Wrong attribute ID */
    msg.attribute.data.value = &value;

    zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &msg);
    /* State should NOT change since attribute ID doesn't match */
    TEST_ASSERT_FALSE(test_led1.state);
}

TEST_CASE("Zigbee: Edge - Identify cluster with wrong attribute ID is ignored", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(1);
    test_led1.identify_task_handle = NULL;

    uint16_t seconds = 5;
    esp_zb_zcl_set_attr_value_message_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.info.dst_endpoint = 1;
    msg.info.cluster = ESP_ZB_ZCL_CLUSTER_ID_IDENTIFY;
    msg.attribute.id = 0x9999; /* Wrong attribute ID */
    msg.attribute.data.value = &seconds;

    zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &msg);
    /* No identify task should be created */
    TEST_ASSERT_NULL(test_led1.identify_task_handle);
}

/* -- Action handler: EP 255 boundary -- */

TEST_CASE("Zigbee: Boundary - Action handler with EP 255", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(1);
    test_led1.state = false;

    bool value = true;
    esp_zb_zcl_set_attr_value_message_t msg = make_onoff_msg(255, value);
    msg.attribute.data.value = &value;

    esp_err_t ret = zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &msg);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    /* EP 255 = index 254, but only 1 LED → ignored */
    TEST_ASSERT_FALSE(test_led1.state);
}

/* -- Action handler: On/Off while identify is running -- */

TEST_CASE("Zigbee: Edge - On/Off command while identify is running on same LED", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(1);
    test_led1.state = false;
    test_led1.identify_task_handle = NULL;

    /* Start identify */
    uint16_t seconds = 2;
    esp_zb_zcl_set_attr_value_message_t id_msg = make_identify_msg(1, seconds);
    id_msg.attribute.data.value = &seconds;
    zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &id_msg);
    TEST_ASSERT_NOT_NULL(test_led1.identify_task_handle);

    /* Send On/Off while identify is running */
    bool value = true;
    esp_zb_zcl_set_attr_value_message_t on_msg = make_onoff_msg(1, value);
    on_msg.attribute.data.value = &value;
    zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &on_msg);
    TEST_ASSERT_TRUE(test_led1.state);

    /* Wait for identify to complete - should not crash */
    vTaskDelay(pdMS_TO_TICKS(2500));
    TEST_ASSERT_NULL(test_led1.identify_task_handle);
}

/* -- Action handler: On/Off on different LED while identify runs -- */

TEST_CASE("Zigbee: Edge - On/Off on LED2 while LED1 is identifying", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(2);
    test_led1.identify_task_handle = NULL;
    test_led2.state = false;

    /* Start identify on LED1 */
    uint16_t seconds = 2;
    esp_zb_zcl_set_attr_value_message_t id_msg = make_identify_msg(1, seconds);
    id_msg.attribute.data.value = &seconds;
    zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &id_msg);

    /* On/Off on LED2 should work independently */
    bool value = true;
    esp_zb_zcl_set_attr_value_message_t on_msg = make_onoff_msg(2, value);
    on_msg.attribute.data.value = &value;
    zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &on_msg);
    TEST_ASSERT_TRUE(test_led2.state);

    vTaskDelay(pdMS_TO_TICKS(2500));
    TEST_ASSERT_NULL(test_led1.identify_task_handle);
}

/* -- Action handler: rapid On/Off toggles -- */

TEST_CASE("Zigbee: Stress - Rapid On/Off 50 times on same endpoint", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(1);
    test_led1.state = false;

    for (int i = 0; i < 50; i++) {
        bool value = (i % 2 == 0);
        esp_zb_zcl_set_attr_value_message_t msg = make_onoff_msg(1, value);
        msg.attribute.data.value = &value;
        zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &msg);
    }
    /* 50 iterations: 0=ON,1=OFF,2=ON,...,49=OFF → last was OFF (49 is odd → false) */
    TEST_ASSERT_FALSE(test_led1.state);
}

/* -- Signal handler: unknown signal type -- */

TEST_CASE("Zigbee: Edge - Signal handler with unknown signal type", "[zigbee_setup]") {
    zigbee_test_setup();

    uint32_t signal = 0xFF; /* Unknown signal */
    esp_zb_app_signal_t sig = {
        .p_app_signal = &signal,
        .esp_err_status = ESP_OK,
    };

    /* Should not crash, just prints and does nothing */
    esp_zb_app_signal_handler(&sig);
    TEST_ASSERT_EQUAL(0, zb_mock.bdb_commission_count);
}

TEST_CASE("Zigbee: Edge - Signal handler REBOOT with error retries init", "[zigbee_setup]") {
    zigbee_test_setup();

    uint32_t signal = ESP_ZB_BDB_SIGNAL_DEVICE_REBOOT;
    esp_zb_app_signal_t sig = {
        .p_app_signal = &signal,
        .esp_err_status = ESP_FAIL,
    };

    esp_zb_app_signal_handler(&sig);
    TEST_ASSERT_EQUAL(1, zb_mock.bdb_commission_count);
    TEST_ASSERT_EQUAL(ESP_ZB_BDB_MODE_INITIALIZATION, zb_mock.last_bdb_mode);
}

/* -- Report: boundary endpoints -- */

TEST_CASE("Zigbee: Boundary - Report with endpoint 0", "[zigbee_setup]") {
    zigbee_test_setup();
    s_zigbee_started = true;

    /* EP 0 is ZDO - but report function doesn't validate, just passes through */
    zigbee_report_onoff_state(0, true);
    TEST_ASSERT_EQUAL(1, zb_mock.set_attr_val_count);
    TEST_ASSERT_EQUAL(0, zb_mock.last_set_attr_endpoint);
}

TEST_CASE("Zigbee: Boundary - Report with endpoint 255", "[zigbee_setup]") {
    zigbee_test_setup();
    s_zigbee_started = true;

    zigbee_report_onoff_state(255, false);
    TEST_ASSERT_EQUAL(1, zb_mock.set_attr_val_count);
    TEST_ASSERT_EQUAL(255, zb_mock.last_set_attr_endpoint);
    TEST_ASSERT_FALSE(zb_mock.last_set_attr_bool_value);
}

/* -- Report: rapid succession -- */

TEST_CASE("Zigbee: Stress - Rapid report 20 times", "[zigbee_setup]") {
    zigbee_test_setup();
    s_zigbee_started = true;

    for (int i = 0; i < 20; i++) {
        zigbee_report_onoff_state(1, i % 2 == 0);
    }

    TEST_ASSERT_EQUAL(20, zb_mock.set_attr_val_count);
    TEST_ASSERT_EQUAL(20, zb_mock.report_attr_count);
    TEST_ASSERT_EQUAL(40, zb_mock.lock_acquire_count); /* 2 per report */
    TEST_ASSERT_EQUAL(40, zb_mock.lock_release_count);
}

/* -- Report: toggle between true/false -- */

TEST_CASE("Zigbee: Edge - Report alternating true/false captures last value", "[zigbee_setup]") {
    zigbee_test_setup();
    s_zigbee_started = true;

    zigbee_report_onoff_state(1, true);
    TEST_ASSERT_TRUE(zb_mock.last_set_attr_bool_value);

    zigbee_report_onoff_state(1, false);
    TEST_ASSERT_FALSE(zb_mock.last_set_attr_bool_value);

    zigbee_report_onoff_state(1, true);
    TEST_ASSERT_TRUE(zb_mock.last_set_attr_bool_value);
}

/* -- Init: double initialization -- */

TEST_CASE("Zigbee: Edge - Double init overwrites LED array", "[zigbee_setup]") {
    zigbee_test_setup();

    led_control_t *leds1[] = {&test_led1};
    zigbee_init_and_start(leds1, 1);
    TEST_ASSERT_EQUAL_PTR(&test_led1, s_leds[0]);
    TEST_ASSERT_EQUAL(1, s_num_leds);

    /* Second init with different LEDs */
    led_control_t *leds2[] = {&test_led2, &test_led3};
    zigbee_init_and_start(leds2, 2);
    TEST_ASSERT_EQUAL_PTR(&test_led2, s_leds[0]);
    TEST_ASSERT_EQUAL_PTR(&test_led3, s_leds[1]);
    TEST_ASSERT_EQUAL(2, s_num_leds);
    TEST_ASSERT_EQUAL(2, zb_mock.init_count);
}

/* -- Init: exactly ZIGBEE_MAX_LEDS -- */

TEST_CASE("Zigbee: Boundary - Init with exactly ZIGBEE_MAX_LEDS", "[zigbee_setup]") {
    zigbee_test_setup();

    led_control_t leds[ZIGBEE_MAX_LEDS];
    led_control_t *led_ptrs[ZIGBEE_MAX_LEDS];
    for (int i = 0; i < ZIGBEE_MAX_LEDS; i++) {
        memset(&leds[i], 0, sizeof(led_control_t));
        leds[i].gpio = i;
        led_ptrs[i] = &leds[i];
    }

    zigbee_init_and_start(led_ptrs, ZIGBEE_MAX_LEDS);

    TEST_ASSERT_EQUAL(ZIGBEE_MAX_LEDS, s_num_leds);
    TEST_ASSERT_EQUAL(ZIGBEE_MAX_LEDS, zb_mock.ep_add_count);
    /* Verify all stored correctly */
    for (int i = 0; i < ZIGBEE_MAX_LEDS; i++) {
        TEST_ASSERT_EQUAL_PTR(&leds[i], s_leds[i]);
    }
}

/* -- Init: only primary gets device identification -- */

TEST_CASE("Zigbee: Edge - Only first LED gets manufacturer/model attrs", "[zigbee_setup]") {
    zigbee_test_setup();

    led_control_t *leds[] = {&test_led1, &test_led2, &test_led3};
    zigbee_init_and_start(leds, 3);

    /* Only the primary (first) endpoint gets add_device_identification.
       It calls cluster_list_get_cluster once and basic_cluster_add_attr twice.
       Subsequent endpoints do NOT call add_device_identification. */
    TEST_ASSERT_EQUAL(1, zb_mock.cluster_get_count);
    TEST_ASSERT_EQUAL(2, zb_mock.basic_cluster_add_attr_count);
}

/* -- Action handler: On/Off all LEDs in sequence -- */

TEST_CASE("Zigbee: Edge - Turn all 3 LEDs ON then OFF in sequence", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(3);
    test_led1.state = false;
    test_led2.state = false;
    test_led3.state = false;

    /* Turn all ON */
    for (int ep = 1; ep <= 3; ep++) {
        bool value = true;
        esp_zb_zcl_set_attr_value_message_t msg = make_onoff_msg(ep, value);
        msg.attribute.data.value = &value;
        zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &msg);
    }
    TEST_ASSERT_TRUE(test_led1.state);
    TEST_ASSERT_TRUE(test_led2.state);
    TEST_ASSERT_TRUE(test_led3.state);

    /* Turn all OFF */
    for (int ep = 1; ep <= 3; ep++) {
        bool value = false;
        esp_zb_zcl_set_attr_value_message_t msg = make_onoff_msg(ep, value);
        msg.attribute.data.value = &value;
        zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &msg);
    }
    TEST_ASSERT_FALSE(test_led1.state);
    TEST_ASSERT_FALSE(test_led2.state);
    TEST_ASSERT_FALSE(test_led3.state);
}

/* -- Action handler: Basic cluster in message (not On/Off or Identify) -- */

TEST_CASE("Zigbee: Edge - Basic cluster command on valid endpoint is ignored", "[zigbee_setup]") {
    zigbee_test_setup();
    setup_with_leds(1);
    test_led1.state = false;

    bool value = true;
    esp_zb_zcl_set_attr_value_message_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.info.dst_endpoint = 1;
    msg.info.cluster = ESP_ZB_ZCL_CLUSTER_ID_BASIC; /* Basic cluster */
    msg.attribute.id = 0;
    msg.attribute.data.value = &value;

    zb_action_handler(ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID, &msg);
    /* Basic cluster isn't handled → state unchanged */
    TEST_ASSERT_FALSE(test_led1.state);
}
