#include <stdint.h>
#include <stdbool.h>
#include "unity.h"

// Mocking dependencies of Zigbee_One_LED.c via dummy headers in mocks/include
#include "esp_err.h"
#include "driver/gpio.h"
#include "nvs_flash.h"
#include "zigbee_setup.h"
#include "esp_zigbee_core.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// Provide implementations for symbols used in Zigbee_One_LED.c 
// but defined in external components/SDK
esp_err_t nvs_flash_init(void) { return 0; }
esp_err_t nvs_flash_erase(void) { return 0; }
void zigbee_report_onoff_state(uint8_t endpoint, bool state) { (void)endpoint; (void)state; }
void zigbee_init_and_start(led_control_t *leds[], int num_leds) { (void)leds; (void)num_leds; }
void esp_zb_stack_main_loop(void) {}
void esp_zb_platform_config(void *cfg) { (void)cfg; }
void esp_zb_init(void *cfg) { (void)cfg; }
void *esp_zb_ep_list_create(void) { return (void*)1; }
void esp_zb_device_register(void *ep_list) { (void)ep_list; }
void esp_zb_core_action_handler_register(void *handler) { (void)handler; }
void esp_zb_set_primary_network_channel_set(uint32_t mask) { (void)mask; }
void esp_zb_start(bool force) { (void)force; }

// xTaskGetTickCount and xTaskCreate are provided by the linux freertos port.

// Now include the logic we want to test
#define UNIT_TEST_MODE
#include "../../../../../main/Zigbee_One_LED.c"

// GPIO mock state
static int mock_gpio_level = 1;
static int mock_get_level_call_count = 0;

static int mock_get_level(gpio_num_t pin) {
    mock_get_level_call_count++;
    return mock_gpio_level;
}

// Unique setup name to avoid linker clashes
void main_logic_setup(void) {
    mock_gpio_level = 1;
    mock_get_level_call_count = 0;
    gpio_get_level_mock = mock_get_level;
    
    // Reset call counters for other gpio mocks
    gpio_reset_pin_mock = NULL;
    gpio_set_direction_mock = NULL;
    gpio_set_pull_mode_mock = NULL;
}

/* ==========================
   check_button() Tests
   ========================== */

TEST_CASE("Main: check_button - Edge case - Negative GPIO pin", "[main]") {
    main_logic_setup();
    int last_state = 1;
    // Should return false immediately for invalid pins
    TEST_ASSERT_FALSE(check_button(-1, &last_state));
    TEST_ASSERT_EQUAL(0, mock_get_level_call_count);
}

TEST_CASE("Main: check_button - Detects falling edge (Press)", "[main]") {
    main_logic_setup();
    int last_state = 1;
    
    // 1. Initial state HIGH, stays HIGH -> No press
    mock_gpio_level = 1;
    TEST_ASSERT_FALSE(check_button(18, &last_state));
    TEST_ASSERT_EQUAL(1, last_state);
    
    // 2. State goes LOW -> Press detected
    mock_gpio_level = 0;
    TEST_ASSERT_TRUE(check_button(18, &last_state));
    TEST_ASSERT_EQUAL(0, last_state);
    
    // 3. Stays LOW -> No new press
    mock_gpio_level = 0;
    TEST_ASSERT_FALSE(check_button(18, &last_state));
    TEST_ASSERT_EQUAL(0, last_state);
    
    // 4. Returns HIGH -> No press
    mock_gpio_level = 1;
    TEST_ASSERT_FALSE(check_button(18, &last_state));
    TEST_ASSERT_EQUAL(1, last_state);
}

TEST_CASE("Main: check_button - Initialized to LOW (Edge Case)", "[main]") {
    main_logic_setup();
    // If the button started at 0 (pressed) but last_state was 0, it shouldn't trigger till it goes 1 then 0.
    int last_state = 0;
    mock_gpio_level = 0;
    TEST_ASSERT_FALSE(check_button(18, &last_state));
    
    mock_gpio_level = 1;
    TEST_ASSERT_FALSE(check_button(18, &last_state));
    
    mock_gpio_level = 0;
    TEST_ASSERT_TRUE(check_button(18, &last_state));
}

