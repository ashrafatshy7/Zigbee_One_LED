#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_control.h"
#include "nvs_flash.h"
#include "unity.h"
#include "zigbee_setup.h"
#include <string.h>

// ============================================================
// Integration Tests for Zigbee_One_LED
// ============================================================

// ---- CATEGORY 1: Pre-initialization Safety ----

/*
   Calling zigbee_report_onoff_state before zigbee_init_and_start
   must NOT crash. The guard should catch this.
*/
void test_report_before_init(void) {
  printf("Integration: Testing report before init...\n");
  zigbee_report_onoff_state(1, true);
  zigbee_report_onoff_state(1, false);
  TEST_ASSERT_TRUE_MESSAGE(true, "Should not crash when reporting before init");
}

/*
   Calling report with endpoint 0 before init — endpoint 0 is the ZDO
   endpoint and should never be used for application data.
*/
void test_report_endpoint_zero_before_init(void) {
  printf("Integration: Testing report on endpoint 0 before init...\n");
  zigbee_report_onoff_state(0, true);
  TEST_ASSERT_TRUE_MESSAGE(true,
                           "Endpoint 0 report before init must not crash");
}

/*
   Calling report with max endpoint 255 before init.
*/
void test_report_endpoint_max_before_init(void) {
  printf("Integration: Testing report on endpoint 255 before init...\n");
  zigbee_report_onoff_state(255, false);
  TEST_ASSERT_TRUE_MESSAGE(true,
                           "Endpoint 255 report before init must not crash");
}

// ---- CATEGORY 2: led_control NULL safety ----

/*
   All led_control functions should handle NULL gracefully.
*/
void test_led_control_null_safety(void) {
  printf("Integration: Testing LED control NULL safety...\n");

  // None of these should crash
  led_control_init(NULL);
  led_control_set_main_state(NULL, true);
  bool state = led_control_get_main_state(NULL);
  TEST_ASSERT_FALSE_MESSAGE(state, "get_main_state(NULL) should return false");

  bool toggled = led_control_toggle_main(NULL);
  TEST_ASSERT_FALSE_MESSAGE(toggled, "toggle_main(NULL) should return false");

  led_control_start_identify(NULL, 5);
  TEST_ASSERT_TRUE_MESSAGE(true, "All NULL calls survived without crash");
}

// ---- CATEGORY 3: LED state correctness ----

/*
   Verify basic init, set, get, toggle sequence.
*/
void test_led_control_basic(void) {
  printf("Integration: Testing LED control basic...\n");
  led_control_t led = {.gpio = 9, .state = false};
  led_control_init(&led);

  // Initial state should be false
  TEST_ASSERT_FALSE(led.state);
  TEST_ASSERT_FALSE(led_control_get_main_state(&led));

  // Set ON
  led_control_set_main_state(&led, true);
  TEST_ASSERT_TRUE(led.state);
  TEST_ASSERT_TRUE(led_control_get_main_state(&led));

  // Set OFF
  led_control_set_main_state(&led, false);
  TEST_ASSERT_FALSE(led.state);
}

/*
   Toggle should flip the state each time.
*/
void test_led_control_toggle(void) {
  printf("Integration: Testing LED control toggle...\n");
  led_control_t led = {.gpio = 9, .state = false};
  led_control_init(&led);

  TEST_ASSERT_FALSE(led.state);

  bool result = led_control_toggle_main(&led);
  TEST_ASSERT_TRUE(result);
  TEST_ASSERT_TRUE(led.state);

  result = led_control_toggle_main(&led);
  TEST_ASSERT_FALSE(result);
  TEST_ASSERT_FALSE(led.state);
}

