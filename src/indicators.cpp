/**
 * @file indicators.cpp
 * @brief The six panel LEDs, driven identically on both nodes.
 */

#include "indicators.h"

#include <Arduino.h>

static const uint8_t ALL_LEDS[] = {
    LED_STATUS_PIN, LED_CHOKE_PIN, LED_COMMS_PIN,
    LED_ACTUATOR_UP_PIN, LED_ACTUATOR_DOWN_PIN, LED_ERROR_PIN
};

// Comms activity is counted rather than flagged so that a burst arriving
// between two updates is not collapsed into a single event.
static volatile uint32_t s_comms_events = 0;
static uint32_t s_comms_seen    = 0;
static uint32_t s_comms_pending = 0;

static bool     s_flash_on    = false;
static uint32_t s_flash_until = 0;

static bool     s_fault_latched = false;
static uint32_t s_fault_since   = 0;

static bool     s_error_lit     = false;
static uint32_t s_error_toggled = 0;

void indicators_init(void)
{
    for (uint8_t i = 0; i < sizeof(ALL_LEDS); i++) {
        pinMode(ALL_LEDS[i], OUTPUT);
        digitalWrite(ALL_LEDS[i], LOW);
    }
}

void indicators_boot_sequence(void)
{
    for (uint8_t cycle = 0; cycle < LED_BOOT_BLINK_CYCLES; cycle++) {
        for (uint8_t i = 0; i < sizeof(ALL_LEDS); i++)
            digitalWrite(ALL_LEDS[i], HIGH);
        delay(LED_BOOT_BLINK_MS);
        for (uint8_t i = 0; i < sizeof(ALL_LEDS); i++)
            digitalWrite(ALL_LEDS[i], LOW);
        delay(LED_BOOT_BLINK_MS);
    }
}

void indicators_note_comms(void)
{
    s_comms_events++;
}

static void all_dark_except_error(void)
{
    digitalWrite(LED_STATUS_PIN, LOW);
    digitalWrite(LED_CHOKE_PIN, LOW);
    digitalWrite(LED_COMMS_PIN, LOW);
    digitalWrite(LED_ACTUATOR_UP_PIN, LOW);
    digitalWrite(LED_ACTUATOR_DOWN_PIN, LOW);
}

static void update_comms_flash(uint32_t now)
{
    const uint32_t events = s_comms_events;
    s_comms_pending += (events - s_comms_seen);
    s_comms_seen = events;

    if (s_comms_pending >= LED_COMMS_EVERY_N) {
        s_comms_pending = 0;
        if (!s_flash_on) {
            s_flash_on    = true;
            s_flash_until = now + LED_COMMS_FLASH_MS;
            digitalWrite(LED_COMMS_PIN, HIGH);
        }
    }

    if (s_flash_on && (int32_t)(now - s_flash_until) >= 0) {
        s_flash_on = false;
        digitalWrite(LED_COMMS_PIN, LOW);
    }
}

void indicators_update(const IndicatorInputs* in)
{
    const uint32_t now = millis();

    // Hold a fault on display for a minimum time so that a link flapping at
    // the edge of range does not produce an unreadable strobe.
    if (in->fault) {
        if (!s_fault_latched) {
            s_fault_latched = true;
            s_fault_since   = now;
        }
    } else if (s_fault_latched && (now - s_fault_since) >= LED_FAULT_MIN_MS) {
        s_fault_latched = false;
    }

    if (s_fault_latched) {
        all_dark_except_error();
        s_flash_on = false;
        if ((now - s_error_toggled) >= LED_ERROR_BLINK_MS) {
            s_error_lit     = !s_error_lit;
            s_error_toggled = now;
            digitalWrite(LED_ERROR_PIN, s_error_lit ? HIGH : LOW);
        }
        return;
    }

    if (s_error_lit) {
        s_error_lit = false;
        digitalWrite(LED_ERROR_PIN, LOW);
    }

    digitalWrite(LED_STATUS_PIN, in->link_up ? HIGH : LOW);
    digitalWrite(LED_CHOKE_PIN, in->choke_on ? HIGH : LOW);
    digitalWrite(LED_ACTUATOR_UP_PIN, (in->actuator == ACTUATOR_UP) ? HIGH : LOW);
    digitalWrite(LED_ACTUATOR_DOWN_PIN, (in->actuator == ACTUATOR_DOWN) ? HIGH : LOW);

    update_comms_flash(now);
}
