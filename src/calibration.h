/**
 * @file calibration.h
 * @brief Per-unit servo trim held in NVS.
 *
 * The trims are the only thing that legitimately differs between two boards
 * running the same firmware, so they are the only thing kept in flash. Pins
 * and timings belong in config.h, where they are visible in a diff.
 *
 * calibration_init() also brings up the NVS partition, which the WiFi stack
 * needs, so call it before link_init().
 */

#ifndef CALIBRATION_H
#define CALIBRATION_H

#include <stdbool.h>
#include <stdint.h>

/** Mount NVS, erasing and recreating the partition if it is unusable. */
bool calibration_init(void);

/** Read both trims, substituting 0 for any key that is absent. */
void calibration_load(int16_t* trim_released_us, int16_t* trim_engaged_us);

/** Persist both trims. */
bool calibration_save(int16_t trim_released_us, int16_t trim_engaged_us);

#endif // CALIBRATION_H
