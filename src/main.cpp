/**
 * @file main.cpp
 * @brief Wireless Choke Controller - Entry Point
 *
 * Compile-time NODE_ROLE branching (MASTER or SLAVE).
 * Master: reads 3-position SP3T switch via GPIO and transmits over ESP-NOW.
 * Slave: receives ESP-NOW commands and drives SG90 servo via PWM.
 */

#include "config.h"
#include "debug.h"
#include "config_nvm.h"

#if NODE_ROLE == MASTER
#include "gpio_master.h"
#include "esp_now_comms.h"
#elif NODE_ROLE == SLAVE
#include "servo_slave.h"
#include "esp_now_comms.h"
#include "failsafe.h"
#endif

// Built-in LED detection
#define HEARTBEAT_LED_PIN  2  // Try GPIO 2 first (common on some SuperMini)
static inline void led_on()   { digitalWrite(HEARTBEAT_LED_PIN, HIGH); }
static inline void led_off()  { digitalWrite(HEARTBEAT_LED_PIN, LOW); }
static inline void led_init() { pinMode(HEARTBEAT_LED_PIN, OUTPUT); led_off(); }

void setup()
{
    init_debug_serial();

    LOGI("Choke Controller v%s", FIRMWARE_VERSION);
    LOGI("Node Role: %s", (NODE_ROLE == MASTER) ? "MASTER" : "SLAVE");

    // === LED DETECTION TEST ===
    // Try flashing known LED pins to see which one blinks
    int led_pins[] = {8, 7, 10, 3, 1};
    for (int i = 0; i < 5; i++) {
        pinMode(led_pins[i], OUTPUT);
        digitalWrite(led_pins[i], HIGH);
        delay(200);
        digitalWrite(led_pins[i], LOW);
        delay(200);
    }
    // Also try RGB_BUILTIN (NeoPixel) path
    neopixelWrite(RGB_BUILTIN, 64, 0, 0); delay(300);  // Red
    neopixelWrite(RGB_BUILTIN, 0, 64, 0); delay(300);  // Green
    neopixelWrite(RGB_BUILTIN, 0, 0, 0);               // Off
    // ==========================

    nvm_init();

    // Apply NVS configuration (force DEBUG level for development)
    g_debug_level = nvm_read_u8(NVS_KEY_DEBUG_LEVEL, NVS_DEFAULT_DEBUG_LEVEL);
    g_debug_level = LOG_LEVEL_DEBUG;  // Force max verbosity during development
    LOGI("Debug level: %d (forced DEBUG)", g_debug_level);

// Init LEDs on both roles (NeoPixel built-in LED)
#if NODE_ROLE == MASTER
    gpio_init_master();
    esp_now_init_comms();
    LOGI("Master node ready - waiting for switch input");
#elif NODE_ROLE == SLAVE

    // Load PWM calibration from NVS
    uint16_t trim_off = nvm_read_u16(NVS_KEY_PWM_TRIM_OFF, NVS_DEFAULT_PWM_TRIM_OFF);
    uint16_t trim_on  = nvm_read_u16(NVS_KEY_PWM_TRIM_ON, NVS_DEFAULT_PWM_TRIM_ON);
    servo_set_calibration((int16_t)(trim_off - PWM_PULSE_OFF),
                          (int16_t)(trim_on  - PWM_PULSE_ON));

    servo_init();
    esp_now_init_comms();
    failsafe_init();
    LOGI("Slave node ready - waiting for RF commands");
#endif
}

void loop()
{
#if NODE_ROLE == MASTER
    static unsigned long last_heartbeat = 0;
    static unsigned long led_on_time = 0;
    static unsigned long last_status_log = 0;
    ChokeState current_state = read_switch_state();

    // Master: blink LED for 500ms when heartbeat ACK received from slave
    unsigned long ack_time = g_last_heartbeat_ack_time;
    if (ack_time > led_on_time) {
        led_on();
        led_on_time = ack_time;
    }
    if (led_on_time > 0 && millis() - led_on_time >= HEARTBEAT_BLINK_MS) {
        led_off();
    }

    // Periodic status log every 10 seconds
    if (millis() - last_status_log >= 10000) {
        unsigned long time_since_ack = (g_last_heartbeat_ack_time > 0) ? (millis() - g_last_heartbeat_ack_time) : 0;
        LOGI("Status: state=%d, switch=%s, last_ack=%lums ago, msg_id=%lu",
             current_state,
             (current_state == CHOKE_ON) ? "ON" :
             (current_state == CHOKE_OFF) ? "OFF" : "STANDBY",
             time_since_ack,
             g_last_received_packet.message_id);
        last_status_log = millis();
    }

    if (state_has_changed(current_state))
    {
        LOGI("Switch changed to %s - sending burst",
             (current_state == CHOKE_ON) ? "ON" :
             (current_state == CHOKE_OFF) ? "OFF" : "STANDBY");
        esp_now_send_burst(current_state);
        last_heartbeat = millis();
    }
    else if (millis() - last_heartbeat >= ESPNOW_HEARTBEAT_MS)
    {
        esp_now_send_state(current_state);
        last_heartbeat = millis();
    }
#elif NODE_ROLE == SLAVE
    static unsigned long last_ack_time = 0;
    static unsigned long led_on_time = 0;
    static unsigned long last_status_log = 0;

    failsafe_check();
    failsafe_update_led();

    // Slave: send heartbeat ACK every 1s and blink LED for 500ms
    if (millis() - last_ack_time >= 1000) {
        LOGD("Sending heartbeat ACK to master");
        led_on();
        led_on_time = millis();
        esp_now_send_heartbeat_ack();
        last_ack_time = millis();
    }
    // Turn off LED after 500ms blink
    if (led_on_time > 0 && millis() - led_on_time >= HEARTBEAT_BLINK_MS) {
        led_off();
        led_on_time = 0;
    }

    // Periodic status log every 10 seconds
    if (millis() - last_status_log >= 10000) {
        LOGI("Status: servo=%s, failsafe=%s, last_pkt_msg=%lu, uptime=%lums",
             (current_servo_position == CHOKE_ON) ? "90°" : "0°",
             failsafe_active ? "ACTIVE" : "ok",
             g_last_received_packet.message_id,
             millis());
        last_status_log = millis();
    }

    delay(1);
#endif
}