/**
 * @file servo_slave.cpp
 * @brief Slave Node - Servo PWM Control Implementation
 *
 * Controls SG90 servo via ESP32-C3 LEDC PWM peripheral.
 * Only compiled for SLAVE target.
 */

#include "servo_slave.h"
#include "config.h"
#include "debug.h"
#include <Arduino.h>

#if NODE_ROLE == SLAVE

static const uint16_t DEFAULT_PULSES[3] = {
    PWM_PULSE_ON,   // CHOKE_ON  → 1500µs
    PWM_PULSE_OFF,  // CHOKE_OFF → 1000µs
    PWM_PULSE_OFF   // STANDBY   → 1000µs (safe position)
};

static const uint16_t DEFAULT_DUTIES[3] = {
    PWM_DUTY_ON,    // 77
    PWM_DUTY_OFF,   // 51
    PWM_DUTY_OFF    // 51
};

// NVS trim offsets (default 0; adjusted via calibration)
static int16_t pwm_trim_off = 0;  // µs adjustment for 0°
static int16_t pwm_trim_on  = 0;  // µs adjustment for 90°

volatile ChokeState current_servo_position = CHOKE_OFF;
static ChokeState target_servo_position = CHOKE_OFF;

// LEDC channel
static const uint8_t LEDC_CHANNEL = 0;
static const uint8_t LEDC_TIMER   = 0;

void servo_init(void)
{
    LOGI("Initializing servo PWM on GPIO %d (50Hz, 10-bit)", SERVO_PWM_PIN);

    ledcSetup(LEDC_CHANNEL, PWM_FREQUENCY, PWM_RESOLUTION);
    ledcAttachPin(SERVO_PWM_PIN, LEDC_CHANNEL);

    // Start at CHOKE_OFF (safe position)
    ledcWrite(LEDC_CHANNEL, PWM_DUTY_OFF);
    current_servo_position = CHOKE_OFF;
    target_servo_position = CHOKE_OFF;

    LOGI("Servo initialized at 0° (PWM=%d, pulse=%dµs)", PWM_DUTY_OFF, PWM_PULSE_OFF);
}

void set_servo_position(ChokeState state)
{
    if (state > STANDBY) return;  // Invalid state guard

    if (state == current_servo_position && state == target_servo_position)
    {
        // No change needed - skip silently (called 50x/sec by RX)
        return;
    }

    uint16_t duty = DEFAULT_DUTIES[state];
    uint16_t pulse = DEFAULT_PULSES[state];

    // Apply calibration trim
    if (state == CHOKE_OFF) {
        pulse += pwm_trim_off;
    } else if (state == CHOKE_ON) {
        pulse += pwm_trim_on;
    }
    // Recalculate duty after trim
    duty = (uint16_t)(((uint32_t)pulse * 1023) / 20000);

    target_servo_position = state;
    ledcWrite(LEDC_CHANNEL, duty);

    LOGI("Servo: %s command (PWM=%d, pulse=%dµs)%s",
         (state == CHOKE_ON)  ? "90°" :
         (state == CHOKE_OFF) ? "0°" : "STANDBY",
         duty, pulse,
         (state == STANDBY) ? " (STANDBY)" : "");

    // Update position after assumed movement time
    delay(SERVO_MOVE_DELAY_MS);
    current_servo_position = state;
    LOGD("Servo: movement complete, now at %s",
         (current_servo_position == CHOKE_ON) ? "90°" : "0°");
}

void servo_update_from_packet(ChokeState state)
{
    if (state > STANDBY) {
        return;
    }
    set_servo_position(state);
}

void servo_apply_pwm_calibration(void)
{
    // Called from NVS initialization to set trim values
    // Trim values are loaded in nvm_init() and applied here
    LOGI("Applying PWM calibration: trim_off=%dµs, trim_on=%dµs",
         pwm_trim_off, pwm_trim_on);
}

// Called by NVS module to set trim values
void servo_set_calibration(int16_t trim_off, int16_t trim_on)
{
    pwm_trim_off = trim_off;
    pwm_trim_on  = trim_on;
    LOGI("PWM calibration updated: off=%dµs, on=%dµs", trim_off, trim_on);
}

// ==========================================================================
// Actuator Relay Control
// ==========================================================================
void actuator_init(void)
{
    pinMode(ACTUATOR_RELAY_UP, OUTPUT);
    pinMode(ACTUATOR_RELAY_DOWN, OUTPUT);
    digitalWrite(ACTUATOR_RELAY_UP, LOW);
    digitalWrite(ACTUATOR_RELAY_DOWN, LOW);
    LOGI("Actuator relays initialized on GPIO %d (UP), GPIO %d (DOWN)",
         ACTUATOR_RELAY_UP, ACTUATOR_RELAY_DOWN);
}

void actuator_set_state(ActuatorState state)
{
    switch (state) {
        case ACTUATOR_UP:
            digitalWrite(ACTUATOR_RELAY_UP, HIGH);
            digitalWrite(ACTUATOR_RELAY_DOWN, LOW);
            break;
        case ACTUATOR_DOWN:
            digitalWrite(ACTUATOR_RELAY_UP, LOW);
            digitalWrite(ACTUATOR_RELAY_DOWN, HIGH);
            break;
        case ACTUATOR_STOP:
        default:
            digitalWrite(ACTUATOR_RELAY_UP, LOW);
            digitalWrite(ACTUATOR_RELAY_DOWN, LOW);
            break;
    }
    LOGI("Actuator: %s (relays UP=%d, DOWN=%d)",
         (state == ACTUATOR_UP) ? "UP" :
         (state == ACTUATOR_DOWN) ? "DOWN" : "STOP",
         digitalRead(ACTUATOR_RELAY_UP), digitalRead(ACTUATOR_RELAY_DOWN));
}

#else
// Stubs for master build
void servo_init(void) {}
void set_servo_position(ChokeState) {}
void servo_update_from_packet(ChokeState) {}
void servo_apply_pwm_calibration(void) {}
void servo_set_calibration(int16_t, int16_t) {}
void actuator_init(void) {}
void actuator_set_state(ActuatorState) {}
#endif