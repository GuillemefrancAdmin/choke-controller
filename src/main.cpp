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

void setup()
{
    init_debug_serial();

    LOGI("Choke Controller v%s", FIRMWARE_VERSION);
    LOGI("Node Role: %s", (NODE_ROLE == MASTER) ? "MASTER" : "SLAVE");

    nvm_init();

    // Apply NVS configuration
    g_debug_level = nvm_read_u8(NVS_KEY_DEBUG_LEVEL, NVS_DEFAULT_DEBUG_LEVEL);
    LOGI("Debug level: %d", g_debug_level);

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
    ChokeState current_state = read_switch_state();

    if (state_has_changed(current_state))
    {
        esp_now_send_burst(current_state);
        last_heartbeat = millis();
    }
    else if (millis() - last_heartbeat >= ESPNOW_HEARTBEAT_MS)
    {
        esp_now_send_state(current_state);
        last_heartbeat = millis();
    }
#elif NODE_ROLE == SLAVE
    failsafe_check();
    failsafe_update_led();
    delay(1);
#endif
}