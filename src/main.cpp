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

#if NODE_ROLE == MASTER
#include "gpio_master.h"
#include "esp_now_comms.h"
#elif NODE_ROLE == SLAVE
#include "servo_slave.h"
#include "esp_now_comms.h"
#include "failsafe.h"
#endif

#define HEARTBEAT_LED_PIN  8

volatile bool g_esp_now_connected = false;

void setup()
{
    init_debug_serial();
    ets_printf("\n[BOOT] Choke Controller v%s\n", FIRMWARE_VERSION);
    ets_printf("[BOOT] Node Role: %s\n", (NODE_ROLE == MASTER) ? "MASTER" : "SLAVE");

    pinMode(HEARTBEAT_LED_PIN, OUTPUT);
    digitalWrite(HEARTBEAT_LED_PIN, LOW);

    nvm_init();
    g_debug_level = LOG_LEVEL_DEBUG;

#if NODE_ROLE == MASTER
    gpio_init_master();
    esp_now_init_comms();
    ets_printf("[BOOT] Master ready immediately (transmitter)\n");
    g_esp_now_connected = true;  // Master is the sender, no waiting
#elif NODE_ROLE == SLAVE
    servo_init();
    esp_now_init_comms();
    failsafe_init();
    ets_printf("[BOOT] Slave waiting for first RF packet...\n");

    // Slave identification blinks: 5 blinks, repeat until first packet from master
    while (!g_esp_now_connected) {
        for (int i = 0; i < 5; i++) {
            digitalWrite(HEARTBEAT_LED_PIN, HIGH);
            delay(500);
            digitalWrite(HEARTBEAT_LED_PIN, LOW);
            delay(500);
            if (g_esp_now_connected) break;
        }
        if (!g_esp_now_connected) {
            delay(1000);
            ets_printf("[BOOT] Still waiting for master...\n");
        }
    }
    ets_printf("[BOOT] ESP-NOW link established!\n");
#endif

    // Quick confirmation blink
    digitalWrite(HEARTBEAT_LED_PIN, HIGH);
    delay(100);
    digitalWrite(HEARTBEAT_LED_PIN, LOW);
}

void loop()
{
#if NODE_ROLE == MASTER
    static unsigned long last_heartbeat = 0;
    static unsigned long led_on_time = 0;
    static unsigned long last_status = 0;
    ChokeState state = read_switch_state();

    // Master: blink LED when ACK received from slave
    unsigned long ack = g_last_heartbeat_ack_time;
    if (ack > led_on_time) {
        digitalWrite(HEARTBEAT_LED_PIN, HIGH);
        led_on_time = ack;
    }
    if (led_on_time > 0 && millis() - led_on_time >= 500) {
        digitalWrite(HEARTBEAT_LED_PIN, LOW);
    }

    if (millis() - last_status >= 10000) {
        ets_printf("[STAT] state=%d, ack_age=%lu\n", state,
                   g_last_heartbeat_ack_time ? (millis() - g_last_heartbeat_ack_time) : 0);
        last_status = millis();
    }

    if (state_has_changed(state)) {
        ets_printf("[EVENT] Switch -> %d\n", state);
        esp_now_send_burst(state);
        last_heartbeat = millis();
    } else if (millis() - last_heartbeat >= ESPNOW_HEARTBEAT_MS) {
        esp_now_send_state(state);
        last_heartbeat = millis();
    }
#elif NODE_ROLE == SLAVE
    static unsigned long last_ack = 0;
    static unsigned long led_on_time = 0;
    static unsigned long last_status = 0;

    failsafe_check();
    failsafe_update_led();

    if (millis() - last_ack >= 1000) {
        digitalWrite(HEARTBEAT_LED_PIN, HIGH);
        led_on_time = millis();
        esp_now_send_heartbeat_ack();
        last_ack = millis();
    }
    if (led_on_time > 0 && millis() - led_on_time >= 500) {
        digitalWrite(HEARTBEAT_LED_PIN, LOW);
        led_on_time = 0;
    }

    if (millis() - last_status >= 10000) {
        ets_printf("[STAT] servo=%d, failsafe=%d\n", current_servo_position, failsafe_active);
        last_status = millis();
    }

    delay(1);
#endif
}