# Hardware Pin Mapping & GPIO Configuration

This document provides the exact mapping of microcontroller pins to the physical components of the Choke Controller system. 

**Note:** When porting to a different microcontroller (e.g., STM32, AVR, or ESP32-S3), these pin numbers must be updated to match the new hardware's available GPIOs.

## 1. Master Node Pins (Transmitter)
The Master node focuses on reading switch inputs and transmitting data via ESP-NOW.

| GPIO | Component | Type | Description |
| :--- | :--- | :--- | :--- |
| **GPIO 2** | Choke Switch | INPUT (PULLUP) | Detects choke state. LOW = ON, HIGH = OFF. |
| **GPIO 4** | Actuator UP Switch| INPUT (PULLUP) | Part of the 3-position switch. LOW = UP direction command. |
| **GPIO 19**| Actuator DOWN Switch| INPUT (PULLUP) | Part of the 3-position switch. LOW = DOWN direction command. |
| **GPIO 13**| Status LED (🟢) | OUTPUT | Indicates connection status/link established. |
| **GPIO 14**| Choke Status LED (🔵)| OUTPUT | Indicates whether the choke is currently ON or OFF. |
| **GPIO 21**| Error LED (🔴) | OUTPUT | Blinks during hardware faults or failsafe activation. |
| **GPIO 16**| Comms Activity LED (🟡)| OUTPUT | Toggles on every successful ESP-NOW TX/RX event. |
| **GPIO 17**| Actuator UP LED (⚪)| OUTPUT | Indicates if the last received command was "UP". |
| **GPIO 18**| Actuator DOWN LED (⚪)| OUTPUT | Indicates if the last received command was "DOWN". |

## 2. Slave Node Pins (Receiver/Actuator)
The Slave node focuses on receiving commands and driving physical actuators (Servo and Relays).

| GPIO | Component | Type | Description |
| :--- | :--- | :--- | :--- |
| **GPIO 5** | SG90 Servo Signal | OUTPUT (PWM)| PWM signal line for position control. |
| **GPIO 4** | Actuator Relay UP | OUTPUT | Drives the relay for the "UP" direction of the linear actuator. |
| **GPIO 5** | Actuator Relay DOWN| OUTPUT | Drives the relay for the "DOWN" direction of the linear actuator. |
| **GPIO 13**| Status LED (🟢) | OUTPUT | Indicates connection status/link established. |
| **GPIO 14**| Choke Status LED (🔵)| OUTPUT | Indicates whether the servo is at CHOKE_ON or CHOKE_OFF position. |
| **GPIO 21**| Error LED (🔴) | OUTPUT | Blinks during failsafe activation (Loss of Signal). |
| **GPIO 16**| Comms Activity LED (🟡)| OUTPUT | Toggles on every successful ESP-NOW RX event. |
| **GPIO 17**| Actuator UP LED (⚪)| OUTPUT | Indicates if the last received command was "UP". |
| **GPIO 18**| Actuator DOWN LED (⚪)| OUTPUT | Indicates if the last received command was "DOWN". |

## 3. Electrical Configuration Notes
*   **Input Pull-ups**: All switch inputs (Master) are configured with internal pull-up resistors. Switches should be wired to connect the GPIO to **GND** when closed.
*   **Logic Level**: The system operates at **3.3V logic**. Ensure all connected sensors/switches do not exceed this voltage.
*   **PWM Frequency**: The Servo motor requires a standard **50Hz (20ms period)** PWM signal.
*   **Relay Activation**: Relay outputs are active-HIGH. Ensure the relay module is compatible with 3.3V logic levels or use a level shifter/transistor if needed.
