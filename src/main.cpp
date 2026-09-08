/**
 * @file main.cpp
 * @brief Wireless Choke Controller - Entry Point
 *
 * Compile-time NODE_ROLE branching (MASTER or SLAVE).
 */

#include "config.h"
#include "debug.h"
#include "config_nvm.h"
#include "esp_rom_sys.h"
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"

#if NODE_ROLE == MASTER
#include "gpio_master.h"
#include "esp_now_comms.h"
#elif NODE_ROLE == SLAVE
#include "servo_slave.h"
#include "esp_now_comms.h"
#include "failsafe.h"
#endif

volatile bool g_esp_now_connected = false;

void setup()
{
    // Disable brownout detector early to prevent resets during WiFi/ESP-NOW init
    REG_WRITE(RTC_CNTL_BROWN_OUT_REG, 0);

    init_debug_serial();
    Serial.begin(115200);
    delay(100);
    ets_printf("\n[BOOT] Choke Controller v%s\n", FIRMWARE_VERSION);
    ets_printf("[BOOT] Node Role: %s\n", (NODE_ROLE == MASTER) ? "MASTER" : "SLAVE");
    ets_printf("[BOOT] Board: ESP32-D0WD-V3\n");

    // Configure error LED (GPIO 21 🔴): OFF normally, blink on fault
    pinMode(ERROR_LED_GPIO, OUTPUT);
    digitalWrite(ERROR_LED_GPIO, LOW);

    // Configure comms activity LED (GPIO 16 🟡)
    pinMode(COMMS_LED_GPIO, OUTPUT);
    digitalWrite(COMMS_LED_GPIO, LOW);

    // Configure status LED (GPIO 13 🟢)
    pinMode(STATUS_LED_GPIO, OUTPUT);
    digitalWrite(STATUS_LED_GPIO, LOW);

    // Configure choke status LED (GPIO 14 🔵)
    pinMode(CHOKE_STATUS_LED_GPIO, OUTPUT);
    digitalWrite(CHOKE_STATUS_LED_GPIO, LOW);

    // Configure actuator direction LEDs (GPIO 17, 18)
    pinMode(ACTUATOR_UP_LED_GPIO, OUTPUT);
    pinMode(ACTUATOR_DOWN_LED_GPIO, OUTPUT);
    digitalWrite(ACTUATOR_UP_LED_GPIO, LOW);
    digitalWrite(ACTUATOR_DOWN_LED_GPIO, LOW);

    // ================================================================
    // LED startup sequence:
    // Phase 1 - All LEDs rapid blink for 2 seconds
    // ================================================================
    const uint8_t all_leds[] = {
        STATUS_LED_GPIO, CHOKE_STATUS_LED_GPIO, ERROR_LED_GPIO,
        COMMS_LED_GPIO, ACTUATOR_UP_LED_GPIO, ACTUATOR_DOWN_LED_GPIO
    };
    for (int i = 0; i < 4; i++) {  // 4 cycles x 500ms = 2s
        for (unsigned int j = 0; j < sizeof(all_leds); j++)
            digitalWrite(all_leds[j], HIGH);
        delay(250);
        for (unsigned int j = 0; j < sizeof(all_leds); j++)
            digitalWrite(all_leds[j], LOW);
        delay(250);
    }

    // ================================================================
    // Phase 2 - Status (🟢) + Comms (🟡) slow blink until link established
    // (Handled in loop during init phase)
    // ================================================================

    nvm_init();
    g_debug_level = LOG_LEVEL_DEBUG;

#if NODE_ROLE == MASTER
    gpio_init_master();
    esp_now_init_comms();

    ets_printf("[BOOT] Master ready immediately (transmitter)\n");
    g_esp_now_connected = true;  // Master is the sender, no waiting
#elif NODE_ROLE == SLAVE
    servo_init();
    actuator_init();
    esp_now_init_comms();
    failsafe_init();

    // Load NVS PWM calibration trims and apply to servo
    int16_t trim_off = (int16_t)nvm_read_u16(NVS_KEY_PWM_TRIM_OFF, NVS_DEFAULT_PWM_TRIM_OFF);
    int16_t trim_on  = (int16_t)nvm_read_u16(NVS_KEY_PWM_TRIM_ON, NVS_DEFAULT_PWM_TRIM_ON);
    servo_set_calibration(trim_off, trim_on);
    servo_apply_pwm_calibration();

    ets_printf("[BOOT] Slave waiting for first RF packet...\n");

    // Slave identification: wait until first packet from master
    // During this wait, keep all LEDs OFF except error LED (blinks after 2s)
    {
        unsigned long wait_start = millis();
        unsigned long error_led_toggle = 0;
        bool error_led_state = false;
        bool error_led_started = false;
        const unsigned long ERROR_BLINK_DELAY = 2000;

        while (!g_esp_now_connected) {
            // All non-error LEDs OFF during init/wait
            digitalWrite(STATUS_LED_GPIO, LOW);
            digitalWrite(CHOKE_STATUS_LED_GPIO, LOW);
            digitalWrite(COMMS_LED_GPIO, LOW);
            digitalWrite(ACTUATOR_UP_LED_GPIO, LOW);
            digitalWrite(ACTUATOR_DOWN_LED_GPIO, LOW);

            // Error LED: stay OFF for first 2s, then blink 1Hz
            if (millis() - wait_start >= ERROR_BLINK_DELAY) {
                error_led_started = true;
            }
            if (error_led_started) {
                if (millis() - error_led_toggle >= 1000) {
                    error_led_state = !error_led_state;
                    digitalWrite(ERROR_LED_GPIO, error_led_state ? HIGH : LOW);
                    error_led_toggle = millis();
                }
            } else {
                digitalWrite(ERROR_LED_GPIO, LOW);
            }

            delay(100);

            // Check for connection every 100ms
            if (g_esp_now_connected) break;

            // Log every 5s
            static unsigned long last_log = 0;
            if (millis() - last_log >= 5000) {
                last_log = millis();
                ets_printf("[BOOT] Still waiting for master... (%lus)\n", (millis() - wait_start) / 1000);
            }
        }
        // Connected - ensure error LED is OFF
        digitalWrite(ERROR_LED_GPIO, LOW);
    }
    ets_printf("[BOOT] ESP-NOW link established!\n");
#endif
}

