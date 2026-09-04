/**
 * @file esp_now_comms.cpp
 * @brief ESP-NOW Wireless Communication (stub)
 *
 * Full implementation in Section 4.
 */

#include "esp_now_comms.h"
#include "config.h"

ControlPacket g_last_received_packet = {0};
volatile bool g_new_packet_received = false;
static uint32_t s_message_counter = 0;

void esp_now_init_comms(void)
{
    // Stub - full implementation in Section 4
}

bool esp_now_send_state(ChokeState state)
{
    // Stub - full implementation in Section 4
    s_message_counter++;
    return true;
}

void esp_now_reset_heartbeat(void)
{
    // Stub - full implementation in Section 4
}