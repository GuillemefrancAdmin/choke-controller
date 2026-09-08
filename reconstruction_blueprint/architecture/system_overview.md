# System Overview: Wireless Choke Controller

## Project Purpose
The Wireless Choke Controller is a dual-node system designed to remotely control a choke mechanism and a linear actuator using wireless communication. One node (MASTER) acts as the user interface/controller, while the other node (SLAVE) acts as the actuator driver.

## System Architecture
The system follows a **Master-Slave architecture** utilizing the **ESP-NOW** protocol for low-latency, peer-to-peer wireless communication between two ESP32 microcontrollers.

### 1. Master Node (Transmitter)
*   **Role**: Acts as the command source. It monitors physical switches and transmits instructions to the Slave.
*   **Inputs**:
    *   Choke Switch: A simple on/off switch.
    CRITICAL: Detects whether the choke should be ON or OFF.
    *   Actuator Switch: A 3-position switch (UP, STOP, DOWN).
    Detects movement commands for the linear actuator.
*   **Outputs**:
    *   ESP-NOW Radio: Transmits `ControlPacket` packets containing the current state.
    *   Status LEDs: Visual indicators for choke status and communication activity.
*   /Logic/:
    *   Uses software debouncing for all switch inputs.
    *   Implements a **burst retransmission strategy**: When a state change is detected, it sends multiple consecutive packets to ensure delivery in noisy RF environments.
    *   Sends periodic heartbeats (10Hz) even when no state change occurs to maintain the link and allow the Slave's failsafe to reset.

### 2. Slave Node (Receiver/Actuator)
*   **Role**: Acts as the execution unit. It receives commands from the Master and drives physical hardware.
*   **Inputs**:
    *   ESP-NOW Radio: Receives `ControlPacket` packets from the Master.
*   **Outputs**:
    *   Servo Motor (SG90): Controlled via PWM to set the choke position (0° or 90°).
    *   Linear Actuator Relays: Two relays controlled via GPIO to move the actuator UP, DOWN, or STOP.
    *   Status LEDs: Visual indicators for connection status, error/failsafe state, and actuator direction.
*   **Critical Features**:
    *   **Failsafe Watchdog**: A hardware timer-based watchdog monitors the arrival of packets. If no valid packet is received within 2 seconds (Loss of Signal), the system automatically moves the servo to a "safe" position (`CHOKE_OFF`).
    *   **PWM Calibration**: Uses Non-Volatile Storage (NVS) to store and apply microsecond-level pulse width trims for consistent servo positioning across different units.

## Communication Protocol: ESP-NOW
The nodes communicate using the ESP-NOW protocol, which allows for connectionless transmission without the overhead of WiFi handshakes. 

*   **Frequency/Channel**: Both nodes are locked to a fixed WiFi channel (e.g., Channel 1) to ensure they can find each other.
*   **Packet Structure**: A packed 10-byte structure containing:
    *   `state`: Choke status (OFF, ON, STANDBY).
    *   `actuator`: Actuator direction (STOP, UP, DOWN).
    *   `message_id`: A sequence counter to track packets and identify duplicates/lost messages.
    *   `uptime_ms`: Timestamp from the sender for synchronization and latency tracking.

## Error Handling & Safety
*   **Link Loss**: Handled by the Slave's watchdog (moves servo to safe position).
*   **Brownout Protection**: Software-level prevention of resets during high-current events (like relay or motor activation) where possible, and hardware-level monitoring.
*   **Data Integrity**: Packet length validation and MAC address filtering ensure only authorized nodes can command the actuators.
