/**
 * @file inputs.cpp
 * @brief Master node - debounced switch inputs.
 */

#include "inputs.h"

#if NODE_ROLE == MASTER

#include "log.h"
#include <Arduino.h>

// A switch is wired to GND against an internal pull-up, so "closed" is LOW.
struct DebouncedInput {
    uint8_t  pin;
    bool     raw;         // level seen on the most recent sample
    bool     stable;      // level that has held long enough to be believed
    uint32_t raw_since;   // when `raw` was first seen
};

static DebouncedInput s_choke;
static DebouncedInput s_up;
static DebouncedInput s_down;

static void debounce_init(DebouncedInput* d, uint8_t pin)
{
    pinMode(pin, INPUT_PULLUP);
    d->pin       = pin;
    d->raw       = (digitalRead(pin) == LOW);
    d->stable    = d->raw;
    d->raw_since = millis();
}

static void debounce_poll(DebouncedInput* d)
{
    const bool level = (digitalRead(d->pin) == LOW);
    const uint32_t now = millis();

    if (level != d->raw) {
        d->raw = level;
        d->raw_since = now;
    } else if (level != d->stable && (now - d->raw_since) >= DEBOUNCE_STABLE_MS) {
        d->stable = level;
    }
}

void inputs_init(void)
{
    debounce_init(&s_choke, SW_CHOKE_PIN);
    debounce_init(&s_up,    SW_ACTUATOR_UP_PIN);
    debounce_init(&s_down,  SW_ACTUATOR_DOWN_PIN);

    LOGI("Inputs ready: choke=GPIO%d up=GPIO%d down=GPIO%d, debounce %dms",
         SW_CHOKE_PIN, SW_ACTUATOR_UP_PIN, SW_ACTUATOR_DOWN_PIN, DEBOUNCE_STABLE_MS);
    LOGI("Initial position: choke=%s actuator=%s",
         choke_state_str(inputs_choke()), actuator_state_str(inputs_actuator()));
}

void inputs_poll(void)
{
    debounce_poll(&s_choke);
    debounce_poll(&s_up);
    debounce_poll(&s_down);
}

ChokeState inputs_choke(void)
{
    return s_choke.stable ? CHOKE_ON : CHOKE_OFF;
}

ActuatorState inputs_actuator(void)
{
    // A centre-off On-Off-On switch can never close both contacts. If both
    // read closed the harness is faulty, so command STOP rather than guess.
    if (s_up.stable && s_down.stable)
        return ACTUATOR_STOP;
    if (s_up.stable)
        return ACTUATOR_UP;
    if (s_down.stable)
        return ACTUATOR_DOWN;
    return ACTUATOR_STOP;
}

#endif // NODE_ROLE == MASTER