/*
   Setting the same state repeatedly should be idempotent.
*/
void test_led_set_idempotent(void) {
  printf("Integration: Testing LED set idempotent...\n");
  led_control_t led = {.gpio = 9, .state = false};
  led_control_init(&led);

  for (int i = 0; i < 100; i++) {
    led_control_set_main_state(&led, true);
  }
  TEST_ASSERT_TRUE(led.state);

  for (int i = 0; i < 100; i++) {
    led_control_set_main_state(&led, false);
  }
  TEST_ASSERT_FALSE(led.state);
}

/*
   Rapid toggle stress test — toggle 200 times, final state
   should be same as initial (even count).
*/
void test_led_rapid_toggle(void) {
  printf("Integration: Testing LED rapid toggle...\n");
  led_control_t led = {.gpio = 9, .state = false};
  led_control_init(&led);

  for (int i = 0; i < 200; i++) {
    led_control_toggle_main(&led);
  }
  // 200 toggles = even number, should be back to original
  TEST_ASSERT_FALSE(led.state);

  for (int i = 0; i < 201; i++) {
    led_control_toggle_main(&led);
  }
  // 201 toggles = odd number, should be flipped
  TEST_ASSERT_TRUE(led.state);
}

// ---- CATEGORY 4: Identify edge cases ----

/*
   Calling identify with seconds=0 should be a no-op (no task created).
*/
void test_identify_zero_seconds(void) {
  printf("Integration: Testing identify with 0 seconds...\n");
  led_control_t led = {.gpio = 9, .state = false, .identify_task_handle = NULL};
  led_control_init(&led);

  led_control_start_identify(&led, 0);
  TEST_ASSERT_NULL_MESSAGE(led.identify_task_handle,
                           "Zero-second identify should not create a task");
}

/*
   Calling identify while already identifying should be a no-op
   (should not create a second task).
*/
void test_identify_no_double_task(void) {
  printf("Integration: Testing identify no double task...\n");
  led_control_t led = {.gpio = 9, .state = false, .identify_task_handle = NULL};
  led_control_init(&led);

  led_control_start_identify(&led, 2);
  TaskHandle_t first_handle = led.identify_task_handle;
  TEST_ASSERT_NOT_NULL(first_handle);

  // Try to start again while running — should be ignored
  led_control_start_identify(&led, 5);
  TEST_ASSERT_EQUAL_PTR_MESSAGE(first_handle, led.identify_task_handle,
                                "Second identify call should not replace task");

  // Wait for first identify to complete
  vTaskDelay(pdMS_TO_TICKS(2500));
  TEST_ASSERT_NULL(led.identify_task_handle);
}

/*
   Stress: Rapid succession of identify calls (re-entrancy).
   Should not crash, leak memory, or create duplicate tasks.
*/
void test_stress_identify(void) {
  printf("Integration: Stressing Identify task (re-entrancy)...\n");
  led_control_t led = {.gpio = 9, .state = false, .identify_task_handle = NULL};
  led_control_init(&led);

  for (int i = 0; i < 50; i++) {
    led_control_start_identify(&led, 1);
    // No delay - rapid succession
  }

  // Wait for identify to complete
  vTaskDelay(pdMS_TO_TICKS(1500));
  TEST_ASSERT_NULL(led.identify_task_handle);
}

/*
   After identify completes, the LED state should return to the original
   state (whatever it was before identify started).
*/
void test_identify_restores_state(void) {
  printf("Integration: Testing identify restores original state...\n");
  led_control_t led = {.gpio = 9, .state = false, .identify_task_handle = NULL};
  led_control_init(&led);

  // Set LED ON, then identify
  led_control_set_main_state(&led, true);
  TEST_ASSERT_TRUE(led.state);

  led_control_start_identify(&led, 1);
  TEST_ASSERT_NOT_NULL(led.identify_task_handle);

  // Wait for identify to complete
  vTaskDelay(pdMS_TO_TICKS(1500));

  // State should be restored to ON
  TEST_ASSERT_NULL(led.identify_task_handle);
  // Note: identify_task restores gpio to original_state but doesn't
  // update dev->state, so we check the logical state is unchanged
  TEST_ASSERT_TRUE_MESSAGE(led.state,
                           "LED state should be unchanged after identify");
}

