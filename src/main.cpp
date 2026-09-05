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

#define HEARTBEAT_LED_PIN  8   // Built-in LED on ESP32-C3 SuperMini

// ESP-NOW connection status (set true when link is established)
volatile bool g_esp_now_connected = false;

void setup()
{
    init_debug_serial();

    LOGI("Choke Controller v%s", FIRMWARE_VERSION);
    LOGI("Node Role: %s", (NODE_ROLE == MASTER) ? "MASTER" : "SLAVE");

    pinMode(HEARTBEAT_LED_PIN, OUTPUT);
    digitalWrite(HEARTBEAT_LED_PIN, LOW);

    nvm_init();
    g_debug_level = LOG_LEVEL_DEBUG;

#if NODE_ROLE == MASTER
    gpio_init_master();
    esp_now_init_comms();
    // Master: don't set connected yet - wait for first ACK from slave
    LOGI("Master node ready - waiting for slave ACK");
#elif NODE_ROLE == SLAVE
    uint16_t trim_off = nvm_read_u16(NVS_KEY_PWM_TRIM_OFF, NVS_DEFAULT_PWM_TRIM_OFF);
    uint16_t trim_on  = nvm_read_u16(NVS_KEY_PWM_TRIM_ON, NVS_DEFAULT_PWM_TRIM_ON);
    servo_set_calibration((int16_t)(trim_off - PWM_PULSE_OFF),
                          (int16_t)(trim_on  - PWM_PULSE_ON));
    servo_init();
    esp_now_init_comms();
    failsafe_init();
    LOGI("Slave node ready - waiting for RF commands");
#endif

    // Identification blinks: 3 (master) or 5 (slave) - repeat until ESP-NOW connected
    // For slave, "connected" means first packet received from master
    int boot_blinks = (NODE_ROLE == MASTER) ? 3 : 5;
    LOGI("Waiting for ESP-NOW link...");
    while (!g_esp_now_connected) {
        for (int i = 0; i < boot_blinks; i++) {
            digitalWrite(HEARTBEAT_LED_PIN, HIGH);
            delay(500);
            digitalWrite(HEARTBEAT_LED_PIN, LOW);
            delay(500);
            if (g_esp_now_connected) break;
        }
        delay(1000);  // 1s pause between cycles
    }
    LOGI("ESP-NOW link established!");

    // One quick confirmation blink
    digitalWrite(HEARTBEAT_LED_PIN, HIGH);
    delay(100);
    digitalWrite(HEARTBEAT_LED_PIN, LOW);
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
        digitalWrite(HEARTBEAT_LED_PIN, HIGH);
        led_on_time = ack_time;
    }
    if (led_on_time > 0 && millis() - led_on_time >= 500) {
        digitalWrite(HEARTBEAT_LED_PIN, LOW);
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
        digitalWrite(HEARTBEAT_LED_PIN, HIGH);
        led_on_time = millis();
        esp_now_send_heartbeat_ack();
        last_ack_time = millis();
    }
    // Turn off LED after 500ms blink
    if (led_on_time > 0 && millis() - led_on_time >= 500) {
        digitalWrite(HEARTBEAT_LED_PIN, LOW);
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