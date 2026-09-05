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

static const uint8_t gpio_pins[3] = {
    GPIO_CHOKE_ON, GPIO_CHOKE_OFF, GPIO_STANDBY
};
static const ChokeState gpio_state_map[3] = {
    CHOKE_ON, CHOKE_OFF, STANDBY
};

static ChokeState apply_priority_arbitration(void)
{
    for (int i = 0; i < 3; i++) {
        if (digitalRead(gpio_pins[i]) == LOW) {
            LOGW("Multi-pin LOW - priority: GPIO %d (%s)",
                 gpio_pins[i],
                 (gpio_state_map[i] == CHOKE_ON) ? "CHOKE_ON" :
                 (gpio_state_map[i] == CHOKE_OFF) ? "CHOKE_OFF" : "STANDBY");
            return gpio_state_map[i];
        }
    }
    return CHOKE_OFF;
}

static bool debounce_sample_gpio(uint8_t gpio)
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
    LOGI("Initializing GPIO switch inputs...");
    for (int i = 0; i < 3; i++) {
        pinMode(gpio_pins[i], INPUT_PULLUP);
        LOGD("GPIO %d configured as INPUT_PULLUP", gpio_pins[i]);
    }
    last_transmitted_state = read_switch_state();
    LOGI("GPIO init done. Initial state: %s",
         (last_transmitted_state == CHOKE_ON) ? "CHOKE_ON" :
         (last_transmitted_state == CHOKE_OFF) ? "CHOKE_OFF" : "STANDBY");
}

ChokeState read_switch_state(void)
{
    bool g2 = debounce_sample_gpio(GPIO_CHOKE_ON);
    bool g3 = debounce_sample_gpio(GPIO_CHOKE_OFF);
    bool g4 = debounce_sample_gpio(GPIO_STANDBY);
    int cnt = (g2?1:0) + (g3?1:0) + (g4?1:0);

    if (cnt == 0) {
        static unsigned long last_warn = 0;
        if (millis() - last_warn >= 5000) {
            LOGW("All HIGH - no switch (default CHOKE_OFF)");
            last_warn = millis();
        }
        return CHOKE_OFF;
    }
    if (cnt == 1) { if (g2) return CHOKE_ON; if (g3) return CHOKE_OFF; return STANDBY; }
    return apply_priority_arbitration();
}

bool state_has_changed(ChokeState new_state)
{
    if (new_state != last_transmitted_state) {
        LOGI("State: %s -> %s",
             (last_transmitted_state == CHOKE_ON) ? "CHOKE_ON" :
             (last_transmitted_state == CHOKE_OFF) ? "CHOKE_OFF" : "STANDBY",
             (new_state == CHOKE_ON) ? "CHOKE_ON" :
             (new_state == CHOKE_OFF) ? "CHOKE_OFF" : "STANDBY");
        last_transmitted_state = new_state;
        return true;
    }
    return false;
}

ChokeState get_last_transmitted_state(void) { return last_transmitted_state; }

#else
// Slave: no GPIO switch reading needed
void gpio_init_master(void) {}
ChokeState read_switch_state(void) { return CHOKE_OFF; }
bool state_has_changed(ChokeState) { return false; }
ChokeState get_last_transmitted_state(void) { return CHOKE_OFF; }
#endif