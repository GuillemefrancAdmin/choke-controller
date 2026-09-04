/**
 * @file esp_now_comms.h
 * @brief ESP-NOW Wireless Communication Interface
 *
 * Full implementation in esp_now_comms.cpp.
 * @note Stub for initial compilation -- see Section 4 for full implementation.
 */

#ifndef ESPNOW_COMMS_H
#define ESPNOW_COMMS_H

#include <stdint.h>
#include <stdbool.h>
#include "gpio_master.h"  // For ChokeState enum

typedef struct __attribute__((packed)) {
    uint8_t  state;         // ChokeState: 0=OFF, 1=ON, 2=STANDBY
    uint32_t message_id;    // Sequence counter
    uint32_t uptime_ms;     // Sender uptime in milliseconds
} ControlPacket;

void esp_now_init_comms(void);
bool esp_now_send_state(ChokeState state);
void esp_now_reset_heartbeat(void);

extern ControlPacket g_last_received_packet;
extern volatile bool g_new_packet_received;

#endif // ESPNOW_COMMS_H