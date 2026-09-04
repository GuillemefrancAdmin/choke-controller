/**
 * @file gpio_master.h
 * @brief Master Node - GPIO Switch Input Interface
 *
 * Reads 3-position SP3T selector switch on GPIO 2/3/4 with:
 * - 20ms software debounce (1ms sampling, 20 samples threshold)
 * - Priority arbitration (GPIO 2 > 3 > 4)
 * - State change detection for transmission trigger
 */

#ifndef GPIO_MASTER_H
#define GPIO_MASTER_H

#include <stdint.h>
#include <stdbool.h>

// ==========================================================================
// Choke State Enumeration
// ==========================================================================
typedef enum {
    CHOKE_OFF  = 0,  // GPIO 3 LOW (middle position)
    CHOKE_ON   = 1,  // GPIO 2 LOW (top position)
    STANDBY    = 2   // GPIO 4 LOW (bottom position)
} ChokeState;

// ==========================================================================
// Debounce Constants
// ==========================================================================
#define DEBOUNCE_SAMPLES    20  // Number of 1ms samples required
#define DEBOUNCE_INTERVAL_MS 1  // Sample interval in milliseconds
#define DEBOUNCE_WINDOW_MS  20  // Total debounce time: 20 × 1ms = 20ms

// ==========================================================================
// Function Declarations
// ==========================================================================

/**
 * @brief Initialize GPIO pins for switch input
 *
 * Configures GPIO 2 (CHOKE_ON), GPIO 3 (CHOKE_OFF), GPIO 4 (STANDBY)
 * as digital inputs with internal pull-up resistors enabled.
 */
void gpio_init_master(void);

/**
 * @brief Read and debounce the current switch state
 *
 * Samples all three GPIO pins at 1ms intervals until 20 stable
 * consecutive samples are obtained. Applies priority arbitration
 * if multiple pins read LOW simultaneously (GPIO 2 > 3 > 4).
 *
 * @return ChokeState The debounced switch position
 */
ChokeState read_switch_state(void);

/**
 * @brief Check if the switch state has changed since last check
 *
 * Compares the new state against the internally-tracked
 * last_transmitted_state. Updates last_transmitted_state on change.
 *
 * @param new_state The current debounced switch state
 * @return true if state is different from previously transmitted state
 */
bool state_has_changed(ChokeState new_state);

/**
 * @brief Get the last transmitted state (for heartbeat reference)
 * @return Last transmitted ChokeState
 */
ChokeState get_last_transmitted_state(void);

#endif // GPIO_MASTER_H