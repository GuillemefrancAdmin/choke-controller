/**
 * @file gpio_master.cpp
 * @brief Master Node - GPIO Switch Input Implementation
 *
 * Only compiled with functional code when NODE_ROLE == MASTER.
 */

#include "gpio_master.h"
#include "config.h"
#include "debug.h"
#include <Arduino.h>

#if NODE_ROLE == MASTER

static ChokeState last_transmitted_state = CHOKE_OFF;
static ActuatorState last_transmitted_actuator = ACTUATOR_STOP;

// ==========================================================================
// Generic debounce: sample a GPIO until stable LOW or max samples
// Returns true if pin is stable LOW (switch closed to GND)
// ==========================================================================
static bool debounce_gpio(uint8_t gpio)
{
    int stable = 0;
    for (int s = 0; s < DEBOUNCE_SAMPLES * 2; s++) {
        if (digitalRead(gpio) == LOW) {
            if (++stable >= DEBOUNCE_SAMPLES) return true;
        } else {
            if (stable > 0 && stable < DEBOUNCE_SAMPLES)
                LOGD("GPIO %d: bounce at %d/%d - rejected", gpio, stable, DEBOUNCE_SAMPLES);
            stable = 0;
        }
        delay(DEBOUNCE_INTERVAL_MS);
    }
    return false;
}

void gpio_init_master(void)
{
    LOGI("Initializing switch inputs...");

    // Choke switch
    pinMode(GPIO_SWITCH_IN, INPUT_PULLUP);
    LOGD("Choke switch GPIO %d configured as INPUT_PULLUP", GPIO_SWITCH_IN);

    // Actuator switch (On-Off-On)
    pinMode(GPIO_ACTUATOR_UP, INPUT_PULLUP);
    pinMode(GPIO_ACTUATOR_DOWN, INPUT_PULLUP);
    LOGD("Actuator switch GPIO %d (UP), GPIO %d (DOWN) configured as INPUT_PULLUP",
         GPIO_ACTUATOR_UP, GPIO_ACTUATOR_DOWN);

    last_transmitted_state = read_switch_state();
    last_transmitted_actuator = read_actuator_state();

    LOGI("Switch init done. Initial choke: %s, actuator: %s",
         (last_transmitted_state == CHOKE_ON) ? "CHOKE_ON" : "CHOKE_OFF",
         (last_transmitted_actuator == ACTUATOR_STOP) ? "STOP" :
         (last_transmitted_actuator == ACTUATOR_UP) ? "UP" : "DOWN");
}

ChokeState read_switch_state(void)
{
    if (debounce_gpio(GPIO_SWITCH_IN)) {
        return CHOKE_ON;   // Switch closed (LOW)
    }
    return CHOKE_OFF;      // Switch open (HIGH)
}

ActuatorState read_actuator_state(void)
{
    if (debounce_gpio(GPIO_ACTUATOR_UP)) {
        return ACTUATOR_UP;
    }
    if (debounce_gpio(GPIO_ACTUATOR_DOWN)) {
        return ACTUATOR_DOWN;
    }
    return ACTUATOR_STOP;  // Neither pin LOW → center position
}

bool state_has_changed(ChokeState new_state)
{
    if (new_state != last_transmitted_state) {
        LOGI("Choke: %s -> %s",
             (last_transmitted_state == CHOKE_ON) ? "ON" : "OFF",
             (new_state == CHOKE_ON) ? "ON" : "OFF");
        last_transmitted_state = new_state;
        return true;
    }
    return false;
}

bool actuator_has_changed(ActuatorState new_state)
{
    if (new_state != last_transmitted_actuator) {
        LOGI("Actuator: %s -> %s",
             (last_transmitted_actuator == ACTUATOR_STOP) ? "STOP" :
             (last_transmitted_actuator == ACTUATOR_UP) ? "UP" : "DOWN",
             (new_state == ACTUATOR_STOP) ? "STOP" :
             (new_state == ACTUATOR_UP) ? "UP" : "DOWN");
        last_transmitted_actuator = new_state;
        return true;
    }
    return false;
}

ChokeState get_last_transmitted_state(void) { return last_transmitted_state; }
ActuatorState get_last_transmitted_actuator(void) { return last_transmitted_actuator; }

#else
// Slave: no GPIO switch reading needed
void gpio_init_master(void) {}
ChokeState read_switch_state(void) { return CHOKE_OFF; }
ActuatorState read_actuator_state(void) { return ACTUATOR_STOP; }
bool state_has_changed(ChokeState) { return false; }
bool actuator_has_changed(ActuatorState) { return false; }
ChokeState get_last_transmitted_state(void) { return CHOKE_OFF; }
ActuatorState get_last_transmitted_actuator(void) { return ACTUATOR_STOP; }
#endif