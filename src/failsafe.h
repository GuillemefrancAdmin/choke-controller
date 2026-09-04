/**
 * @file failsafe.h
 * @brief Loss-of-Signal Failsafe Interface
 *
 * 2-second watchdog timer on slave.
 * On timeout: servo moves to CHOKE_OFF (0°), failsafe_active set.
 * On packet receive: timer reset, failsafe clears.
 */

#ifndef FAILSAFE_H
#define FAILSAFE_H

#include <stdint.h>
#include <stdbool.h>

#define FAILSAFE_TIMEOUT_MS  2000   // 2-second LOS timeout
#define FAILSAFE_LED_NORMAL_HZ  1   // 1Hz slow blink during normal op
#define FAILSAFE_LED_FAILSAFE_HZ 5  // 5Hz fast blink during failsafe

void failsafe_init(void);
void failsafe_reset(void);
void failsafe_check(void);
void failsafe_update_led(void);

extern volatile bool failsafe_active;

#endif // FAILSAFE_H