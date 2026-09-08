/**
 * @file link.cpp
 * @brief ESP-NOW transport between the two nodes.
 */

#include "link.h"

#include "indicators.h"
#include "log.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>

#if NODE_ROLE == MASTER
static const uint8_t PEER_MAC[6]      = SLAVE_MAC;
static const PacketKind RX_KIND       = PKT_ACK;
#else
static const uint8_t PEER_MAC[6]      = MASTER_MAC;
static const PacketKind RX_KIND       = PKT_COMMAND;
#endif

// Written on the WiFi task, read from loop(). Guarded by s_mux.
static portMUX_TYPE  s_mux = portMUX_INITIALIZER_UNLOCKED;
static ControlPacket s_inbox;
static bool          s_inbox_full   = false;
static uint32_t      s_last_rx_ms   = 0;
static bool          s_ever_heard   = false;
static uint32_t      s_rejected     = 0;

static uint32_t s_tx_counter = 0;

#if NODE_ROLE == MASTER
// Pending retransmits of the frame in s_burst, spaced ESPNOW_BURST_GAP_MS apart.
static ControlPacket s_burst;
static uint8_t       s_burst_remaining = 0;
static uint32_t      s_burst_next_at   = 0;
#endif

// ==========================================================================
// Callbacks
// ==========================================================================
static void on_sent(const uint8_t* mac, esp_now_send_status_t status)
{
    (void)mac;
    if (status == ESP_NOW_SEND_SUCCESS)
        indicators_note_comms();
}

static void on_received(const uint8_t* mac, const uint8_t* data, int len)
{
    if (memcmp(mac, PEER_MAC, sizeof(PEER_MAC)) != 0)
        return;  // not our peer; silently ignored

    ControlPacket pkt;
    if (protocol_parse(data, len, RX_KIND, &pkt) != PROTO_OK) {
        portENTER_CRITICAL(&s_mux);
        s_rejected++;
        portEXIT_CRITICAL(&s_mux);
        return;
    }

    portENTER_CRITICAL(&s_mux);
    s_inbox      = pkt;
    s_inbox_full = true;
    s_last_rx_ms = millis();
    s_ever_heard = true;
    portEXIT_CRITICAL(&s_mux);

    indicators_note_comms();
}

// ==========================================================================
// Setup
// ==========================================================================
bool link_init(void)
{
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);  // modem sleep would drop frames between beacons

    if (esp_now_init() != ESP_OK) {
        LOGE("ESP-NOW init failed");
        return false;
    }

    // Both nodes pin themselves to the same channel; without this they can
    // end up on whatever channel the last WiFi association left behind.
    esp_wifi_set_channel(ESPNOW_CHANNEL, WIFI_SECOND_CHAN_NONE);

    esp_now_register_send_cb(on_sent);
    esp_now_register_recv_cb(on_received);

    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, PEER_MAC, sizeof(PEER_MAC));
    peer.channel = ESPNOW_CHANNEL;
    peer.ifidx   = WIFI_IF_STA;
    peer.encrypt = false;

    if (esp_now_add_peer(&peer) != ESP_OK) {
        LOGE("Failed to add ESP-NOW peer " MACSTR, MAC2STR(PEER_MAC));
        return false;
    }

    LOGI("ESP-NOW up on channel %d. self=%s peer=" MACSTR,
         ESPNOW_CHANNEL, WiFi.macAddress().c_str(), MAC2STR(PEER_MAC));
    return true;
}

// ==========================================================================
// Liveness
// ==========================================================================
bool link_ever_heard(void)
{
    portENTER_CRITICAL(&s_mux);
    const bool heard = s_ever_heard;
    portEXIT_CRITICAL(&s_mux);
    return heard;
}

uint32_t link_rejected_count(void)
{
    portENTER_CRITICAL(&s_mux);
    const uint32_t n = s_rejected;
    portEXIT_CRITICAL(&s_mux);
    return n;
}

uint32_t link_since_last_rx(void)
{
    portENTER_CRITICAL(&s_mux);
    const bool     heard = s_ever_heard;
    const uint32_t at    = s_last_rx_ms;
    portEXIT_CRITICAL(&s_mux);

    return heard ? (millis() - at) : UINT32_MAX;
}

// ==========================================================================
// Transmit
// ==========================================================================
static void transmit(const ControlPacket* pkt)
{
    const esp_err_t err = esp_now_send(PEER_MAC, (const uint8_t*)pkt, sizeof(*pkt));
    if (err != ESP_OK)
        LOGW("esp_now_send failed (%d)", (int)err);
}

#if NODE_ROLE == MASTER
void link_send_command(ChokeState choke, ActuatorState actuator, bool burst)
{
    ControlPacket pkt;
    protocol_build(&pkt, PKT_COMMAND, choke, actuator, s_tx_counter++);
    transmit(&pkt);

    if (burst) {
        s_burst           = pkt;
        s_burst_remaining = ESPNOW_BURST_COUNT - 1;
        s_burst_next_at   = millis() + ESPNOW_BURST_GAP_MS;
    } else {
        s_burst_remaining = 0;
    }
}
#endif

#if NODE_ROLE == SLAVE
void link_send_ack(ChokeState choke, ActuatorState actuator)
{
    ControlPacket pkt;
    protocol_build(&pkt, PKT_ACK, choke, actuator, s_tx_counter++);
    transmit(&pkt);
}

bool link_take_command(ControlPacket* out)
{
    portENTER_CRITICAL(&s_mux);
    const bool have = s_inbox_full;
    if (have) {
        *out         = s_inbox;
        s_inbox_full = false;
    }
    portEXIT_CRITICAL(&s_mux);
    return have;
}
#endif

void link_task(void)
{
#if NODE_ROLE == MASTER
    if (s_burst_remaining == 0)
        return;

    const uint32_t now = millis();
    if ((int32_t)(now - s_burst_next_at) < 0)
        return;

    // Retransmits carry a fresh sequence number so the log can tell them apart.
    protocol_build(&s_burst, PKT_COMMAND, (ChokeState)s_burst.choke,
                   (ActuatorState)s_burst.actuator, s_tx_counter++);
    transmit(&s_burst);

    s_burst_remaining--;
    s_burst_next_at = now + ESPNOW_BURST_GAP_MS;
#endif
}
