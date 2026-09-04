/**
 * @file gpio_master.cpp
 * @brief Master Node - GPIO Switch Input (stub)
 *
 * Full implementation in Section 2.
 */

#include "gpio_master.h"
#include "config.h"

static ChokeState last_transmitted_state = CHOKE_OFF;

void gpio_init_master(void)
{
    // Stub - full implementation in Section 2
}

ChokeState read_switch_state(void)
{
    // Stub - return default state
    return CHOKE_OFF;
}

bool state_has_changed(ChokeState new_state)
{
    if (new_state != last_transmitted_state)
    {
        last_transmitted_state = new_state;
        return true;
    }
    return false;
}