/**
 * @file servo_slave.h
 * @brief Slave Node - Servo PWM Control Interface
 *
 * Full implementation in servo_slave.cpp.
 * @note Stub for initial compilation -- see Section 3 for full implementation.
 */

#ifndef SERVO_SLAVE_H
#define SERVO_SLAVE_H

#include <stdint.h>
#include <stdbool.h>
#include "gpio_master.h"  // For ChokeState enum

void servo_init(void);
void set_servo_position(ChokeState state);
void servo_update_from_packet(ChokeState state);
void servo_apply_pwm_calibration(void);

extern volatile ChokeState current_servo_position;

#endif // SERVO_SLAVE_H