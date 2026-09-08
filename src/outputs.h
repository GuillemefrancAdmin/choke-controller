/**
 * @file outputs.h
 * @brief Slave node - servo PWM and actuator relays.
 *
 * Nothing here blocks. A choke command writes the new duty cycle and returns;
 * outputs_task() notes when the assumed travel time has elapsed. That matters
 * because commands arrive on the ESP-NOW receive callback, which runs on the
 * WiFi task - stalling it drops packets.
 */

#ifndef OUTPUTS_H
#define OUTPUTS_H

#include "config.h"
#include "protocol.h"

#if NODE_ROLE == SLAVE

/** Attach the LEDC channel and relays, and park everything in the safe state. */
void outputs_init(void);

/** Per-unit servo trim in microseconds, applied to the two end positions. */
void outputs_set_calibration(int16_t trim_released_us, int16_t trim_engaged_us);

void outputs_command_choke(ChokeState state);
void outputs_command_actuator(ActuatorState state);

/** Drive both outputs to their safe state. Used by the failsafe. */
void outputs_go_safe(void);

/** Advance servo travel and relay dead-time timers. Call on each loop pass. */
void outputs_task(void);

/** Position the servo has had time to reach, as opposed to the one commanded. */
ChokeState    outputs_choke_settled(void);
ActuatorState outputs_actuator(void);

#endif // NODE_ROLE == SLAVE
#endif // OUTPUTS_H
