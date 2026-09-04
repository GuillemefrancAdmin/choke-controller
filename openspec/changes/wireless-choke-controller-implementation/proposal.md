## Why

This project replaces mechanical control linkages and long cables with a low-latency wireless control system, enabling flexible positioning of actuators over 10–100m distances without physical constraints. The ESP-NOW peer-to-peer architecture provides sub-300ms response times suitable for real-time vehicle simulation and aircraft cockpit controls.

## What Changes

- **Master Node:** Adds a 3-position switch input reader that broadcasts choke state changes (ON/OFF/STANDBY) over ESP-NOW wireless protocol.
- **Slave Node:** Adds SG90 servo motor control via PWM actuator, receiving commands from master node and executing position changes (0°/90°) with automatic failsafe on signal loss.
- **Firmware Architecture:** Introduces compile-time node role selection (MASTER/SLAVE), interrupt-driven GPIO/ESP-NOW handling, and 2-second watchdog failsafe protection.
- **Development Environment:** Establishes PlatformIO build system with dual-target compilation, serial debug logging (115200 baud), and comprehensive verification checklist.
- **Power Supply Integration:** Specifies 12V-to-5V regulation with decoupling, soft-start, and 2A peak servo power delivery.

## Capabilities

### New Capabilities

- `esp-now-wireless-link`: Peer-to-peer unencrypted ESP-NOW MAC-layer messaging at 50 Hz heartbeat with automatic retransmit on state change; supports 10–100m range with <5% packet loss tolerance.
- `master-gpio-switch-input`: Three independent GPIO inputs (GPIO 2/3/4) with 20ms debounce, priority arbitration, and state machine for reading 3-position SP3T selector switch.
- `slave-servo-pwm-control`: 50 Hz PWM output on GPIO 5 with 1000µs (0°) and 1500µs (90°) pulse width mapping; ±20µs trim calibration for manufacturing tolerance; servo position accuracy target ±6°.
- `failsafe-loss-of-signal`: 2-second watchdog timer detecting RF link loss; automatic servo move to safe position (CHOKE_OFF/0°) on timeout; automatic recovery on packet reception.
- `system-nvm-configuration`: Non-volatile storage (NVS) for node role, MAC address pairing, PWM trim offsets, and debug log level; initialized with defaults on first boot.
- `firmware-build-infrastructure`: PlatformIO project with master/slave compile targets, ESP32-C3 board support, serial debug framework, and verified clean compilation (zero warnings).

### Modified Capabilities

*None — this is a new system with no existing capabilities modified.*

## Impact

- **New Code:** ~800 lines of C++ firmware (master GPIO polling, slave servo control, ESP-NOW communication, failsafe logic)
- **Hardware Dependencies:** ESP32-C3 SuperMini (×2), SG90 servo (×1), SP3T switch (×1), LM7805 regulator (×2), passive components (capacitors, fuses), USB-C power
- **Build Dependencies:** PlatformIO, Arduino framework, ESP-IDF v5+, Python 3.7+ (esptool)
- **Affected APIs:** ESP-NOW library, GPIO interrupt handling, PWM peripheral (LEDC), NVS memory operations
- **System Assumptions:** Trusted RF environment (private/lab use); unencrypted communication acceptable; no authentication required; failsafe timeout of 2s is safety-acceptable
