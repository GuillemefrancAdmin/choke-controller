/**
 * @file outputs.cpp
 * @brief Slave node - servo PWM and actuator relays.
 */

#include "outputs.h"

#if NODE_ROLE == SLAVE

#include "log.h"
#include <Arduino.h>

static const uint32_t PWM_MAX_DUTY = (1u << SERVO_PWM_RESOLUTION) - 1u;

static int16_t s_trim_released_us = 0;
static int16_t s_trim_engaged_us  = 0;

static ChokeState s_choke_commanded = CHOKE_OFF;
static ChokeState s_choke_settled   = CHOKE_OFF;
static bool       s_travelling      = false;
static uint32_t   s_travel_until    = 0;

static ActuatorState s_actuator_applied = ACTUATOR_STOP;
static ActuatorState s_actuator_pending = ACTUATOR_STOP;
static bool          s_in_deadtime      = false;
static uint32_t      s_deadtime_until   = 0;

// ==========================================================================
// Servo
// ==========================================================================
static uint16_t pulse_for(ChokeState state)
{
    int32_t pulse = (state == CHOKE_ON)
                        ? (int32_t)SERVO_PULSE_ENGAGED_US + s_trim_engaged_us
                        : (int32_t)SERVO_PULSE_RELEASED_US + s_trim_released_us;

    return (uint16_t)constrain(pulse, SERVO_PULSE_MIN_US, SERVO_PULSE_MAX_US);
}

static void servo_write(ChokeState state)
{
    const uint16_t pulse = pulse_for(state);
    const uint32_t duty  = ((uint32_t)pulse * PWM_MAX_DUTY) / SERVO_PWM_PERIOD_US;

    ledcWrite(SERVO_LEDC_CHANNEL, duty);
    LOGI("Servo -> choke %s (%uus, duty %u)",
         choke_state_str(state), (unsigned)pulse, (unsigned)duty);
}

void outputs_command_choke(ChokeState state)
{
    if (state == s_choke_commanded)
        return;

    s_choke_commanded = state;
    servo_write(state);
    s_travel_until = millis() + SERVO_TRAVEL_MS;
    s_travelling   = true;
}

// ==========================================================================
// Actuator relays
// ==========================================================================
static void relays_write(ActuatorState state)
{
    // Drop both coils before energising either: the H-bridge relay pair must
    // never be closed in both directions at once.
    digitalWrite(RELAY_ACTUATOR_UP_PIN, LOW);
    digitalWrite(RELAY_ACTUATOR_DOWN_PIN, LOW);

    if (state == ACTUATOR_UP)
        digitalWrite(RELAY_ACTUATOR_UP_PIN, HIGH);
    else if (state == ACTUATOR_DOWN)
        digitalWrite(RELAY_ACTUATOR_DOWN_PIN, HIGH);

    s_actuator_applied = state;
    LOGI("Actuator -> %s", actuator_state_str(state));
}

void outputs_command_actuator(ActuatorState state)
{
    // A repeat of the state already requested is a no-op even mid-changeover:
    // the master resends at 10 Hz, and honouring those would keep resetting
    // the dead time - or, worse, close the new contact before it expired.
    if (state == s_actuator_pending)
        return;

    s_actuator_pending = state;

    const bool reversing = (state != ACTUATOR_STOP) &&
                           (s_actuator_applied != ACTUATOR_STOP) &&
                           (state != s_actuator_applied);

    if (reversing) {
        // Open both contacts and let them settle before closing the other way.
        relays_write(ACTUATOR_STOP);
        s_deadtime_until = millis() + RELAY_DEADTIME_MS;
        s_in_deadtime    = true;
        LOGD("Actuator reversal: %ums dead time before %s",
             (unsigned)RELAY_DEADTIME_MS, actuator_state_str(state));
        return;
    }

    s_in_deadtime = false;
    if (state != s_actuator_applied)
        relays_write(state);
}

// ==========================================================================
// Lifecycle
// ==========================================================================
void outputs_init(void)
{
    pinMode(RELAY_ACTUATOR_UP_PIN, OUTPUT);
    pinMode(RELAY_ACTUATOR_DOWN_PIN, OUTPUT);
    relays_write(ACTUATOR_STOP);
    s_actuator_pending = ACTUATOR_STOP;
    s_in_deadtime      = false;

    ledcSetup(SERVO_LEDC_CHANNEL, SERVO_PWM_FREQ_HZ, SERVO_PWM_RESOLUTION);
    ledcAttachPin(SERVO_PWM_PIN, SERVO_LEDC_CHANNEL);

    s_choke_commanded = CHOKE_ON;   // force the write below to take effect
    outputs_command_choke(CHOKE_OFF);
    s_choke_settled = CHOKE_OFF;

    LOGI("Outputs ready: servo GPIO%d @ %dHz, relays GPIO%d/GPIO%d",
         SERVO_PWM_PIN, SERVO_PWM_FREQ_HZ, RELAY_ACTUATOR_UP_PIN, RELAY_ACTUATOR_DOWN_PIN);
}

void outputs_set_calibration(int16_t trim_released_us, int16_t trim_engaged_us)
{
    s_trim_released_us = trim_released_us;
    s_trim_engaged_us  = trim_engaged_us;
    LOGI("Servo trim: released %dus, engaged %dus", trim_released_us, trim_engaged_us);
}

void outputs_go_safe(void)
{
    outputs_command_choke(CHOKE_OFF);
    outputs_command_actuator(ACTUATOR_STOP);
}

void outputs_task(void)
{
    const uint32_t now = millis();

    if (s_travelling && (int32_t)(now - s_travel_until) >= 0) {
        s_travelling    = false;
        s_choke_settled = s_choke_commanded;
        LOGD("Servo settled at choke %s", choke_state_str(s_choke_settled));
    }

    if (s_in_deadtime && (int32_t)(now - s_deadtime_until) >= 0) {
        s_in_deadtime = false;
        if (s_actuator_pending != s_actuator_applied)
            relays_write(s_actuator_pending);
    }
}

ChokeState    outputs_choke_settled(void) { return s_choke_settled; }
ActuatorState outputs_actuator(void)      { return s_actuator_applied; }

#endif // NODE_ROLE == SLAVE