void loop()
{
#if NODE_ROLE == MASTER
    static unsigned long last_heartbeat = 0;
    static unsigned long last_status = 0;
    ChokeState state = read_switch_state();
    ActuatorState act = read_actuator_state();

    // ================================================================
    // Error mode: link lost → all LEDs OFF except error LED (1 Hz blink)
    // Uses hysteresis: once error mode activates, stay for at least 3s
    // after reconnection to avoid rapid flickering.
    // ================================================================
    static bool error_mode_active = false;
    static unsigned long error_mode_start = 0;
    const unsigned long ERROR_MODE_CLEAR_MS = 3000;

    bool link_down = (g_last_heartbeat_ack_time == 0 ||
                      (millis() - g_last_heartbeat_ack_time) >= LINK_LOST_TIMEOUT_MS);

    if (link_down) {
        if (!error_mode_active) {
            error_mode_active = true;
            error_mode_start = millis();
        }
    } else {
        if (error_mode_active) {
            // Stay in error mode for at least 3s after reconnection
            if (millis() - error_mode_start >= ERROR_MODE_CLEAR_MS) {
                error_mode_active = false;
            }
        }
    }

    if (error_mode_active) {
        // All non-error LEDs forced OFF
        digitalWrite(STATUS_LED_GPIO, LOW);
        digitalWrite(CHOKE_STATUS_LED_GPIO, LOW);
        digitalWrite(COMMS_LED_GPIO, LOW);
        digitalWrite(ACTUATOR_UP_LED_GPIO, LOW);
        digitalWrite(ACTUATOR_DOWN_LED_GPIO, LOW);

        // Error LED blinks at 1 Hz
        static unsigned long error_led_last_toggle = 0;
        static bool error_led_state = false;
        if (millis() - error_led_last_toggle >= 1000) {
            error_led_state = !error_led_state;
            digitalWrite(ERROR_LED_GPIO, error_led_state ? HIGH : LOW);
            error_led_last_toggle = millis();
        }
    } else {
        // ================================================================
        // Normal operation
        // ================================================================
        digitalWrite(STATUS_LED_GPIO, HIGH);
        digitalWrite(ERROR_LED_GPIO, LOW);

        // Choke status LED (GPIO 14 🔵): ON when last sent state is CHOKE_ON
        digitalWrite(CHOKE_STATUS_LED_GPIO,
                     (get_last_transmitted_state() == CHOKE_ON) ? HIGH : LOW);

        // Actuator direction LEDs (GPIO 17, 18): show last commanded state
        ActuatorState last_act = get_last_transmitted_actuator();
        digitalWrite(ACTUATOR_UP_LED_GPIO, (last_act == ACTUATOR_UP) ? HIGH : LOW);
        digitalWrite(ACTUATOR_DOWN_LED_GPIO, (last_act == ACTUATOR_DOWN) ? HIGH : LOW);

        // Comms activity LED (GPIO 16 🟡): brief flash every Nth message (configurable)
        {
            static unsigned long comms_led_on_time = 0;
            static unsigned int comms_counter = 0;
            if (g_comms_activity) {
                g_comms_activity = false;
                if (++comms_counter >= COMMS_BLINK_EVERY_N) {
                    comms_counter = 0;
                    if (comms_led_on_time == 0) {
                        digitalWrite(COMMS_LED_GPIO, HIGH);
                        comms_led_on_time = millis();
                    }
                }
            }
            if (comms_led_on_time > 0 && millis() - comms_led_on_time >= 100) {
                digitalWrite(COMMS_LED_GPIO, LOW);
                comms_led_on_time = 0;
            }
        }
    }

    if (millis() - last_status >= 10000) {
        bool linked = (g_last_heartbeat_ack_time > 0 &&
                       (millis() - g_last_heartbeat_ack_time) < LINK_LOST_TIMEOUT_MS);
        ets_printf("[STAT] choke=%d, act=%d, link=%d, last_tx=%lums ago\n", state, act, linked,
                   g_last_tx_success_time ? (millis() - g_last_tx_success_time) : 0);
        last_status = millis();
    }

    // Send on state change (choke or actuator), else heartbeat
    bool choke_changed = state_has_changed(state);
    bool act_changed = actuator_has_changed(act);

    if (choke_changed || act_changed) {
        if (choke_changed)
            ets_printf("[EVENT] Choke switch -> %d\n", state);
        if (act_changed)
            ets_printf("[EVENT] Actuator -> %s\n",
                       (act == ACTUATOR_UP) ? "UP" : (act == ACTUATOR_DOWN) ? "DOWN" : "STOP");
        esp_now_send_burst(state, act);
        last_heartbeat = millis();
    } else if (millis() - last_heartbeat >= ESPNOW_HEARTBEAT_MS) {
        esp_now_send_state(state, act);
        last_heartbeat = millis();
    }

    delay(5);  // Small delay for loop stability
#elif NODE_ROLE == SLAVE
    static unsigned long last_status = 0;

    failsafe_check();
    failsafe_update_led();

    // ================================================================
    // Failsafe mode: all LEDs OFF except error LED (handled above)
    // Use snapshot to prevent ISR race condition.
    // ================================================================
    bool fs_active = failsafe_active;  // snapshot once

    if (fs_active) {
        digitalWrite(STATUS_LED_GPIO, LOW);
        digitalWrite(CHOKE_STATUS_LED_GPIO, LOW);
        digitalWrite(COMMS_LED_GPIO, LOW);
        digitalWrite(ACTUATOR_UP_LED_GPIO, LOW);
        digitalWrite(ACTUATOR_DOWN_LED_GPIO, LOW);
    } else {
        // Status LED (GPIO 13 🟢): steady ON when linked, slow blink with comms during init
        // Comms LED (GPIO 16 🟡): brief flash per RX when linked, slow blink with status during init
        {
            static unsigned long status_led_last_toggle = 0;
            static bool status_led_state = false;
            if (g_esp_now_connected) {
                digitalWrite(STATUS_LED_GPIO, HIGH);
                // Normal comms flash (handled below)
            } else {
                // Init phase: status + comms slow blink together (500ms)
                if (millis() - status_led_last_toggle >= 500) {
                    status_led_state = !status_led_state;
                    digitalWrite(STATUS_LED_GPIO, status_led_state ? HIGH : LOW);
                    digitalWrite(COMMS_LED_GPIO, status_led_state ? HIGH : LOW);
                    status_led_last_toggle = millis();
                }
            }
        }

        // Choke status LED (GPIO 14 🔵): ON when servo is at CHOKE_ON position
        digitalWrite(CHOKE_STATUS_LED_GPIO,
                     (current_servo_position == CHOKE_ON) ? HIGH : LOW);

        // Actuator direction LEDs (GPIO 17, 18): based on last received command
        uint8_t act_state = g_last_received_packet.actuator;
        digitalWrite(ACTUATOR_UP_LED_GPIO, (act_state == ACTUATOR_UP) ? HIGH : LOW);
        digitalWrite(ACTUATOR_DOWN_LED_GPIO, (act_state == ACTUATOR_DOWN) ? HIGH : LOW);

        // Comms activity LED (GPIO 16 🟡): brief flash every Nth message (configurable)
        {
            static unsigned long comms_led_on_time = 0;
            static unsigned int comms_counter = 0;
            if (g_esp_now_connected && g_comms_activity) {
                g_comms_activity = false;
                if (++comms_counter >= COMMS_BLINK_EVERY_N) {
                    comms_counter = 0;
                    if (comms_led_on_time == 0) {
                        digitalWrite(COMMS_LED_GPIO, HIGH);
                        comms_led_on_time = millis();
                    }
                }
            }
            if (comms_led_on_time > 0 && millis() - comms_led_on_time >= 100) {
                digitalWrite(COMMS_LED_GPIO, LOW);
                comms_led_on_time = 0;
            }
        }
    }

    if (millis() - last_status >= 10000) {
        ets_printf("[STAT] servo=%d, act=%d, failsafe=%d\n", current_servo_position,
                   g_last_received_packet.actuator, failsafe_active);
        last_status = millis();
    }

    // Send periodic heartbeat ACK to master (~1Hz)
    static unsigned long last_ack = 0;
    if (g_esp_now_connected && millis() - last_ack >= 1000) {
        esp_now_send_heartbeat_ack();
        last_ack = millis();
    }

    delay(10);
#endif
}