// ---- CATEGORY 5: Multiple LEDs ----

/*
   Test that multiple LED structs are independent.
*/
void test_multiple_leds_independent(void) {
  printf("Integration: Testing multiple LEDs are independent...\n");
  led_control_t led1 = {.gpio = 9, .state = false};
  led_control_t led2 = {.gpio = 10, .state = false};
  led_control_init(&led1);
  led_control_init(&led2);

  led_control_set_main_state(&led1, true);
  TEST_ASSERT_TRUE(led1.state);
  TEST_ASSERT_FALSE_MESSAGE(led2.state,
                            "LED2 should not change when LED1 is set");

  led_control_set_main_state(&led2, true);
  TEST_ASSERT_TRUE(led2.state);
  TEST_ASSERT_TRUE(led1.state);

  led_control_set_main_state(&led1, false);
  TEST_ASSERT_FALSE(led1.state);
  TEST_ASSERT_TRUE_MESSAGE(led2.state,
                           "LED2 should stay ON when LED1 is turned off");
}

// ---- CATEGORY 6: Memory / heap checks ----

/*
   Verify no heap leak from repeated identify cycles.
*/
void test_identify_no_heap_leak(void) {
  printf("Integration: Testing identify heap stability...\n");
  led_control_t led = {.gpio = 9, .state = false, .identify_task_handle = NULL};
  led_control_init(&led);

  size_t free_before = xPortGetFreeHeapSize();

  for (int i = 0; i < 10; i++) {
    led_control_start_identify(&led, 1);
    vTaskDelay(pdMS_TO_TICKS(1200)); // Wait for completion
  }

  size_t free_after = xPortGetFreeHeapSize();

  // Allow some tolerance (FreeRTOS internals may fluctuate)
  // but a real leak would show >1KB drop per iteration
  int64_t diff = (int64_t)free_before - (int64_t)free_after;
  printf("Heap: before=%u after=%u diff=%lld\n", (unsigned)free_before,
         (unsigned)free_after, diff);
  TEST_ASSERT_TRUE_MESSAGE(diff < 1024,
                           "Heap leak detected in identify cycles");
}

void app_main(void) {
  esp_err_t err = nvs_flash_init();
  if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
      err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    nvs_flash_erase();
    nvs_flash_init();
  }

  // Loop tests so pytest can catch output at any time.
  // ESP32-C6 USB-Serial/JTAG disconnects during reset,
  // so we can't rely on capturing the first boot.
  while (1) {
    // Delay before each run to allow USB reconnection
    vTaskDelay(pdMS_TO_TICKS(5000));

    UNITY_BEGIN();

    // Category 1: Pre-initialization safety
    RUN_TEST(test_report_before_init);
    RUN_TEST(test_report_endpoint_zero_before_init);
    RUN_TEST(test_report_endpoint_max_before_init);

    // Category 2: NULL safety
    RUN_TEST(test_led_control_null_safety);

    // Category 3: LED state correctness
    RUN_TEST(test_led_control_basic);
    RUN_TEST(test_led_control_toggle);
    RUN_TEST(test_led_set_idempotent);
    RUN_TEST(test_led_rapid_toggle);

    // Category 4: Identify edge cases
    RUN_TEST(test_identify_zero_seconds);
    RUN_TEST(test_identify_no_double_task);
    RUN_TEST(test_stress_identify);
    RUN_TEST(test_identify_restores_state);

    // Category 5: Multiple LEDs
    RUN_TEST(test_multiple_leds_independent);

    // Category 6: Memory stability
    RUN_TEST(test_identify_no_heap_leak);

    UNITY_END();

    // Wait before looping again
    vTaskDelay(pdMS_TO_TICKS(30000));
  }
}
