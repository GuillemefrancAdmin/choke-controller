/**
 * @file servo_slave.h
 * @brief Slave Node - Servo PWM Control Interface
 *
 * Controls SG90 servo on GPIO 5 via LEDC PWM at 50 Hz.
 * Positions: CHOKE_OFF=0° (1000µs), CHOKE_ON=90° (1500µs)
 * PWM calibration via NVS trim values.
 */

#ifndef SERVO_SLAVE_H
#define SERVO_SLAVE_H

#include <stdint.h>
#include <stdbool.h>
#include "gpio_master.h"

// PWM constants (from config.h)
//#define PWM_FREQUENCY   50   // Hz
//#define PWM_RESOLUTION  10   // bits (0-1023)
//#define PWM_PIN         5    // SG90 signal line

// Default pulse widths (microseconds) - keep as fallback in case config.h differs
#ifndef PWM_PULSE_OFF
#define PWM_PULSE_OFF   1000  // 0°
#endif
#ifndef PWM_PULSE_ON
#define PWM_PULSE_ON    1500  // 90°
#endif

// Calculated duty cycles
#define PWM_DUTY_OFF    51    // (1000/20000)*1023
#define PWM_DUTY_ON     77    // (1500/20000)*1023

// Movement timing
#define SERVO_MOVE_DELAY_MS  200  // Assumed movement completion time

void servo_init(void);
void set_servo_position(ChokeState state);
void servo_update_from_packet(ChokeState state);
void servo_apply_pwm_calibration(void);
void servo_set_calibration(int16_t trim_off, int16_t trim_on);

// Actuator relay control (for linear actuator via external relays)
void actuator_init(void);
void actuator_set_state(ActuatorState state);

extern volatile ChokeState current_servo_position;

#endif // SERVO_SLAVE_H