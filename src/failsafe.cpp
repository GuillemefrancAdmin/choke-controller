/**
 * @file failsafe.cpp
 * @brief Loss-of-Signal Failsafe Implementation
 *
 * Implements 2-second watchdog timer using ESP32-C3 timer API.
 * On timeout: sets servo to safe position (CHOKE_OFF/0°).
 * On valid packet: resets timer, clears failsafe flag.
 * Also manages optional LED indicator on GPIO 6.
 */

#include "failsafe.h"
#include "config.h"
#include "debug.h"
#include <Arduino.h>

#if NODE_ROLE == SLAVE
#include "servo_slave.h"

volatile bool failsafe_active = false;

static hw_timer_t* watchdog_timer = NULL;
static bool servo_moved = false;   // latches once per failsafe episode; cleared on recovery
static unsigned long last_packet_time = 0;
static uint32_t led_last_toggle = 0;
static bool led_state = false;

// ==========================================================================
// Watchdog ISR
// ==========================================================================
static void ARDUINO_ISR_ATTR on_watchdog_timeout(void)
{
    failsafe_active = true;
}

// ==========================================================================
// Initialization
// ==========================================================================
void failsafe_init(void)
{
    LOGI("Initializing failsafe watchdog (%dms)...", FAILSAFE_TIMEOUT_MS);

    // Create hardware timer: timer 0, prescaler 80 (1MHz tick from 80MHz), count up
    watchdog_timer = timerBegin(0, 80, true);
    if (watchdog_timer == NULL) {
        LOGE("Failed to create failsafe timer");
        return;
    }

    // Attach ISR (edge-triggered)
    timerAttachInterrupt(watchdog_timer, &on_watchdog_timeout, true);

    // Set alarm: FAILSAFE_TIMEOUT_MS converted to microseconds
    timerAlarmWrite(watchdog_timer, FAILSAFE_TIMEOUT_MS * 1000ULL, false);
    timerAlarmEnable(watchdog_timer);
    timerStart(watchdog_timer);

    failsafe_active = false;
    servo_moved = false;
    last_packet_time = millis();

    LOGI("Failsafe initialized. Timeout: %dms", FAILSAFE_TIMEOUT_MS);
}

// ==========================================================================
// Timer Reset
// ==========================================================================
void failsafe_reset(void)
{
    if (watchdog_timer == NULL) return;

    // Reset the watchdog countdown
    timerWrite(watchdog_timer, 0);
    timerAlarmWrite(watchdog_timer, FAILSAFE_TIMEOUT_MS * 1000ULL, false);
    timerAlarmEnable(watchdog_timer);

    last_packet_time = millis();

    if (failsafe_active) {
        LOGI("FAILSAFE RECOVERED: RF link restored at %lums", millis());
        failsafe_active = false;
        // Re-arm: the next failsafe episode must drive the servo safe again.
        servo_moved = false;
    }
}

// ==========================================================================
// Periodic Check (called from main loop)
// ==========================================================================
void failsafe_check(void)
{
    if (!failsafe_active) return;

    // Failsafe triggered - move servo to safe position
    // This runs in loop context (ISR set the flag)
    if (!servo_moved) {
        LOGW("FAILSAFE: No packet received in %dms - moving to safe position (0°)",
             FAILSAFE_TIMEOUT_MS);
        set_servo_position(CHOKE_OFF);
        servo_moved = true;
    }
}

// ==========================================================================
// LED Indicator (optional, GPIO 6)
// ==========================================================================
void failsafe_update_led(void)
{
#if ERROR_LED_GPIO
    uint32_t now = millis();
    // OFF during normal operation, blink during failsafe
    if (failsafe_active) {
        uint32_t interval = (1000 / ERROR_LED_FAILSAFE_HZ);
        if (now - led_last_toggle >= interval) {
            led_state = !led_state;
            digitalWrite(ERROR_LED_GPIO, led_state ? HIGH : LOW);
            led_last_toggle = now;
        }
    } else {
        digitalWrite(ERROR_LED_GPIO, LOW);
        led_state = false;
    }
#endif
}

#else
// Stubs for master build
volatile bool failsafe_active = false;
void failsafe_init(void) {}
void failsafe_reset(void) {}
void failsafe_check(void) {}
void failsafe_update_led(void) {}
#endif