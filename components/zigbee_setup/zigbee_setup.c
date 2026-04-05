#include "zigbee_setup.h"
#include "esp_zigbee_core.h"
#include "ha/esp_zigbee_ha_standard.h"
#include <stdio.h>
#include <string.h>

static led_control_t *s_leds[ZIGBEE_MAX_LEDS];
static int s_num_leds = 0;
static bool s_zigbee_started = false;

static int led_endpoint(int index) { return index + 1; }

// Look up a LED by endpoint number, returns NULL if not a LED endpoint
static led_control_t *find_led_by_endpoint(uint8_t ep) {
  int index = ep - 1;
  if (index >= 0 && index < s_num_leds) {
    return s_leds[index];
  }
  return NULL;
}

// 1. Handle incoming commands from Home Assistant
static esp_err_t zb_action_handler(esp_zb_core_action_callback_id_t callback_id,
                                   const void *message) {
  esp_err_t ret = ESP_OK;

  printf("Zigbee Callback Triggered: ID 0x%02x\n", callback_id);

  switch (callback_id) {
  case ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID: {
    const esp_zb_zcl_set_attr_value_message_t *msg =
        (esp_zb_zcl_set_attr_value_message_t *)message;

    uint8_t ep = msg->info.dst_endpoint;
    printf("SET_ATTR Endpoint: %d, Cluster: 0x%04x, Attr: 0x%04x\n", ep,
           msg->info.cluster, msg->attribute.id);

    // --- LED commands (On/Off + Identify) ---
    led_control_t *led = find_led_by_endpoint(ep);
    if (led) {
      if (msg->info.cluster == ESP_ZB_ZCL_CLUSTER_ID_ON_OFF) {
        if (msg->attribute.id == ESP_ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID) {
          bool light_state = *(bool *)msg->attribute.data.value;
          printf("Zigbee Light Command (EP %d): %s\n", ep,
                 light_state ? "ON" : "OFF");
          led_control_set_main_state(led, light_state);
        }
      } else if (msg->info.cluster == ESP_ZB_ZCL_CLUSTER_ID_IDENTIFY) {
        if (msg->attribute.id == ESP_ZB_ZCL_ATTR_IDENTIFY_IDENTIFY_TIME_ID) {
          uint16_t identify_time = *(uint16_t *)msg->attribute.data.value;
          printf("Zigbee Identify Command (EP %d): Blink for %d seconds\n", ep,
                 identify_time);
          if (identify_time > 0) {
            led_control_start_identify(led, identify_time);
          }
        }
      }
    }
    break;
  }
  default:
    break;
  }
  return ret;
}

// ============================================================
// 2. Handle Network Connection (Pairing mode)
// ============================================================

void esp_zb_app_signal_handler(esp_zb_app_signal_t *signal_struct) {
  uint32_t *p_sg_p = signal_struct->p_app_signal;
  esp_err_t err_status = signal_struct->esp_err_status;
  esp_zb_app_signal_type_t sig_type = *p_sg_p;

  switch (sig_type) {
  case ESP_ZB_ZDO_SIGNAL_SKIP_STARTUP:
    printf("Zigbee stack initialized. Starting BDB initialization...\n");
    esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_INITIALIZATION);
    break;

  case ESP_ZB_BDB_SIGNAL_DEVICE_FIRST_START:
  case ESP_ZB_BDB_SIGNAL_DEVICE_REBOOT:
    if (err_status == ESP_OK) {
      if (esp_zb_bdb_is_factory_new()) {
        // SCENARIO 1: Factory New. Start pairing mode!
        printf("Device started (factory new). Starting network steering "
               "(pairing mode)...\n");
        esp_zb_bdb_start_top_level_commissioning(
            ESP_ZB_BDB_MODE_NETWORK_STEERING);
      } else {
        // SCENARIO 2: Power Outage. Do nothing, just silently rejoin!
        printf("Device rebooted. Already on network. Silently rejoining...\n");
      }
    } else {
      printf("BDB initialization failed with status: %d. Retrying...\n",
             err_status);
      esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_INITIALIZATION);
    }
    break;

  case ESP_ZB_BDB_SIGNAL_STEERING:
    if (err_status == ESP_OK) {
      // SCENARIO 3: Successfully paired!
      printf("\nSUCCESS! Connected to Zigbee Network!\n");

      // Optional: Give a quick 1-second blink to confirm success
      led_control_t *led = find_led_by_endpoint(1);
      if (led)
        led_control_start_identify(led, 1);

    } else {
      // SCENARIO 4: Pairing failed (Timeout or no hub found).
      printf("\nPairing failed or timed out.\n");
      printf("Entering idle mode. Hold the physical button for 5 seconds to "
             "reset and try again.\n");

      // --- THE NEW VISUAL FEEDBACK ---
      led_control_t *led = find_led_by_endpoint(1);
      if (led) {
        // Re-use your identify function to blink the LED for 5 seconds,
        // warning the user that it gave up, and then it will stop
        // automatically.
        led_control_start_identify(led, 5);
      }
    }
    break;

  default:
    printf("ZDO signal received: 0x%x, status: %d\n", sig_type, err_status);
    break;
  }
}

// ============================================================
// 3. Setup devices and clusters dynamically
// ============================================================

