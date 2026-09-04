/**
 * @file failsafe.h
 * @brief Slave Node - Loss-of-Signal Failsafe Interface
 *
 * Full implementation in failsafe.cpp.
 * @note Stub for initial compilation -- see Section 5 for full implementation.
 */

#ifndef FAILSAFE_H
#define FAILSAFE_H

#include <stdint.h>
#include <stdbool.h>

void failsafe_init(void);
void failsafe_reset(void);
void failsafe_check(void);
void failsafe_update_led(void);

extern volatile bool failsafe_active;

#endif // FAILSAFE_H