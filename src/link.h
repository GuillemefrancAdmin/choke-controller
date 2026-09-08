/**
 * @file link.h
 * @brief ESP-NOW transport between the two nodes.
 *
 * This module moves bytes and nothing else. The receive callback runs on the
 * WiFi task, so it validates the frame, records it and returns; the main loop
 * decides what to do about it. No actuation happens on the callback.
 *
 * Liveness is expressed as "when did a valid frame last arrive", which each
 * role compares against its own timeout - the master against LINK_TIMEOUT_MS,
 * the slave against FAILSAFE_TIMEOUT_MS.
 */

#ifndef LINK_H
#define LINK_H

#include "config.h"
#include "protocol.h"

/** Bring up WiFi in station mode, start ESP-NOW and register the peer. */
bool link_init(void);

/** Service the retransmit burst. Call on each pass of loop(). */
void link_task(void);

/** True once any valid frame has been received from the peer. */
bool link_ever_heard(void);

/** Milliseconds since the last valid frame, or UINT32_MAX if never. */
uint32_t link_since_last_rx(void);

/** Frames from the peer discarded as malformed, since boot. */
uint32_t link_rejected_count(void);

#if NODE_ROLE == MASTER
/**
 * Send the current command to the slave.
 * @param burst repeat the frame ESPNOW_BURST_COUNT times, for state changes
 *              that must not be lost to a single collision.
 */
void link_send_command(ChokeState choke, ActuatorState actuator, bool burst);
#endif

#if NODE_ROLE == SLAVE
/** Send a keepalive carrying the slave's applied state. */
void link_send_ack(ChokeState choke, ActuatorState actuator);

/**
 * Take the most recent command, if one has arrived since the last call.
 * @return true when @p out was written.
 */
bool link_take_command(ControlPacket* out);
#endif

#endif // LINK_H
