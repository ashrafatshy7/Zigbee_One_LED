#include "unity.h"
#include "led_control.h"
#include "driver/gpio.h"
#include <string.h>

// Track state for our mocks
static gpio_num_t last_reset_pin = -1;
static int reset_pin_call_count = 0;

static gpio_num_t last_dir_pin = -1;
static gpio_mode_t last_dir_mode = -1;
static int set_direction_call_count = 0;

static gpio_num_t last_level_pin = -1;
static uint32_t last_level = 0;
static int set_level_call_count = 0;

// Persistent dev structs for background tasks (to avoid stack corruption)
static led_control_t async_dev;

static esp_err_t mock_reset_pin(gpio_num_t pin) {
    last_reset_pin = pin;
    reset_pin_call_count++;
    return 0;
}

static esp_err_t mock_set_direction(gpio_num_t pin, gpio_mode_t mode) {
    last_dir_pin = pin;
    last_dir_mode = mode;
    set_direction_call_count++;
    return 0;
}

static esp_err_t mock_set_level(gpio_num_t pin, uint32_t level) {
    last_level_pin = pin;
    last_level = level;
    set_level_call_count++;
    return 0;
}

// Unique setup name to avoid linker clashes
void led_control_setup(void) {
    last_reset_pin = -1;
    reset_pin_call_count = 0;
    
    last_dir_pin = -1;
    last_dir_mode = -1;
    set_direction_call_count = 0;
    
    last_level_pin = -1;
    last_level = 0;
    set_level_call_count = 0;
    
    // Clear the async dev struct
    memset(&async_dev, 0, sizeof(led_control_t));
    async_dev.button_gpio = -1;
    
    // Wire up the mocks
    gpio_reset_pin_mock = mock_reset_pin;
    gpio_set_direction_mock = mock_set_direction;
    gpio_set_level_mock = mock_set_level;
}

/* ==========================
   Initialization Tests
   ========================== */

TEST_CASE("LED: Init - Happy path with valid GPIO", "[led_control]") {
    led_control_setup();
    led_control_t dev = { .gpio = 2, .button_gpio = -1 };    
    led_control_init(&dev);
    
    TEST_ASSERT_EQUAL(2, last_reset_pin);
    TEST_ASSERT_EQUAL(1, reset_pin_call_count);
    TEST_ASSERT_EQUAL(2, last_dir_pin);
    TEST_ASSERT_EQUAL(GPIO_MODE_OUTPUT, last_dir_mode);
    TEST_ASSERT_EQUAL(1, set_direction_call_count);
}

TEST_CASE("LED: Init - Boundary condition - No Connection GPIO (-1)", "[led_control]") {
    led_control_setup();
    led_control_t dev = { .gpio = GPIO_NUM_NC, .button_gpio = -1 };
    
    led_control_init(&dev);
    
    TEST_ASSERT_EQUAL(GPIO_NUM_NC, last_reset_pin);
    TEST_ASSERT_EQUAL(GPIO_NUM_NC, last_dir_pin);
}

TEST_CASE("LED: Init - Double initialization", "[led_control]") {
    led_control_setup();
    led_control_t dev = { .gpio = 4 };
    led_control_init(&dev);
    led_control_init(&dev);
    
    TEST_ASSERT_EQUAL(2, reset_pin_call_count);
    TEST_ASSERT_EQUAL(2, set_direction_call_count);
}

/* ==========================
   State Management Tests
   ========================== */

TEST_CASE("LED: Toggle - Switches state and updates GPIO level", "[led_control]") {
    led_control_setup();
    led_control_t dev = { .gpio = 5, .state = false };
    
    bool result = led_control_toggle_main(&dev);
    TEST_ASSERT_TRUE(result);
    TEST_ASSERT_EQUAL(5, last_level_pin);
    TEST_ASSERT_EQUAL(1, last_level);
}

TEST_CASE("LED: SetState - Explicitly sets ON and OFF", "[led_control]") {
    led_control_setup();
    led_control_t dev = { .gpio = 12, .state = false };
    
    led_control_set_main_state(&dev, true);
    TEST_ASSERT_TRUE(dev.state);
    TEST_ASSERT_EQUAL(1, last_level);
}

