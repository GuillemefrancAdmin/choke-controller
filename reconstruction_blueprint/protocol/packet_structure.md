# Communication Protocol: ESP-NOW Packet Structure

This document defines the exact binary structure of the data packet transmitted between the Master and Slave nodes. To reconstruct this system on any platform (e.g., Bluetooth, LoRa, or different RF protocols), the receiver must implement a parser for this specific 10-byte payload.

## 1. Packet Definition
The protocol uses a **packed, little-endian** structure to ensure minimum payload size and high reliability. Total packet size: **10 Bytes**.

### Data Structure (C/C++ representation)
```c
typedef struct __attribute__((packed)) {
    uint8_t  state;         // ChokeState: 0=OFF, 1=ON, 2=STANDBY
    uint8_t  actuator;     // ActuatorState: 0=STOP, 1=UP, 2=DOWN
    uint32_t message_id;   // Sequence counter (increments per packet)
    uint32_t uptime_ms;     // Sender system uptime (milliseconds)
} ControlPacket;
```

## 2. Field Details

| Offset (Bytes) | Field Name | Type | Description |
| :--- | :--- | :--- | :--- |
| **0** | `state` | `uint8_t` | The current position/status of the choke mechanism. Values: `0x00` (OFF), `0x01` (ON), `0x02` (STANDBY). |
| **1** | `actuator` | `uint8_t` | The requested direction for the linear actuator. Values: `0x00` (STOP), `0x01` (UP), `0x02` (DOWN). |
| **2-5** | `message_id` | `uint32_t` | A monotonically increasing 4-byte unsigned integer. Used to detect packet loss, duplicates, and ordering. |
| **6-9** | `uptime_ms` | `uint3::t` | The 4-byte uptime of the transmitting node in milliseconds. Useful for calculating latency and link freshness. |

## 3. Operational Logic (State Machine)

### Master Node Behavior (Transmitter)
1.  **Monitoring**: Continuously polls GPIO switches (Choke and Actuator).
2.  **Change Detection**: If a switch state changes:
    *   Increment `message_id`.
    *   Update `state` or `actuator` field.
    *   **Burst Transmission**: Transmit the packet immediately, then retransmit the *same* packet 3 additional times with a short delay (5ms) to overcome potential RF interference/collisions.
3.  **Heartbeat**: If no state change occurs within **100ms**, transmit a heartbeat packet containing the current `state` and `actuator` values to let the Slave know the link is still alive.

### Slave Node Behavior (Receiver)
1.  **Packet Reception**: Listens for incoming packets matching its paired Master MAC address.
2.  **Validation**:
    *   Check if packet length == 10 bytes.
    *   Verify `state` and `actuator` values are within the valid enumeration range.
3.  **Action Execution**:
    *   On valid packet: Update local variables, reset the **Failsafe Watchdog Timer**, and update physical actuators (Servo/Relay).
    *   Update LEDs to reflect new command or connection status.
4.  **Failsafe Implementation**:
    *   Start a hardware timer (Watchdog) for **2000ms**.
    *   Reset this timer every time a valid packet is received.
    *   **If Timer Expires**: Trigger Failsafe mode $\rightarrow$ move Servo to `CHOKE_OFF` position and blink the Error LED.

## 4. Endianness Note
The system assumes **Little-Endian** byte order for all multi-byte fields (`uint32_t`). Any implementation on Big-Endian architectures must perform appropriate byte-swapping during parsing.