/* ==========================
   init_button_pin() Tests
   ========================== */

static int last_reset = -1;
static int last_dir = -1;
static int last_pull = -1;

static esp_err_t mock_reset(gpio_num_t pin) { last_reset = pin; return 0; }
static esp_err_t mock_dir(gpio_num_t pin, gpio_mode_t mode) { last_dir = pin; return 0; }
static esp_err_t mock_pull(gpio_num_t pin, gpio_pull_mode_t pull) { last_pull = (int)pull; return 0; }

TEST_CASE("Main: init_button_pin - Correct configuration", "[main]") {
    main_logic_setup();
    gpio_reset_pin_mock = mock_reset;
    gpio_set_direction_mock = mock_dir;
    gpio_set_pull_mode_mock = mock_pull;
    
    init_button_pin(18);
    TEST_ASSERT_EQUAL(18, last_reset);
    TEST_ASSERT_EQUAL(18, last_dir);
    TEST_ASSERT_EQUAL(GPIO_PULLUP_ONLY, last_pull);
}

TEST_CASE("Main: init_button_pin - Handles invalid pins (-1) by skipping", "[main]") {
    main_logic_setup();
    last_reset = -2;
    init_button_pin(-1);
    TEST_ASSERT_EQUAL(-2, last_reset); // No change
}

/* ==========================
   Edge Cases & Boundary Tests
   ========================== */

TEST_CASE("Main: check_button - Bounce simulation (rapid HIGH-LOW-HIGH)", "[main]") {
    main_logic_setup();
    int last_state = 1;

    /* Simulate contact bounce: H→L→H→L */
    mock_gpio_level = 0; /* First LOW */
    TEST_ASSERT_TRUE(check_button(18, &last_state)); /* Falling edge detected */
    TEST_ASSERT_EQUAL(0, last_state);

    mock_gpio_level = 1; /* Bounce back HIGH */
    TEST_ASSERT_FALSE(check_button(18, &last_state)); /* Not a press */
    TEST_ASSERT_EQUAL(1, last_state);

    mock_gpio_level = 0; /* Second stable LOW */
    TEST_ASSERT_TRUE(check_button(18, &last_state)); /* Another falling edge */
    TEST_ASSERT_EQUAL(0, last_state);
}

TEST_CASE("Main: check_button - Stays HIGH for many reads (no press)", "[main]") {
    main_logic_setup();
    int last_state = 1;

    for (int i = 0; i < 100; i++) {
        mock_gpio_level = 1;
        TEST_ASSERT_FALSE(check_button(18, &last_state));
    }
    TEST_ASSERT_EQUAL(100, mock_get_level_call_count);
    TEST_ASSERT_EQUAL(1, last_state);
}

TEST_CASE("Main: check_button - Stays LOW for many reads (one press)", "[main]") {
    main_logic_setup();
    int last_state = 1;

    /* First LOW → press detected */
    mock_gpio_level = 0;
    TEST_ASSERT_TRUE(check_button(18, &last_state));

    /* Subsequent LOWs → no new press */
    for (int i = 0; i < 50; i++) {
        TEST_ASSERT_FALSE(check_button(18, &last_state));
    }
    TEST_ASSERT_EQUAL(0, last_state);
}

TEST_CASE("Main: check_button - GPIO 0 boundary (valid pin)", "[main]") {
    main_logic_setup();
    int last_state = 1;
    mock_gpio_level = 0;

    bool result = check_button(0, &last_state);
    TEST_ASSERT_TRUE(result); /* Valid GPIO 0, falling edge */
    TEST_ASSERT_EQUAL(1, mock_get_level_call_count);
}

TEST_CASE("Main: check_button - Large positive GPIO pin", "[main]") {
    main_logic_setup();
    int last_state = 1;
    mock_gpio_level = 0;

    /* GPIO 48 — valid on ESP32-C6 but unusual, should still work */
    bool result = check_button(48, &last_state);
    TEST_ASSERT_TRUE(result);
    TEST_ASSERT_EQUAL(0, last_state);
}