TEST_CASE("LED: GetState - Returns accurate internal state", "[led_control]") {
    led_control_setup();
    led_control_t dev = { .state = true };
    TEST_ASSERT_TRUE(led_control_get_main_state(&dev));
}

/* ==========================
   Identify (Asynchronous) Tests
   ========================== */

TEST_CASE("LED: Identify - Starts task and cleans up", "[led_control]") {
    led_control_setup();
    async_dev.gpio = 14;
    async_dev.state = false;
    
    led_control_start_identify(&async_dev, 1);
    TEST_ASSERT_NOT_NULL(async_dev.identify_task_handle);
    
    vTaskDelay(pdMS_TO_TICKS(1200));
    TEST_ASSERT_NULL(async_dev.identify_task_handle);
}

TEST_CASE("LED: Identify - Restores original state when done", "[led_control]") {
    led_control_setup();
    async_dev.gpio = 14;
    async_dev.state = true; // Start ON
    
    led_control_start_identify(&async_dev, 1);
    vTaskDelay(pdMS_TO_TICKS(1200));
    
    TEST_ASSERT_TRUE(async_dev.state);
    TEST_ASSERT_EQUAL(1, last_level);
}

TEST_CASE("LED: Identify - Rejects new task if one is running", "[led_control]") {
    led_control_setup();
    async_dev.gpio = 14;
    led_control_start_identify(&async_dev, 5); 
    
    TaskHandle_t original_handle = async_dev.identify_task_handle;
    TEST_ASSERT_NOT_NULL(original_handle);
    
    led_control_start_identify(&async_dev, 2);
    TEST_ASSERT_EQUAL_PTR(original_handle, async_dev.identify_task_handle);
}

TEST_CASE("LED: Identify - Duration 0 seconds", "[led_control]") {
    led_control_setup();
    async_dev.gpio = 14;
    async_dev.identify_task_handle = NULL;
    
    led_control_start_identify(&async_dev, 0);
    TEST_ASSERT_NULL(async_dev.identify_task_handle);
}

/* ==========================
   Negative / Malformed Input Tests
   ========================== */

TEST_CASE("LED: Negative - Init with NULL pointer", "[led_control]") {
    led_control_setup();
    led_control_init(NULL); 
}

TEST_CASE("LED: Negative - Toggle with NULL pointer", "[led_control]") {
    led_control_setup();
    bool result = led_control_toggle_main(NULL);
    TEST_ASSERT_FALSE(result);
}

TEST_CASE("LED: Negative - Identify with NULL pointer", "[led_control]") {
    led_control_setup();
    led_control_start_identify(NULL, 5);
}

TEST_CASE("LED: Negative - SetState with NULL pointer", "[led_control]") {
    led_control_setup();
    led_control_set_main_state(NULL, true);
    led_control_set_main_state(NULL, false);
    // Should not crash — just a no-op
    TEST_ASSERT_EQUAL(0, set_level_call_count);
}

TEST_CASE("LED: Negative - GetState with NULL pointer", "[led_control]") {
    led_control_setup();
    bool result = led_control_get_main_state(NULL);
    TEST_ASSERT_FALSE(result);
}

/* ==========================
   Edge Cases & Boundary Tests
   ========================== */

TEST_CASE("LED: Edge - Toggle round-trip OFF->ON->OFF", "[led_control]") {
    led_control_setup();
    led_control_t dev = { .gpio = 5, .state = false };

    bool r1 = led_control_toggle_main(&dev);
    TEST_ASSERT_TRUE(r1);
    TEST_ASSERT_TRUE(dev.state);
    TEST_ASSERT_EQUAL(1, last_level);

    bool r2 = led_control_toggle_main(&dev);
    TEST_ASSERT_FALSE(r2);
    TEST_ASSERT_FALSE(dev.state);
    TEST_ASSERT_EQUAL(0, last_level);
    TEST_ASSERT_EQUAL(2, set_level_call_count);
}

