/**
 * @file main.cpp
 * @brief Wireless choke controller - entry point.
 *
 * One firmware, two roles, selected at build time by NODE_ROLE.
 *
 *   MASTER  reads the panel switches and transmits the operator's intent at
 *           10 Hz, bursting on every change.
 *   SLAVE   applies the last command it received to the servo and the
 *           actuator relays, and falls back to the safe state if the
 *           commands stop.
 *
 * Neither loop blocks. A stalled loop is caught by the task watchdog, which
 * reboots the board and so re-runs the safe-state initialisation below.
 */

#include "config.h"
#include "indicators.h"
#include "link.h"
#include "log.h"
#include "protocol.h"

#include <Arduino.h>
#include <esp_task_wdt.h>

#if NODE_ROLE == MASTER
#include "inputs.h"
#else
#include "calibration.h"
#include "failsafe.h"
#include "outputs.h"
#endif

static void supervision_init(void)
{
    // panic = true: a stalled loop reboots the board rather than being logged
    // and ignored. Coming back through setup() parks the outputs safely.
    esp_err_t err = esp_task_wdt_init(TASK_WDT_TIMEOUT_S, true);
    if (err != ESP_OK) {
        LOGE("Task watchdog init failed (%d) - loop is unsupervised", (int)err);
        return;
    }

    // The Arduino core may already have subscribed this task; that is success.
    err = esp_task_wdt_add(NULL);
    if (err != ESP_OK && err != ESP_ERR_INVALID_ARG) {
        LOGE("Task watchdog subscribe failed (%d) - loop is unsupervised", (int)err);
        return;
    }

    LOGI("Task watchdog armed, %ds", TASK_WDT_TIMEOUT_S);
}

// ==========================================================================
// Master
// ==========================================================================
#if NODE_ROLE == MASTER

static void master_setup(void)
{
    inputs_init();
    link_init();
    LOGI("Master ready");
}

static void master_loop(void)
{
    static ChokeState    s_sent_choke    = CHOKE_OFF;
    static ActuatorState s_sent_actuator = ACTUATOR_STOP;
    static bool          s_primed        = false;
    static uint32_t      s_last_tx       = 0;
    static uint32_t      s_last_status   = 0;

    const uint32_t now = millis();

    inputs_poll();
    link_task();

    const ChokeState    choke    = inputs_choke();
    const ActuatorState actuator = inputs_actuator();

    const bool changed = !s_primed || choke != s_sent_choke || actuator != s_sent_actuator;

    if (changed) {
        LOGI("Command: choke %s -> %s, actuator %s -> %s",
             choke_state_str(s_sent_choke), choke_state_str(choke),
             actuator_state_str(s_sent_actuator), actuator_state_str(actuator));
        s_sent_choke    = choke;
        s_sent_actuator = actuator;
        s_primed        = true;
        link_send_command(choke, actuator, true);
        s_last_tx = now;
    } else if ((now - s_last_tx) >= ESPNOW_HEARTBEAT_MS) {
        link_send_command(choke, actuator, false);
        s_last_tx = now;
    }

    const bool link_up = (link_since_last_rx() < LINK_TIMEOUT_MS);

    IndicatorInputs leds = {
        .link_up  = link_up,
        .fault    = !link_up,
        .choke_on = (choke == CHOKE_ON),
        .actuator = actuator,
    };
    indicators_update(&leds);

    if ((now - s_last_status) >= STATUS_LOG_INTERVAL_MS) {
        s_last_status = now;
        LOGI("choke=%s actuator=%s link=%s rejected=%lu",
             choke_state_str(choke), actuator_state_str(actuator),
             link_up ? "up" : "down", (unsigned long)link_rejected_count());
    }
}

#endif // NODE_ROLE == MASTER

// ==========================================================================
// Slave
// ==========================================================================
#if NODE_ROLE == SLAVE

static void slave_setup(void)
{
    calibration_init();

    int16_t trim_released = 0;
    int16_t trim_engaged  = 0;
    calibration_load(&trim_released, &trim_engaged);

    outputs_init();
    outputs_set_calibration(trim_released, trim_engaged);
    failsafe_init();
    link_init();

    // No waiting for the master here. The failsafe already holds the outputs
    // safe, and loop() reports "no link" on the panel until a command lands.
    LOGI("Slave ready, waiting for commands");
}

static void slave_loop(void)
{
    static uint32_t s_last_ack    = 0;
    static uint32_t s_last_status = 0;

    const uint32_t now = millis();

    link_task();

    ControlPacket cmd;
    if (link_take_command(&cmd)) {
        outputs_command_choke((ChokeState)cmd.choke);
        outputs_command_actuator((ActuatorState)cmd.actuator);
    }

    failsafe_task();
    outputs_task();

    const bool tripped = failsafe_tripped();

    if (!tripped && (now - s_last_ack) >= ESPNOW_ACK_INTERVAL_MS) {
        link_send_ack(outputs_choke_settled(), outputs_actuator());
        s_last_ack = now;
    }

    IndicatorInputs leds = {
        .link_up  = !tripped,
        .fault    = tripped,
        .choke_on = (outputs_choke_settled() == CHOKE_ON),
        .actuator = outputs_actuator(),
    };
    indicators_update(&leds);

    if ((now - s_last_status) >= STATUS_LOG_INTERVAL_MS) {
        s_last_status = now;
        LOGI("choke=%s actuator=%s failsafe=%s rejected=%lu",
             choke_state_str(outputs_choke_settled()),
             actuator_state_str(outputs_actuator()),
             tripped ? "tripped" : "clear",
             (unsigned long)link_rejected_count());
    }
}

#endif // NODE_ROLE == SLAVE

// ==========================================================================
// Arduino entry points
// ==========================================================================
void setup()
{
    Serial.begin(115200);

    LOGI("Choke controller v%s, role %s, protocol v%d",
         FIRMWARE_VERSION, (NODE_ROLE == MASTER) ? "MASTER" : "SLAVE", PROTOCOL_VERSION);

    indicators_init();
    indicators_boot_sequence();

#if NODE_ROLE == MASTER
    master_setup();
#else
    slave_setup();
#endif

    supervision_init();
}

void loop()
{
    esp_task_wdt_reset();

#if NODE_ROLE == MASTER
    master_loop();
    delay(MASTER_LOOP_PERIOD_MS);
#else
    slave_loop();
    delay(SLAVE_LOOP_PERIOD_MS);
#endif
}
