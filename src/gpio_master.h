/**
 * @file gpio_master.h
 * @brief Master Node - Switch Input Interface
 *
 * Reads standard on/off switch on GPIO 2 (to GND) and
 * 3-position actuator switch (On-Off-On) on GPIO 4/19 with:
 * - 20ms software debounce (1ms sampling, 20 samples threshold)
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
    CHOKE_OFF  = 0,  // Switch open → GPIO HIGH (pull-up)
    CHOKE_ON   = 1,  // Switch closed to GND → GPIO LOW
    STANDBY    = 2   // Not used with standard switch (kept for slave compat)
} ChokeState;

// ==========================================================================
// Actuator State Enumeration
// ==========================================================================
typedef enum {
    ACTUATOR_STOP = 0,  // Both GPIOs HIGH (center position)
    ACTUATOR_UP   = 1,  // GPIO_ACTUATOR_UP LOW
    ACTUATOR_DOWN = 2   // GPIO_ACTUATOR_DOWN LOW
} ActuatorState;

// ==========================================================================
// Debounce Constants
// ==========================================================================
#define DEBOUNCE_SAMPLES    20  // Number of 1ms samples required
#define DEBOUNCE_INTERVAL_MS 1  // Sample interval in milliseconds

// ==========================================================================
// Function Declarations
// ==========================================================================

/**
 * @brief Initialize GPIO pins for switch inputs
 *
 * Configures choke switch (GPIO 2) and actuator switch (GPIO 4, 19)
 * as digital inputs with internal pull-up resistors.
 */
void gpio_init_master(void);

/**
 * @brief Read and debounce the choke switch state
 * @return ChokeState CHOKE_ON when switch closed (LOW), CHOKE_OFF when open (HIGH)
 */
ChokeState read_switch_state(void);

/**
 * @brief Read and debounce the actuator switch position
 * @return ActuatorState ACTUATOR_UP, ACTUATOR_STOP, or ACTUATOR_DOWN
 */
ActuatorState read_actuator_state(void);

/**
 * @brief Check if choke state has changed since last check
 * @param new_state The current debounced choke state
 * @return true if state has changed
 */
bool state_has_changed(ChokeState new_state);

/**
 * @brief Check if actuator state has changed since last check
 * @param new_state The current debounced actuator state
 * @return true if state has changed
 */
bool actuator_has_changed(ActuatorState new_state);

/**
 * @brief Get the last transmitted choke state (for heartbeat reference)
 * @return Last transmitted ChokeState
 */
ChokeState get_last_transmitted_state(void);

/**
 * @brief Get the last transmitted actuator state (for heartbeat reference)
 * @return Last transmitted ActuatorState
 */
ActuatorState get_last_transmitted_actuator(void);

#endif // GPIO_MASTER_H