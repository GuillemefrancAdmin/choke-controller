## ADDED Requirements

### Requirement: ESP-NOW network initialization
The system SHALL initialize WiFi in station mode (`WIFI_STA`) with modem sleep disabled, pin itself to `ESPNOW_CHANNEL` (channel 1, 2.412 GHz) via `esp_wifi_set_channel()`, and register the paired peer on the STA interface with encryption disabled. Both nodes SHALL pin the channel explicitly rather than inheriting whatever channel a previous association left behind.

#### Scenario: Network startup
- **WHEN** a node powers on and `link_init()` runs
- **THEN** WiFi enters STA mode, the channel is pinned to 1, the peer is registered, and the node's own MAC and its peer's MAC are logged

#### Scenario: Initialization failure is reported
- **WHEN** `esp_now_init()` or `esp_now_add_peer()` fails
- **THEN** the failure is logged at ERROR level and `link_init()` returns false rather than continuing silently

### Requirement: ControlPacket structure and encoding
The system SHALL exchange control state as a 13-byte packed structure, little-endian, containing in order: `version` (uint8), `kind` (uint8), `choke` (uint8), `actuator` (uint8), `message_id` (uint32), `uptime_ms` (uint32), `crc8` (uint8). The build SHALL fail if this structure is ever not 13 bytes.

#### Scenario: Packet size is enforced at compile time
- **WHEN** a field is added, removed or reordered such that the structure is no longer 13 bytes
- **THEN** the `static_assert` in `protocol.h` fails the build

#### Scenario: Packet construction
- **WHEN** a node calls `protocol_build()`
- **THEN** `version` is set to `PROTOCOL_VERSION`, `uptime_ms` to the current `millis()`, and `crc8` to the CRC-8/SMBUS of the preceding 12 bytes

### Requirement: Frame acceptance rules
A received frame SHALL be acted on only if all of the following hold: the source MAC equals the configured peer, the length is exactly 13 bytes, the CRC-8 matches, `version` equals `PROTOCOL_VERSION`, `kind` equals the kind this node expects, and `choke` and `actuator` are within their enum ranges. A frame failing any check after the MAC filter SHALL increment a rejection counter and SHALL NOT be acted on.

#### Scenario: Valid command accepted
- **WHEN** the slave receives a 13-byte frame from the master MAC with a correct CRC, `version` 1, `kind` `PKT_COMMAND`, and in-range fields
- **THEN** the frame is placed in the mailbox, the receive timestamp is updated, and the loop applies it

#### Scenario: Corrupt frame rejected
- **WHEN** a frame arrives from the paired MAC whose CRC does not match its contents
- **THEN** the rejection counter increments, the receive timestamp is NOT updated, and no output changes

#### Scenario: Protocol version mismatch rejected
- **WHEN** a frame arrives carrying a `version` other than `PROTOCOL_VERSION`
- **THEN** the frame is rejected and counted, so a half-upgraded pair fails visibly rather than misreading fields

#### Scenario: Wrong-direction frame rejected
- **WHEN** a node receives a frame whose `kind` is the one it transmits rather than the one it expects
- **THEN** the frame is rejected and counted

#### Scenario: Non-peer frame ignored
- **WHEN** a frame arrives from any MAC other than the configured peer
- **THEN** it is discarded without being counted as a rejection, since it was never addressed to this pairing

### Requirement: Receive callback performs no actuation
The ESP-NOW receive callback runs on the WiFi task. It SHALL validate the frame, copy it into a single-slot mailbox under a spinlock, record the receive timestamp, and return. It SHALL NOT drive any output, call any blocking function, or invoke any delay.

#### Scenario: Callback remains non-blocking
- **WHEN** a command frame arrives that changes the choke state
- **THEN** the callback stores it and returns; the servo is driven later from the main loop

#### Scenario: Newest command supersedes an undrained one
- **WHEN** two command frames arrive between two passes of the main loop
- **THEN** the loop applies only the newer of the two, since this is state transfer rather than a message queue

### Requirement: Master transmission schedule
The master SHALL transmit a `PKT_COMMAND` frame every `ESPNOW_HEARTBEAT_MS` (100 ms) while its switch state is unchanged. On a change it SHALL transmit immediately and queue `ESPNOW_BURST_COUNT - 1` retransmits released at `ESPNOW_BURST_GAP_MS` (5 ms) spacing. The burst SHALL be released from the main loop and SHALL NOT block it.

#### Scenario: Idle heartbeat
- **WHEN** the switches are untouched for one second
- **THEN** the master transmits approximately ten command frames with sequentially incrementing `message_id`

#### Scenario: State change burst
- **WHEN** the operator moves the choke toggle
- **THEN** the master transmits four frames carrying the new state over roughly 15 ms, without the main loop stalling

#### Scenario: Change during an in-flight burst
- **WHEN** the switch changes again while retransmits are still queued
- **THEN** the queued burst is replaced by a new burst carrying the newer state

### Requirement: Slave acknowledgement
The slave SHALL transmit a `PKT_ACK` frame every `ESPNOW_ACK_INTERVAL_MS` (1000 ms) carrying its settled choke position and applied actuator state. It SHALL withhold acknowledgements while its failsafe is tripped.

#### Scenario: Acknowledgement while under command
- **WHEN** the slave is receiving commands normally
- **THEN** it transmits one acknowledgement per second, and the master reports the link as up

#### Scenario: Acknowledgement withheld in failsafe
- **WHEN** the slave's failsafe is tripped
- **THEN** it sends no acknowledgements, so the master reports the link as down whenever the slave is not actually under command

### Requirement: Link liveness from a single timestamp
Both nodes SHALL express liveness as the elapsed time since the last accepted frame, exposed by `link_since_last_rx()`, returning `UINT32_MAX` before any frame has been accepted. The master SHALL compare it against `LINK_TIMEOUT_MS` (5 s) and the slave against `FAILSAFE_TIMEOUT_MS` (2 s). There SHALL be no second timer tracking the same condition.

#### Scenario: Slave trips before the master reports a fault
- **WHEN** the link is interrupted
- **THEN** the slave's outputs go safe at 2 s and the master's panel shows a fault at 5 s, so a panel fault always reports a condition the slave has already acted on

#### Scenario: No frame yet received
- **WHEN** a node has never accepted a frame since boot
- **THEN** `link_since_last_rx()` reports `UINT32_MAX` and the node presents as link-down

### Requirement: MAC address pairing
Peer MAC addresses SHALL be compile-time constants in `config.h` (`MASTER_MAC`, `SLAVE_MAC`). Each node SHALL transmit only to its peer and accept only from its peer. Each node SHALL log its own MAC at boot so a board can be identified without disassembly.

#### Scenario: Correct pairing
- **WHEN** both boards are flashed with roles matching their actual MACs
- **THEN** frames are exchanged and both nodes report the link as up

#### Scenario: Roles flashed to the wrong boards
- **WHEN** each board is flashed with the role belonging to the other
- **THEN** both boot cleanly, both blink correctly, and neither ever links — identified by comparing the boot-logged MACs against `config.h`

### Requirement: Rejection counter reporting
Each node SHALL count frames received from its paired peer that failed validation, and SHALL report the running total in its periodic status line.

#### Scenario: Healthy link
- **WHEN** the link is operating normally at close range
- **THEN** the status line reports `rejected=0`

#### Scenario: Mismatched firmware
- **WHEN** the two boards run different `PROTOCOL_VERSION` values
- **THEN** the rejection counter climbs steadily while the link never comes up, distinguishing this from a range or pairing problem
