/**
 * @file indicators.h
 * @brief The six panel LEDs, driven identically on both nodes.
 *
 * Each role builds an IndicatorInputs from whatever it knows and hands it
 * over once per loop; the presentation rules live here only.
 *
 * The panel has two modes. In fault, every LED is dark except the red one,
 * which blinks - an unlit panel is never ambiguous. Otherwise the LEDs report
 * link, choke and actuator state.
 */

#ifndef INDICATORS_H
#define INDICATORS_H

#include "config.h"
#include "protocol.h"

struct IndicatorInputs {
    bool          link_up;   // peer heard from recently enough to be trusted
    bool          fault;     // link lost, or failsafe tripped
    bool          choke_on;
    ActuatorState actuator;
};

/** Configure the LED pins, all off. */
void indicators_init(void);

/** Blocking power-on sweep: every LED blinks together for about two seconds. */
void indicators_boot_sequence(void);

/**
 * Record one packet of link activity. Safe to call from the ESP-NOW
 * callbacks; the flash itself is produced by indicators_update().
 */
void indicators_note_comms(void);

/** Apply @p in to the LEDs. Call on each pass of loop(). */
void indicators_update(const IndicatorInputs* in);

#endif // INDICATORS_H
