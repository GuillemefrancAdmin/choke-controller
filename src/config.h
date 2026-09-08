/**
 * @file config.h
 * @brief Compile-time firmware constants for Choke Controller
 *
 * Defines FIRMWARE_VERSION, NODE_ROLE, pin mappings, and default NVS values.
 * NODE_ROLE is set via PlatformIO build flags (-D NODE_ROLE=MASTER/-D NODE_ROLE=SLAVE).
 * Target: ESP32-D0WD-V3 DevKit (board = esp32dev)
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
// Shared LED Pin Assignments (Both boards)
// ==========================================================================
// Status LED (GPIO 13 🟢): blink during init/connecting, steady ON when link established
#define STATUS_LED_GPIO         13
#define LINK_LOST_TIMEOUT_MS    5000  // 5s without ACK/link = lost → back to blink

// Choke status LED: ON when switch/servo = CHOKE_ON
#if NODE_ROLE == MASTER
#define CHOKE_STATUS_LED_GPIO   14  // 🔵 Blue
#elif NODE_ROLE == SLAVE
#define CHOKE_STATUS_LED_GPIO   14  // 🔵 Blue
#endif

// Error LED (GPIO 21 🔴): OFF during normal operation, slow blink on fault
#define ERROR_LED_GPIO          21

// Comms activity LED (GPIO 16 🟡): toggles on each TX/RX event
#define COMMS_LED_GPIO          16
// Comms LED blink rate: 1 = every packet, 5 = every 5th packet, 10 = every 10th packet
#define COMMS_BLINK_EVERY_N     5

// Direction indicator LEDs (for linear actuator)
#define ACTUATOR_UP_LED_GPIO    17    // ON when actuator moving UP
#define ACTUATOR_DOWN_LED_GPIO  18    // ON when actuator moving DOWN

// ==========================================================================
// Master Node - Switch Inputs
// ==========================================================================
#if NODE_ROLE == MASTER
// Choke on/off switch (to GND, internal pull-up)
#define GPIO_SWITCH_IN          2   // LOW=ON, HIGH=OFF

// Actuator 3-position switch: On-Off-On (UP, STOP, DOWN)
// Common to GND, internal pull-ups. STOP = both pins HIGH.
#define GPIO_ACTUATOR_UP        4   // LOW when switch thrown UP
#define GPIO_ACTUATOR_DOWN     19   // LOW when switch thrown DOWN
#endif

// ==========================================================================
// Slave Node - Servo PWM + Actuator Relay Outputs
// ==========================================================================
#if NODE_ROLE == SLAVE
#define SERVO_PWM_PIN           25  // SG90 signal line via LEDC PWM
#define PWM_FREQUENCY           50  // Hz (20ms period for standard RC servo)
#define PWM_RESOLUTION          10  // bits (0-1023, 20us granularity)

// Default PWM pulse widths (in microseconds)
#define PWM_PULSE_OFF           1000  // us - 0° position
#define PWM_PULSE_ON            1500  // us - 90° position

// Calculated duty cycles: duty = (pulse_us / 20000) * 1023
#define PWM_DUTY_OFF            51    // (1000/20000)*1023 ≈ 51.15 → 51
#define PWM_DUTY_ON             77    // (1500/20000)*1023 ≈ 76.73 → 77

// Actuator relay outputs (drive external relays via transistor or relay module)
#define ACTUATOR_RELAY_UP       4    // HIGH = activate UP relay
#define ACTUATOR_RELAY_DOWN     5    // HIGH = activate DOWN relay
#endif

// ==========================================================================
// ESP-NOW Communication Config
// ==========================================================================
#define ESPNOW_CHANNEL           1   // Fixed channel 1 (2.412 GHz)
#define ESPNOW_HEARTBEAT_MS     100  // 10 Hz heartbeat interval
#define ESPNOW_RETRANSMIT_MS     5   // 5ms between retransmits on state change
#define ESPNOW_RETRANSMIT_CNT    3   // 3 extra retransmits (4 total burst)

// ==========================================================================
// Failsafe Config (Slave)
// ==========================================================================
#define FAILSAFE_TIMEOUT_MS 2000  // 2-second loss-of-signal timeout

// ==========================================================================
// Power Supply
// ==========================================================================
#define BROWNOUT_THRESHOLD_MV 4500  // 4.5V brownout detection

#endif // CONFIG_H