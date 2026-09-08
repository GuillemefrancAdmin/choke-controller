/**
 * @file protocol.cpp
 * @brief Wire format encode, decode and validation.
 */

#include "protocol.h"

#include <Arduino.h>
#include <string.h>

// CRC-8, polynomial 0x07 (CRC-8/SMBUS), initial value 0x00.
static uint8_t crc8(const uint8_t* data, size_t len)
{
    uint8_t crc = 0x00;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8; bit++)
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
    }
    return crc;
}

// The CRC covers every byte of the frame except the trailing CRC itself.
static const size_t CRC_COVERED_BYTES = sizeof(ControlPacket) - 1;

void protocol_build(ControlPacket* out, PacketKind kind, ChokeState choke,
                    ActuatorState actuator, uint32_t message_id)
{
    out->version    = PROTOCOL_VERSION;
    out->kind       = (uint8_t)kind;
    out->choke      = (uint8_t)choke;
    out->actuator   = (uint8_t)actuator;
    out->message_id = message_id;
    out->uptime_ms  = millis();
    out->crc8       = crc8((const uint8_t*)out, CRC_COVERED_BYTES);
}

ProtoResult protocol_parse(const uint8_t* data, int len, PacketKind expected_kind,
                           ControlPacket* out)
{
    if (len != (int)sizeof(ControlPacket))
        return PROTO_BAD_LENGTH;

    ControlPacket pkt;
    memcpy(&pkt, data, sizeof(pkt));

    if (pkt.crc8 != crc8((const uint8_t*)&pkt, CRC_COVERED_BYTES))
        return PROTO_BAD_CRC;
    if (pkt.version != PROTOCOL_VERSION)
        return PROTO_BAD_VERSION;
    if (pkt.kind != (uint8_t)expected_kind)
        return PROTO_BAD_KIND;
    if (pkt.choke > CHOKE_ON || pkt.actuator > ACTUATOR_DOWN)
        return PROTO_BAD_FIELD;

    *out = pkt;
    return PROTO_OK;
}

const char* protocol_result_str(ProtoResult r)
{
    switch (r) {
        case PROTO_OK:          return "ok";
        case PROTO_BAD_LENGTH:  return "bad length";
        case PROTO_BAD_CRC:     return "bad CRC";
        case PROTO_BAD_VERSION: return "version mismatch";
        case PROTO_BAD_KIND:    return "unexpected kind";
        case PROTO_BAD_FIELD:   return "field out of range";
    }
    return "unknown";
}

const char* choke_state_str(ChokeState s)
{
    return (s == CHOKE_ON) ? "ON" : "OFF";
}

const char* actuator_state_str(ActuatorState s)
{
    switch (s) {
        case ACTUATOR_UP:   return "UP";
        case ACTUATOR_DOWN: return "DOWN";
        case ACTUATOR_STOP: return "STOP";
    }
    return "?";
}
