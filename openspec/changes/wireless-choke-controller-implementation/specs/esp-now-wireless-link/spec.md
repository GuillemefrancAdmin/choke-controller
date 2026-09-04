## ADDED Requirements

### Requirement: ESP-NOW network initialization
The system SHALL initialize WiFi in Station mode (WIFI_STA) on fixed channel 1 (2.412 GHz) with modem sleep disabled. The master and slave nodes SHALL establish a peer-to-peer MAC-layer connection and exchange ControlPacket messages with zero authentication or encryption.

#### Scenario: Network startup
- **WHEN** master and slave nodes power on
- **THEN** both initialize WiFi STA mode within 100ms and enter transmission/reception ready state

### Requirement: ControlPacket structure and encoding
The system SHALL transmit control state using a 9-byte packed C structure containing: (1) uint8_t state (0=OFF, 1=ON, 2=STANDBY), (2) uint32_t message_id (sequence counter, incremented per packet), (3) uint32_t uptime_ms (sender system uptime). All fields SHALL use little-endian encoding.

#### Scenario: Packet structure validation
- **WHEN** master transmits a ControlPacket
- **THEN** slave receives exactly 9 bytes with valid state enum (0–2), incremented message_id, and current uptime

### Requirement: Master transmission schedule
The master SHALL transmit ControlPacket at 50 Hz (every 20ms) as a heartbeat when switch state is unchanged. On state change, the master SHALL transmit immediately, then retransmit 3 additional times at 5ms intervals (0ms, 5ms, 10ms, 15ms burst), then resume 50 Hz schedule.

#### Scenario: Idle heartbeat transmission
- **WHEN** switch position remains in CHOKE_OFF state for 100ms
- **THEN** master transmits 5 packets total (one every 20ms) with message_id incrementing sequentially

#### Scenario: State change with retransmit burst
- **WHEN** user changes switch from CHOKE_OFF to CHOKE_ON
- **THEN** master transmits 4 packets within 15ms window (0ms + 5ms + 10ms + 15ms) with new state, then resumes 50 Hz schedule

### Requirement: Slave reception and state update
The slave SHALL receive ControlPacket from master, validate packet length (9 bytes) and state enum (0–2), and immediately update its servo_target_state variable. Invalid packets SHALL be logged but ignored; servo position remains unchanged.

#### Scenario: Valid packet reception
- **WHEN** slave receives a 9-byte ControlPacket with state=1 (CHOKE_ON)
- **THEN** slave updates servo_target_state to 1 and schedules PWM change within next 5ms

#### Scenario: Invalid packet rejection
- **WHEN** slave receives a malformed packet (length ≠ 9 bytes or state > 2)
- **THEN** slave logs error event, ignores packet, maintains current servo position

### Requirement: Sequence counter for loss detection
The system SHALL track message_id in ControlPacket as an incremental counter (range 0x00000000–0xFFFFFFFF, wraps to 0). The slave SHALL log packet loss events when received message_id is not exactly (last_id + 1). Wraparound sequences (e.g., 0xFFFFFFFF → 0x00000000) SHALL be handled correctly.

#### Scenario: Normal sequence progression
- **WHEN** slave receives 5 consecutive packets with message_id values: 100, 101, 102, 103, 104
- **THEN** slave recognizes valid sequence with zero packet loss

#### Scenario: Packet loss detection
- **WHEN** slave receives packets with message_id: 100, 102, 104 (missing 101, 103)
- **THEN** slave logs "2 packets lost" event but continues operation (servo holds last target state)

#### Scenario: Sequence counter wraparound
- **WHEN** slave receives packet with message_id=0xFFFFFFFF followed by message_id=0x00000000
- **THEN** slave recognizes valid wraparound and logs no packet loss

### Requirement: MAC address pairing
The master SHALL be compiled with hardcoded slave MAC address; the slave SHALL be compiled with hardcoded master MAC address. The master SHALL only transmit to its configured slave MAC; the slave SHALL only accept packets from its configured master MAC. MAC addresses SHALL be stored in NVS for diagnostics.

#### Scenario: MAC address matching
- **WHEN** master (MAC AA:BB:CC:DD:EE:FF) transmits to slave (MAC 01:02:03:04:05:06)
- **THEN** slave receives packet (master MAC is configured in slave firmware)

#### Scenario: MAC address mismatch rejection
- **WHEN** a third device (MAC XX:XX:XX:XX:XX:XX) transmits a ControlPacket
- **THEN** slave ignores packet (source MAC does not match configured master MAC)

### Requirement: RF range and link quality
The system SHALL maintain reliable communication (≥95% packet success rate) at 10m line-of-sight, ≥90% at 50m LoS, and ≥85% at 100m LoS in open field with no RF interference. RF signal quality is not measured; packet loss is accepted as the primary indicator.

#### Scenario: 10-meter range test
- **WHEN** master and slave are positioned 10m apart in open field
- **THEN** 100 consecutive state-change commands result in <5% packet loss (≥95% received)

#### Scenario: 50-meter range test
- **WHEN** master and slave are positioned 50m apart in open field
- **THEN** 100 consecutive state-change commands result in <10% packet loss (≥90% received)

### Requirement: Transmit power and power settings
The master and slave SHALL transmit at maximum power (20 dBm) permitted by regional regulations. WiFi modem sleep SHALL be disabled (esp_wifi_set_ps(WIFI_PS_NONE)) to maintain constant RF presence and minimize latency.

#### Scenario: Modem sleep disabled
- **WHEN** system initializes WiFi stack
- **THEN** WiFi power save mode is set to WIFI_PS_NONE; modem remains active at all times