TEST_CASE("LED: Edge - Toggle 100 times returns correct final state", "[led_control]") {
    led_control_setup();
    led_control_t dev = { .gpio = 5, .state = false };

    for (int i = 0; i < 100; i++) {
        led_control_toggle_main(&dev);
    }
    /* 100 toggles (even) = back to original */
    TEST_ASSERT_FALSE(dev.state);
    TEST_ASSERT_EQUAL(100, set_level_call_count);

    led_control_toggle_main(&dev);
    /* 101st toggle = ON */
    TEST_ASSERT_TRUE(dev.state);
}

TEST_CASE("LED: Edge - SetState idempotent ON->ON->ON", "[led_control]") {
    led_control_setup();
    led_control_t dev = { .gpio = 7, .state = false };

    led_control_set_main_state(&dev, true);
    led_control_set_main_state(&dev, true);
    led_control_set_main_state(&dev, true);

    TEST_ASSERT_TRUE(dev.state);
    /* GPIO set_level called each time (no internal optimization) */
    TEST_ASSERT_EQUAL(3, set_level_call_count);
    TEST_ASSERT_EQUAL(1, last_level);
}

TEST_CASE("LED: Edge - SetState idempotent OFF->OFF->OFF", "[led_control]") {
    led_control_setup();
    led_control_t dev = { .gpio = 7, .state = true };

    led_control_set_main_state(&dev, false);
    led_control_set_main_state(&dev, false);
    led_control_set_main_state(&dev, false);

    TEST_ASSERT_FALSE(dev.state);
    TEST_ASSERT_EQUAL(3, set_level_call_count);
    TEST_ASSERT_EQUAL(0, last_level);
}

TEST_CASE("LED: Edge - SetState verifies correct GPIO pin", "[led_control]") {
    led_control_setup();
    led_control_t dev = { .gpio = 3, .state = false };

    led_control_set_main_state(&dev, true);
    TEST_ASSERT_EQUAL(3, last_level_pin);

    led_control_t dev2 = { .gpio = 5, .state = false };
    led_control_set_main_state(&dev2, true);
    TEST_ASSERT_EQUAL(5, last_level_pin);
}

TEST_CASE("LED: Edge - Toggle verifies correct GPIO pin", "[led_control]") {
    led_control_setup();
    led_control_t dev = { .gpio = 4, .state = false };

    led_control_toggle_main(&dev);
    TEST_ASSERT_EQUAL(4, last_level_pin);
}

TEST_CASE("LED: Boundary - Init with GPIO 0", "[led_control]") {
    led_control_setup();
    led_control_t dev = { .gpio = 0, .button_gpio = -1 };

    led_control_init(&dev);
    TEST_ASSERT_EQUAL(0, last_reset_pin);
    TEST_ASSERT_EQUAL(0, last_dir_pin);
    TEST_ASSERT_EQUAL(GPIO_MODE_OUTPUT, last_dir_mode);
}

TEST_CASE("LED: Boundary - Zero-initialized struct", "[led_control]") {
    led_control_setup();
    led_control_t dev;
    memset(&dev, 0, sizeof(dev));
    /* gpio=0, state=false, everything zero */

    led_control_init(&dev);
    TEST_ASSERT_EQUAL(0, last_reset_pin);
    TEST_ASSERT_FALSE(dev.state);
    TEST_ASSERT_FALSE(led_control_get_main_state(&dev));
}

TEST_CASE("LED: Edge - GetState without init just reads struct", "[led_control]") {
    led_control_setup();
    led_control_t dev = { .gpio = 5, .state = true };
    /* No init called! */
    TEST_ASSERT_TRUE(led_control_get_main_state(&dev));

    dev.state = false;
    TEST_ASSERT_FALSE(led_control_get_main_state(&dev));
}

TEST_CASE("LED: Edge - Toggle without init still works", "[led_control]") {
    led_control_setup();
    led_control_t dev = { .gpio = 5, .state = false };
    /* No init called! */
    bool result = led_control_toggle_main(&dev);
    TEST_ASSERT_TRUE(result);
    TEST_ASSERT_TRUE(dev.state);
    TEST_ASSERT_EQUAL(1, set_level_call_count);
}

TEST_CASE("LED: Edge - SetState without init still calls GPIO", "[led_control]") {
    led_control_setup();
    led_control_t dev = { .gpio = 5, .state = false };
    /* No init called! */
    led_control_set_main_state(&dev, true);
    TEST_ASSERT_TRUE(dev.state);
    TEST_ASSERT_EQUAL(1, set_level_call_count);
}

