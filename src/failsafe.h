/**
 * @file failsafe.h
 * @brief Slave node - loss-of-signal failsafe.
 *
 * If no valid command has arrived for FAILSAFE_TIMEOUT_MS the outputs are
 * driven to their safe state: choke released, both relays open. The state is
 * derived from the link's own receive timestamp, so there is no separate
 * timer to keep in step with it.
 */

#ifndef FAILSAFE_H
#define FAILSAFE_H

#include "config.h"

#if NODE_ROLE == SLAVE

void failsafe_init(void);

/** Evaluate the timeout and act on any edge. Call on each pass of loop(). */
void failsafe_task(void);

bool failsafe_tripped(void);

#endif // NODE_ROLE == SLAVE
#endif // FAILSAFE_H
