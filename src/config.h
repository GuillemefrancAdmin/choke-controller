/**
 * @file config.h
 * @brief Compile-time firmware constants for Choke Controller
 *
 * Defines FIRMWARE_VERSION, NODE_ROLE, pin mappings, and default NVS values.
 * NODE_ROLE is set via PlatformIO build flags (-D NODE_ROLE=MASTER/-D NODE_ROLE=SLAVE).
 */

#ifndef CONFIG_H
#define CONFIG_H

// ==========================================================================
// Firmware Version
// ==========================================================================
#define FIRMWARE_VERSION "1.0.0"

// ==========================================================================
// Node Role (set via compile-time -D flag from platformio.ini)
// ==========================================================================
#define MASTER 1
#define SLAVE  2

#ifndef NODE_ROLE
#error "NODE_ROLE must be defined. Use -D NODE_ROLE=MASTER or -D NODE_ROLE=SLAVE"
#endif

// ==========================================================================
// Common Pin Mappings
// ==========================================================================
#define HEARTBEAT_LED_GPIO  8   // Built-in LED on ESP32-C3 SuperMini
#define FAILSAFE_LED_GPIO   6   // Slave failsafe LED (optional, needs external LED)

// Visible blink duration for heartbeat LED (milliseconds)
#define HEARTBEAT_BLINK_MS  200

// ==========================================================================
// Master Node - GPIO Pin Mappings
// ==========================================================================
#if NODE_ROLE == MASTER
#define GPIO_CHOKE_ON     2   // SP3T Throw 1: CHOKE_ON  (internal pull-up)
#define GPIO_CHOKE_OFF    3   // SP3T Throw 2: CHOKE_OFF (internal pull-up)
#define GPIO_STANDBY      4   // SP3T Throw 3: STANDBY   (internal pull-up)

// Priority order: GPIO 2 > GPIO 3 > GPIO 4 (lower number = higher priority)
#define GPIO_PRIORITY_1   GPIO_CHOKE_ON
#define GPIO_PRIORITY_2   GPIO_CHOKE_OFF
#define GPIO_PRIORITY_3   GPIO_STANDBY
#endif

// ==========================================================================
// Slave Node - Servo PWM Config
// ==========================================================================
#if NODE_ROLE == SLAVE
#define PWM_PIN           5   // SG90 servo signal line
#define PWM_FREQUENCY     50  // Hz (20ms period for standard RC servo)
#define PWM_RESOLUTION    10  // bits (0-1023, 20us granularity)

// Default PWM pulse widths (in microseconds)
#define PWM_PULSE_OFF     1000  // us - 0° position
#define PWM_PULSE_ON      1500  // us - 90° position

// Calculated duty cycles: duty = (pulse_us / 20000) * 1023
#define PWM_DUTY_OFF      51    // (1000/20000)*1023 ≈ 51.15 → 51
#define PWM_DUTY_ON       77    // (1500/20000)*1023 ≈ 76.73 → 77
#endif

// ==========================================================================
// ESP-NOW Communication Config
// ==========================================================================
#define ESPNOW_CHANNEL        1   // Fixed channel 1 (2.412 GHz)
#define ESPNOW_HEARTBEAT_MS   20  // 50 Hz heartbeat interval
#define ESPNOW_RETRANSMIT_MS  5   // 5ms between retransmits on state change
#define ESPNOW_RETRANSMIT_CNT 3   // 3 extra retransmits (4 total burst)

// ==========================================================================
// Failsafe Config
// ==========================================================================
#define FAILSAFE_TIMEOUT_MS 2000  // 2-second loss-of-signal timeout

// ==========================================================================
// Power Supply
// ==========================================================================
#define BROWNOUT_THRESHOLD_MV 4500  // 4.5V brownout detection

#endif // CONFIG_H