TEST_CASE("LED: Edge - Identify with UINT16_MAX just starts task", "[led_control]") {
    led_control_setup();
    async_dev.gpio = 14;
    async_dev.state = false;
    async_dev.identify_task_handle = NULL;

    /* UINT16_MAX seconds identify — verify it starts, don't wait */
    led_control_start_identify(&async_dev, UINT16_MAX);
    TEST_ASSERT_NOT_NULL(async_dev.identify_task_handle);
    /* Don't wait for completion (would take ~18 hours) */
}

TEST_CASE("LED: Edge - Sequential identifies (one finishes, start another)", "[led_control]") {
    led_control_setup();
    async_dev.gpio = 14;
    async_dev.state = false;
    async_dev.identify_task_handle = NULL;

    /* First identify */
    led_control_start_identify(&async_dev, 1);
    TEST_ASSERT_NOT_NULL(async_dev.identify_task_handle);

    /* Wait for it to finish */
    vTaskDelay(pdMS_TO_TICKS(1200));
    TEST_ASSERT_NULL(async_dev.identify_task_handle);

    /* Second identify — should succeed since first finished */
    led_control_start_identify(&async_dev, 1);
    TEST_ASSERT_NOT_NULL(async_dev.identify_task_handle);

    vTaskDelay(pdMS_TO_TICKS(1200));
    TEST_ASSERT_NULL(async_dev.identify_task_handle);
}

TEST_CASE("LED: Edge - Identify preserves ON state after blink", "[led_control]") {
    led_control_setup();
    async_dev.gpio = 14;
    async_dev.state = true; /* ON before identify */
    async_dev.identify_task_handle = NULL;

    led_control_start_identify(&async_dev, 1);
    vTaskDelay(pdMS_TO_TICKS(1200));

    /* State should still be true after identify finishes */
    TEST_ASSERT_TRUE(async_dev.state);
    /* Last GPIO level should restore to original (ON=1) */
    TEST_ASSERT_EQUAL(1, last_level);
}

TEST_CASE("LED: Edge - Identify preserves OFF state after blink", "[led_control]") {
    led_control_setup();
    async_dev.gpio = 14;
    async_dev.state = false; /* OFF before identify */
    async_dev.identify_task_handle = NULL;

    led_control_start_identify(&async_dev, 1);
    vTaskDelay(pdMS_TO_TICKS(1200));

    TEST_ASSERT_FALSE(async_dev.state);
    /* Last GPIO level should restore to original (OFF=0) */
    TEST_ASSERT_EQUAL(0, last_level);
}

TEST_CASE("LED: Edge - State change during identify does not crash", "[led_control]") {
    led_control_setup();
    async_dev.gpio = 14;
    async_dev.state = false;
    async_dev.identify_task_handle = NULL;

    led_control_start_identify(&async_dev, 2);
    TEST_ASSERT_NOT_NULL(async_dev.identify_task_handle);

    /* Change state while identify is running */
    vTaskDelay(pdMS_TO_TICKS(200));
    led_control_set_main_state(&async_dev, true);
    TEST_ASSERT_TRUE(async_dev.state);

    /* Wait for identify to complete — should not crash */
    vTaskDelay(pdMS_TO_TICKS(2500));
    TEST_ASSERT_NULL(async_dev.identify_task_handle);
}

TEST_CASE("LED: Edge - Multiple devices independently toggle", "[led_control]") {
    led_control_setup();
    led_control_t dev_a = { .gpio = 1, .state = false };
    led_control_t dev_b = { .gpio = 2, .state = true };

    led_control_toggle_main(&dev_a);
    TEST_ASSERT_TRUE(dev_a.state);
    TEST_ASSERT_TRUE(dev_b.state); /* unchanged */
    TEST_ASSERT_EQUAL(1, last_level_pin);

    led_control_toggle_main(&dev_b);
    TEST_ASSERT_TRUE(dev_a.state);  /* unchanged */
    TEST_ASSERT_FALSE(dev_b.state); /* toggled */
    TEST_ASSERT_EQUAL(2, last_level_pin);
}
