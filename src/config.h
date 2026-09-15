/**
 * @file config.h
 * @brief Compile-time configuration: pin map, timings and peer identity.
 *
 * This is the single source of truth for every hardware constant. No other
 * header defines a pin, a timeout or a PWM figure.
 *
 * Target: ESP32-D0WD-V3 DevKit (board = esp32dev)
 * NODE_ROLE is supplied by platformio.ini as -D NODE_ROLE=MASTER|SLAVE.
 */

#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>

#define FIRMWARE_VERSION "2.0.0"

// ==========================================================================
// Node role
// ==========================================================================
#define MASTER 1
#define SLAVE  2

#ifndef NODE_ROLE
#error "NODE_ROLE must be defined. Use -D NODE_ROLE=MASTER or -D NODE_ROLE=SLAVE"
#endif
#if NODE_ROLE != MASTER && NODE_ROLE != SLAVE
#error "NODE_ROLE must be either MASTER or SLAVE"
#endif

// ==========================================================================
// Indicator LEDs (identical on both boards)
// ==========================================================================
#define LED_STATUS_PIN          13  // green  - steady ON while the link is up
#define LED_CHOKE_PIN           14  // blue   - ON when the choke is engaged
#define LED_COMMS_PIN           16  // yellow - flashes on packet activity
#define LED_ACTUATOR_UP_PIN     17  // actuator commanded UP
#define LED_ACTUATOR_DOWN_PIN   18  // actuator commanded DOWN
#define LED_ERROR_PIN           21  // red    - blinks while in fault

#define LED_BOOT_BLINK_MS       250  // half-period of the power-on LED sweep
#define LED_BOOT_BLINK_CYCLES   4    // 4 cycles x 500 ms = 2 s
#define LED_ERROR_BLINK_MS      500  // half-period of the fault blink (1 Hz)
#define LED_COMMS_FLASH_MS      100  // how long the comms LED stays lit
#define LED_COMMS_EVERY_N       5    // flash on every Nth packet (1 = every one)
#define LED_FAULT_MIN_MS        3000 // minimum time a fault stays displayed

// ==========================================================================
// Master - switch inputs (all switch to GND, internal pull-ups)
// ==========================================================================
#if NODE_ROLE == MASTER
#define SW_CHOKE_PIN             2  // SPST: LOW = choke ON
#define SW_ACTUATOR_UP_PIN       4  // On-Off-On centre-off: LOW = UP
#define SW_ACTUATOR_DOWN_PIN    19  // On-Off-On centre-off: LOW = DOWN
#endif

#define DEBOUNCE_STABLE_MS      20  // a level must hold this long to be accepted

// ==========================================================================
// Slave - servo PWM and actuator relays
// ==========================================================================
#if NODE_ROLE == SLAVE
#define SERVO_PWM_PIN           25  // SG90 signal line, driven by LEDC
#define SERVO_LEDC_CHANNEL       0
#define SERVO_PWM_FREQ_HZ       50  // 20 ms period, standard RC servo
#define SERVO_PWM_RESOLUTION    10  // bits -> duty 0..1023
#define SERVO_PWM_PERIOD_US  20000  // 1 / SERVO_PWM_FREQ_HZ

#define SERVO_PULSE_RELEASED_US 1000  // choke OFF, 0 deg  - the safe position
// Measured on this servo, not assumed: 1500us landed at roughly half of 90deg,
// and a 950us swing (pulse 1950) landed ~10deg short, so this unit runs at
// about 11.9us/deg (950us / ~80deg) - coarser than the ~10.5us/deg a typical
// SG90 datasheet implies, let alone the ~5.56us/deg the original 1500us value
// assumed. 2070us is 1000 + 90*11.9, rounded. Re-verify on the bench and nudge
// again if needed, or wire up the NVS trim in calibration.cpp (currently
// unused) so this doesn't need a recompile next time.
#define SERVO_PULSE_ENGAGED_US  2070  // choke ON,  90 deg (measured estimate)
#define SERVO_PULSE_MIN_US       500  // clamp for trimmed pulse widths
#define SERVO_PULSE_MAX_US      2500
#define SERVO_TRAVEL_MS          200  // assumed time to reach a new position

#define RELAY_ACTUATOR_UP_PIN     4  // HIGH = energise UP relay
// GPIO 5 is an ESP32 strapping pin: it is pulled high by the bootloader and
// stays high for the ~200ms before setup() runs, so the DOWN relay may click
// on every reset. Move this relay to a non-strapping pin if that matters.
#define RELAY_ACTUATOR_DOWN_PIN   5  // HIGH = energise DOWN relay
#define RELAY_DEADTIME_MS        50  // both coils open for this long on reversal
#endif

// ==========================================================================
// ESP-NOW link
// ==========================================================================
#define ESPNOW_CHANNEL           1   // 2.412 GHz; both nodes are pinned here
#define ESPNOW_HEARTBEAT_MS    100   // 10 Hz master -> slave
#define ESPNOW_ACK_INTERVAL_MS 1000  // 1 Hz slave -> master
#define ESPNOW_BURST_COUNT       4   // packets sent back-to-back on a change
#define ESPNOW_BURST_GAP_MS      5   // spacing between burst packets

// The master declares the link lost after this long with no ACK from the
// slave. Longer than the slave's failsafe window so the slave always trips
// first - the actuator goes safe before the panel admits to a problem.
#define LINK_TIMEOUT_MS       5000

// The slave trips its failsafe after this long with no command from the
// master, driving the servo to SERVO_PULSE_RELEASED_US.
#define FAILSAFE_TIMEOUT_MS   2000

// Peer identity. Both boards run the same table; each talks to the other one.
#define MASTER_MAC { 0x04, 0xB2, 0x47, 0x97, 0xC3, 0x6C }
#define SLAVE_MAC  { 0x04, 0xB2, 0x47, 0x97, 0xC9, 0x64 }

// ==========================================================================
// Supervision
// ==========================================================================
// The task watchdog reboots the board if loop() stalls. A reboot re-runs
// setup(), which parks the servo at the released position.
#define TASK_WDT_TIMEOUT_S       5

#define MASTER_LOOP_PERIOD_MS    5
#define SLAVE_LOOP_PERIOD_MS     5
#define STATUS_LOG_INTERVAL_MS  10000

#endif // CONFIG_H