static void add_device_identification(esp_zb_cluster_list_t *clusters) {
  esp_zb_attribute_list_t *basic_attr_list = esp_zb_cluster_list_get_cluster(
      clusters, ESP_ZB_ZCL_CLUSTER_ID_BASIC, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
  if (basic_attr_list) {
    esp_zb_basic_cluster_add_attr(basic_attr_list,
                                  ESP_ZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID,
                                  "\x0c"
                                  "Ashraf Atshy");
    esp_zb_basic_cluster_add_attr(basic_attr_list,
                                  ESP_ZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID,
                                  "\x11"
                                  "Zigbee One LED");
  }
}

// Helper: create and add one On/Off Light endpoint
static void register_led_endpoint(esp_zb_ep_list_t *ep_list, int ep_num,
                                  bool is_primary) {
  esp_zb_on_off_light_cfg_t light_cfg = ESP_ZB_DEFAULT_ON_OFF_LIGHT_CONFIG();
  esp_zb_cluster_list_t *clusters =
      esp_zb_on_off_light_clusters_create(&light_cfg);

  if (is_primary) {
    add_device_identification(clusters);
  }

  esp_zb_endpoint_config_t ep_config = {
      .endpoint = ep_num,
      .app_profile_id = ESP_ZB_AF_HA_PROFILE_ID,
      .app_device_id = ESP_ZB_HA_ON_OFF_LIGHT_DEVICE_ID,
      .app_device_version = 0,
  };

  esp_zb_ep_list_add_ep(ep_list, clusters, ep_config);
  printf("Registered LED on endpoint %d\n", ep_num);
}

void zigbee_init_and_start(led_control_t *leds[], int num_leds) {
  // Store device arrays for use in callbacks
  s_num_leds = num_leds;
  for (int i = 0; i < num_leds && i < ZIGBEE_MAX_LEDS; i++) {
    s_leds[i] = leds[i];
  }

  // Configure platform (radio and host)
  esp_zb_platform_config_t config = {
      .radio_config = {.radio_mode = ZB_RADIO_MODE_NATIVE},
      .host_config = {.host_connection_mode = ZB_HOST_CONNECTION_MODE_NONE},
  };
  ESP_ERROR_CHECK(esp_zb_platform_config(&config));

  esp_zb_cfg_t zb_nwk_cfg = {
      .esp_zb_role = ESP_ZB_DEVICE_TYPE_ED,
      .install_code_policy = false,
      .nwk_cfg =
          {
              .zed_cfg =
                  {
                      .ed_timeout = ESP_ZB_ED_AGING_TIMEOUT_64MIN,
                      .keep_alive = 3000,
                  },
          },
  };
  esp_zb_init(&zb_nwk_cfg);

  // Create Endpoint List
  esp_zb_ep_list_t *ep_list = esp_zb_ep_list_create();

  bool primary_assigned = false;

  // Register all LEDs (endpoints 1 .. num_leds)
  for (int i = 0; i < num_leds; i++) {
    register_led_endpoint(ep_list, led_endpoint(i), !primary_assigned);
    primary_assigned = true;
  }

  // Register the full device
  esp_zb_device_register(ep_list);

  // Register our function to intercept commands
  esp_zb_core_action_handler_register(zb_action_handler);

  // Start the Zigbee Stack
  esp_zb_set_primary_network_channel_set(ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK);
  esp_zb_start(false);
  s_zigbee_started = true;
}

// ============================================================
// 4. Reporting functions (now endpoint-aware)
// ============================================================

static void force_ota_report(uint8_t endpoint, uint16_t cluster_id,
                             uint16_t attr_id) {
  esp_zb_zcl_report_attr_cmd_t cmd_req;
  memset(&cmd_req, 0, sizeof(cmd_req));
  cmd_req.zcl_basic_cmd.src_endpoint = endpoint;
  cmd_req.zcl_basic_cmd.dst_endpoint = 1; // Coordinator is endpoint 1
  cmd_req.zcl_basic_cmd.dst_addr_u.addr_short =
      0x0000; // Coordinator short address
  cmd_req.address_mode = ESP_ZB_APS_ADDR_MODE_16_ENDP_PRESENT;
  cmd_req.clusterID = cluster_id;
  cmd_req.attributeID = attr_id;
  cmd_req.direction = ESP_ZB_ZCL_CMD_DIRECTION_TO_CLI;

  esp_zb_lock_acquire(portMAX_DELAY);
  esp_err_t err = esp_zb_zcl_report_attr_cmd_req(&cmd_req);
  esp_zb_lock_release();

  if (err != ESP_OK) {
    printf("ERROR forcing OTA report for Cluster 0x%04x Attr 0x%04x: %d\n",
           cluster_id, attr_id, err);
  } else {
    printf("Forced OTA Report for Cluster 0x%04x Attr 0x%04x\n", cluster_id,
           attr_id);
  }
}

void zigbee_report_onoff_state(uint8_t endpoint, bool state) {
  if (!s_zigbee_started) {
    printf("WARNING: zigbee_report_onoff_state called before Zigbee stack "
           "started, skipping.\n");
    return;
  }

  esp_zb_lock_acquire(portMAX_DELAY);
  esp_zb_zcl_set_attribute_val(endpoint, ESP_ZB_ZCL_CLUSTER_ID_ON_OFF,
                               ESP_ZB_ZCL_CLUSTER_SERVER_ROLE,
                               ESP_ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID, &state, false);
  esp_zb_lock_release();

  force_ota_report(endpoint, ESP_ZB_ZCL_CLUSTER_ID_ON_OFF,
                   ESP_ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID);
}