TEST_CASE("Main: check_button - Rising edge does NOT trigger press", "[main]") {
    main_logic_setup();
    int last_state = 0; /* Previously LOW (pressed) */

    /* Go from LOW to HIGH → rising edge = release, not press */
    mock_gpio_level = 1;
    TEST_ASSERT_FALSE(check_button(18, &last_state));
    TEST_ASSERT_EQUAL(1, last_state);
}

TEST_CASE("Main: check_button - Multiple press-release cycles", "[main]") {
    main_logic_setup();
    int last_state = 1;

    for (int cycle = 0; cycle < 10; cycle++) {
        /* Press (H→L) */
        mock_gpio_level = 0;
        TEST_ASSERT_TRUE(check_button(18, &last_state));
        TEST_ASSERT_EQUAL(0, last_state);

        /* Release (L→H) */
        mock_gpio_level = 1;
        TEST_ASSERT_FALSE(check_button(18, &last_state));
        TEST_ASSERT_EQUAL(1, last_state);
    }
    /* 10 presses, 10 releases = 20 gpio reads */
    TEST_ASSERT_EQUAL(20, mock_get_level_call_count);
}

TEST_CASE("Main: check_button - last_state initialized to 0 needs full cycle", "[main]") {
    main_logic_setup();
    int last_state = 0; /* Starts as if button was pressed */

    /* LOW while last_state is 0 → no press (no edge) */
    mock_gpio_level = 0;
    TEST_ASSERT_FALSE(check_button(18, &last_state));

    /* Must go HIGH first */
    mock_gpio_level = 1;
    TEST_ASSERT_FALSE(check_button(18, &last_state));

    /* Then back LOW → falling edge detected */
    mock_gpio_level = 0;
    TEST_ASSERT_TRUE(check_button(18, &last_state));
}

TEST_CASE("Main: check_button - last_state garbage value treated strictly", "[main]") {
    main_logic_setup();
    int last_state = 99; /* Non-standard value */

    /* GPIO returns 0 → current==0 but last_state==99, and the function
       checks (last_state == 1 && current == 0), so 99 != 1 → NOT pressed.
       This is an important edge case: only exact value 1 counts as HIGH. */
    mock_gpio_level = 0;
    bool result = check_button(18, &last_state);
    TEST_ASSERT_FALSE(result); /* 99 != 1, so no falling edge detected */
    TEST_ASSERT_EQUAL(0, last_state); /* But last_state IS updated */
}

TEST_CASE("Main: init_button_pin - GPIO 0 is valid", "[main]") {
    main_logic_setup();
    gpio_reset_pin_mock = mock_reset;
    gpio_set_direction_mock = mock_dir;
    gpio_set_pull_mode_mock = mock_pull;
    last_reset = -2;

    init_button_pin(0);
    TEST_ASSERT_EQUAL(0, last_reset);
    TEST_ASSERT_EQUAL(0, last_dir);
}

TEST_CASE("Main: init_button_pin - Large pin number is processed", "[main]") {
    main_logic_setup();
    gpio_reset_pin_mock = mock_reset;
    gpio_set_direction_mock = mock_dir;
    gpio_set_pull_mode_mock = mock_pull;
    last_reset = -2;

    init_button_pin(48);
    TEST_ASSERT_EQUAL(48, last_reset);
    TEST_ASSERT_EQUAL(48, last_dir);
    TEST_ASSERT_EQUAL(GPIO_PULLUP_ONLY, last_pull);
}

TEST_CASE("Main: init_button_pin - Multiple calls for different pins", "[main]") {
    main_logic_setup();
    gpio_reset_pin_mock = mock_reset;
    gpio_set_direction_mock = mock_dir;
    gpio_set_pull_mode_mock = mock_pull;

    init_button_pin(5);
    TEST_ASSERT_EQUAL(5, last_reset);

    init_button_pin(18);
    TEST_ASSERT_EQUAL(18, last_reset);
    TEST_ASSERT_EQUAL(18, last_dir);
}
