/**
 * @file failsafe.cpp
 * @brief Loss-of-Signal Failsafe (stub)
 *
 * Full implementation in Section 5.
 */

#include "failsafe.h"
#include "config.h"

volatile bool failsafe_active = false;

void failsafe_init(void)
{
    // Stub - full implementation in Section 5
}

void failsafe_reset(void)
{
    failsafe_active = false;
}

void failsafe_check(void)
{
    // Stub - full implementation in Section 5
}

void failsafe_update_led(void)
{
    // Stub - full implementation in Section 5
}