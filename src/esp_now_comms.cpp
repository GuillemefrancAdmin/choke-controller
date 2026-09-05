/**
 * @file esp_now_comms.cpp
 * @brief ESP-NOW Wireless Communication Implementation
 *
 * Handles ESP-NOW initialization, packet transmission (master) and
 * reception (slave). 50Hz heartbeat with 4×retransmit burst on change.
 */

#include "esp_now_comms.h"
#include "config.h"
#include "debug.h"
#include <Arduino.h>
#include <esp_now.h>
#include <WiFi.h>

#if NODE_ROLE == MASTER
#include "gpio_master.h"
#elif NODE_ROLE == SLAVE
#include "servo_slave.h"
#include "failsafe.h"
#endif

// ==========================================================================
// Global state
// ==========================================================================
ControlPacket g_last_received_packet = {0};
volatile bool g_new_packet_received = false;
uint8_t g_master_mac[6] = {0x10, 0x00, 0x3B, 0xD7, 0xAF, 0x68};
uint8_t g_slave_mac[6]  = {0x7C, 0x2C, 0x67, 0xD2, 0xEA, 0xD4};

static uint32_t s_message_counter = 0;

// Master heartbeat tracking (time of last ACK from slave)
volatile unsigned long g_last_heartbeat_ack_time = 0;

// ==========================================================================
// Peer MAC selection
// ==========================================================================
static uint8_t* get_peer_mac(void)
{
#if NODE_ROLE == MASTER
    return g_slave_mac;
#else
    return g_master_mac;
#endif
}

// ==========================================================================
// ESP-NOW Send Callback
// ==========================================================================
static void on_send_callback(const uint8_t* mac_addr, esp_now_send_status_t status)
{
    if (status == ESP_NOW_SEND_SUCCESS) {
        LOGD("ESP-NOW TX success to " MACSTR, MAC2STR(mac_addr));
    } else {
        LOGW("ESP-NOW TX fail to " MACSTR, MAC2STR(mac_addr));
    }
}

// ==========================================================================
// ESP-NOW Receive Callback (Slave)
// ==========================================================================
static void on_receive_callback(const uint8_t* mac, const uint8_t* data, int len)
{
    // Validate length
    if (len != sizeof(ControlPacket)) {
        LOGW("ESP-NOW RX: invalid length %d (expected %d)", len, sizeof(ControlPacket));
        return;
    }

    // Validate source MAC (only accept from paired peer)
    uint8_t* expected_mac = (NODE_ROLE == MASTER) ? g_slave_mac : g_master_mac;
    if (memcmp(mac, expected_mac, 6) != 0) {
        LOGD("ESP-NOW RX: ignored packet from unknown MAC " MACSTR, MAC2STR(mac));
        return;
    }

    // Parse packet
    ControlPacket* pkt = (ControlPacket*)data;

    // Validate state enum
    if (pkt->state > STANDBY) {
        LOGW("ESP-NOW RX: invalid state %d - ignored", pkt->state);
        return;
    }

    // Copy to global
    memcpy(&g_last_received_packet, pkt, sizeof(ControlPacket));
    g_new_packet_received = true;

    // Sequence tracking
    static uint32_t last_msg_id = 0;
    static bool first_packet = true;
    if (!first_packet) {
        uint32_t expected = (last_msg_id == 0xFFFFFFFF) ? 0 : last_msg_id + 1;
        if (pkt->message_id != expected) {
            uint32_t lost = (pkt->message_id > expected)
                ? (pkt->message_id - expected)
                : (0xFFFFFFFF - expected + pkt->message_id + 1);
            LOGW("Packet loss: %lu packets lost (msg %lu -> %lu)",
                 lost, last_msg_id, pkt->message_id);
        }
    }
    first_packet = false;
    last_msg_id = pkt->message_id;

    LOGD("ESP-NOW RX: state=%d msg=%lu uptime=%lu",
         pkt->state, pkt->message_id, pkt->uptime_ms);

    // Master: track heartbeat ACK from slave, mark connected
#if NODE_ROLE == MASTER
    extern volatile bool g_esp_now_connected;
    g_esp_now_connected = true;
    g_last_heartbeat_ack_time = millis();
#endif

    // Slave: update servo, reset failsafe, mark connected
#if NODE_ROLE == SLAVE
    extern volatile bool g_esp_now_connected;
    g_esp_now_connected = true;
    servo_update_from_packet((ChokeState)pkt->state);
    failsafe_reset();
#endif
}

// ==========================================================================
// WiFi & ESP-NOW Initialization
// ==========================================================================
void esp_now_init_comms(void)
{
    LOGI("Initializing ESP-NOW on channel %d...", ESPNOW_CHANNEL);

    // Set WiFi to STA mode
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);  // Modem sleep disabled for low latency

    // Initialize ESP-NOW
    if (esp_now_init() != ESP_OK) {
        LOGE("ESP-NOW init failed");
        return;
    }
    LOGI("ESP-NOW initialized. MAC: %s", WiFi.macAddress().c_str());

    // Register callbacks
    esp_now_register_send_cb(on_send_callback);
    esp_now_register_recv_cb(on_receive_callback);

    // Add peer
    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, get_peer_mac(), 6);
    peer.channel = ESPNOW_CHANNEL;
    peer.ifidx   = WIFI_IF_STA;
    peer.encrypt = false;

    if (esp_now_add_peer(&peer) != ESP_OK) {
        LOGE("Failed to add ESP-NOW peer");
        return;
    }

    LOGI("ESP-NOW peer added: " MACSTR, MAC2STR(peer.peer_addr));
    LOGI("ESP-NOW ready");
}

// ==========================================================================
// Send Functions (Master only)
// ==========================================================================
bool esp_now_send_state(ChokeState state)
{
    ControlPacket pkt;
    pkt.state     = (uint8_t)state;
    pkt.message_id = s_message_counter++;
    pkt.uptime_ms  = millis();

    esp_err_t result = esp_now_send(get_peer_mac(), (uint8_t*)&pkt, sizeof(pkt));
    return (result == ESP_OK);
}

void esp_now_send_burst(ChokeState state)
{
    // Send initial packet + retransmits
    for (int i = 0; i <= ESPNOW_RETRANSMIT_CNT; i++) {
        esp_now_send_state(state);
        delay(ESPNOW_RETRANSMIT_MS);
    }
}

void esp_now_reset_heartbeat(void)
{
    // Reset the heartbeat timer
    // Handled externally in main loop by tracking last_heartbeat time
}
// ==========================================================================
// Heartbeat ACK (Slave sends to Master every ~1s)
// ==========================================================================
void esp_now_send_heartbeat_ack(void)
{
    ControlPacket pkt;
    pkt.state     = (uint8_t)CHOKE_OFF;
    pkt.message_id = s_message_counter++;
    pkt.uptime_ms  = millis();

    esp_now_send(get_peer_mac(), (uint8_t*)&pkt, sizeof(pkt));
}