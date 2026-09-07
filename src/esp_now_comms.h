/**
 * @file esp_now_comms.h
 * @brief ESP-NOW Wireless Communication Interface
 *
 * Implements peer-to-peer ESP-NOW link between master and slave.
 * ControlPacket (9 bytes): state, message_id, uptime_ms.
 * Master: 10Hz heartbeat, 4×retransmit burst on state change.
 * Slave: receive and validate packets, trigger servo updates.
 */

#ifndef ESPNOW_COMMS_H
#define ESPNOW_COMMS_H

#include <stdint.h>
#include <stdbool.h>
#include "config.h"
#include "gpio_master.h"

// ControlPacket: 10-byte packed structure (little-endian)
typedef struct __attribute__((packed)) {
    uint8_t  state;         // ChokeState: 0=OFF, 1=ON, 2=STANDBY
    uint8_t  actuator;      // ActuatorState: 0=STOP, 1=UP, 2=DOWN
    uint32_t message_id;    // Sequence counter (increments per packet)
    uint32_t uptime_ms;     // Sender system uptime (milliseconds)
} ControlPacket;

void esp_now_init_comms(void);
bool esp_now_send_state(ChokeState state, ActuatorState actuator);
void esp_now_send_burst(ChokeState state, ActuatorState actuator);
void esp_now_send_heartbeat_ack(void);
void esp_now_reset_heartbeat(void);

extern ControlPacket g_last_received_packet;
extern volatile bool g_new_packet_received;
extern uint8_t g_master_mac[6];
extern uint8_t g_slave_mac[6];
extern volatile unsigned long g_last_heartbeat_ack_time;
extern volatile unsigned long g_last_tx_success_time;
extern volatile bool g_comms_activity;  // Set by ISR, cleared by loop

#endif // ESPNOW_COMMS_H