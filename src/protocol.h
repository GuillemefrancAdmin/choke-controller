/**
 * @file protocol.h
 * @brief Wire format shared by both nodes.
 *
 * The control states live here rather than in a role-specific header so that
 * neither node has to include the other's module to name them.
 *
 * A frame is 13 bytes, little-endian, and carries a version byte and a CRC-8
 * so that a corrupt frame or a half-upgraded pair is rejected rather than
 * acted on. Bump PROTOCOL_VERSION whenever this struct changes, and flash
 * both boards together.
 */

#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>
#include <stdbool.h>

#define PROTOCOL_VERSION 1

enum ChokeState : uint8_t {
    CHOKE_OFF = 0,  // choke released - the safe state
    CHOKE_ON  = 1   // choke engaged
};

enum ActuatorState : uint8_t {
    ACTUATOR_STOP = 0,  // both relays de-energised - the safe state
    ACTUATOR_UP   = 1,
    ACTUATOR_DOWN = 2
};

enum PacketKind : uint8_t {
    PKT_COMMAND = 0x01,  // master -> slave
    PKT_ACK     = 0x02   // slave  -> master
};

typedef struct __attribute__((packed)) {
    uint8_t  version;     // PROTOCOL_VERSION
    uint8_t  kind;        // PacketKind
    uint8_t  choke;       // ChokeState
    uint8_t  actuator;    // ActuatorState
    uint32_t message_id;  // per-sender sequence counter
    uint32_t uptime_ms;   // sender uptime, for diagnostics
    uint8_t  crc8;        // over the 12 preceding bytes
} ControlPacket;

static_assert(sizeof(ControlPacket) == 13, "ControlPacket must be 13 bytes on the wire");

enum ProtoResult {
    PROTO_OK = 0,
    PROTO_BAD_LENGTH,
    PROTO_BAD_CRC,
    PROTO_BAD_VERSION,
    PROTO_BAD_KIND,
    PROTO_BAD_FIELD
};

/** Fill every field of @p out, including uptime and CRC. */
void protocol_build(ControlPacket* out, PacketKind kind, ChokeState choke,
                    ActuatorState actuator, uint32_t message_id);

/**
 * Check a received buffer and, on success, copy it into @p out.
 * @param expected_kind the only PacketKind this node accepts.
 */
ProtoResult protocol_parse(const uint8_t* data, int len, PacketKind expected_kind,
                           ControlPacket* out);

/** Human-readable form of a ProtoResult, for logging. */
const char* protocol_result_str(ProtoResult r);

const char* choke_state_str(ChokeState s);
const char* actuator_state_str(ActuatorState s);

#endif // PROTOCOL_H
