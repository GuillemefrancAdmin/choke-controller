/**
 * @file inputs.h
 * @brief Master node - debounced switch inputs.
 *
 * Sampling is non-blocking: inputs_poll() reads each pin once and returns.
 * A level is accepted only after it has held steady for DEBOUNCE_STABLE_MS,
 * so a bouncing contact costs loop iterations rather than milliseconds of
 * stalled main loop.
 */

#ifndef INPUTS_H
#define INPUTS_H

#include "config.h"
#include "protocol.h"

#if NODE_ROLE == MASTER

/** Configure the switch pins and seed the debouncers with their present level. */
void inputs_init(void);

/** Sample every switch once. Call on each pass of loop(). */
void inputs_poll(void);

ChokeState    inputs_choke(void);
ActuatorState inputs_actuator(void);

#endif // NODE_ROLE == MASTER
#endif // INPUTS_H
