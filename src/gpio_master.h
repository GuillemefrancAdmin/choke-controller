/**
 * @file gpio_master.h
 * @brief Master Node - GPIO Switch Input Interface
 *
 * Full implementation in gpio_master.cpp.
 * @note Stub for initial compilation -- see Section 2 for full implementation.
 */

#ifndef GPIO_MASTER_H
#define GPIO_MASTER_H

#include <stdint.h>
#include <stdbool.h>

typedef enum {
    CHOKE_OFF = 0,
    CHOKE_ON  = 1,
    STANDBY   = 2
} ChokeState;

void gpio_init_master(void);
ChokeState read_switch_state(void);
bool state_has_changed(ChokeState new_state);

#endif // GPIO_MASTER_H