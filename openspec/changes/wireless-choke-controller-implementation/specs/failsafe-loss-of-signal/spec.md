## ADDED Requirements

### Requirement: Watchdog timer initialization
The slave node SHALL configure a hardware watchdog timer on boot with 2000ms (2-second) timeout duration. The timer SHALL be armed and run continuously. The watchdog ISR (Interrupt Service Routine) SHALL trigger if no valid ControlPacket is received within 2000ms.

#### Scenario: Watchdog timer startup
- **WHEN** slave node powers on
- **THEN** hardware watchdog timer is initialized and armed at 2000ms interval; countdown begins

### Requirement: Watchdog timer reset on packet reception
Every time the slave receives and validates a ControlPacket (9 bytes, valid state enum 0–2, correct source MAC), the watchdog timer SHALL be reset to 2000ms (countdown restarted). Invalid packets SHALL NOT reset the timer.

#### Scenario: Valid packet resets timer
- **WHEN** slave receives valid ControlPacket while watchdog is at 1500ms remaining
- **THEN** watchdog timer resets to 2000ms; countdown restarts

#### Scenario: Invalid packet does not reset timer
- **WHEN** slave receives malformed packet (8 bytes, invalid state) while watchdog is at 1500ms remaining
- **THEN** watchdog timer continues from 1500ms; does not reset

### Requirement: Loss-of-signal failsafe action
When watchdog timer expires (2000ms elapsed without valid ControlPacket), the slave SHALL immediately command servo to safe position (CHOKE_OFF, 0°, PWM duty cycle = 51). The servo SHALL move to 0° and hold. Failsafe SHALL be logged with timestamp.

#### Scenario: Timeout triggers failsafe
- **WHEN** master and slave RF link is interrupted (master powered off or out of range)
- **THEN** after 2000ms of no valid packets, slave servo automatically moves to 0° (CHOKE_OFF); failsafe_active flag is set

#### Scenario: Failsafe servo position
- **WHEN** watchdog timer expires and servo is at 90° (CHOKE_ON)
- **THEN** PWM duty cycle immediately changes to 51 (1000µs); servo moves from 90° to 0° within 200ms

### Requirement: Failsafe state machine
The slave SHALL maintain a failsafe_active boolean flag. When watchdog timeout occurs, failsafe_active is set to TRUE. When a valid ControlPacket is received from master after failsafe_active=TRUE, failsafe_active is reset to FALSE and recovery is logged. The system SHALL continue accepting and processing master commands after recovery.

#### Scenario: Failsafe activation
- **WHEN** no packets received for 2001ms
- **THEN** failsafe_active = TRUE; servo moves to 0°; serial log: "[2001ms] FAILSAFE ACTIVATED"

#### Scenario: Failsafe recovery
- **WHEN** master resumes transmission and slave receives valid ControlPacket while failsafe_active=TRUE
- **THEN** failsafe_active = FALSE; servo responds to new command; serial log: "[2050ms] FAILSAFE RECOVERED"

#### Scenario: Continuous operation through recovery
- **WHEN** failsafe_active = FALSE and master sends state=1 (CHOKE_ON)
- **THEN** servo moves to 90° and holds; responds normally to all subsequent master commands

### Requirement: Multiple failsafe cycles
The system SHALL tolerate repeated RF loss/recovery cycles. Each loss of signal > 2 seconds SHALL trigger failsafe again; each reconnection SHALL clear failsafe_active flag. No state corruption or undefined behavior is permitted.

#### Scenario: Repeated loss and recovery
- **WHEN** master RF link is interrupted (failsafe triggers), reconnects (recovery), then interrupted again
- **THEN** each cycle operates correctly: servo moves to safe position on loss, resumes control on recovery; no crashes or hangs

### Requirement: Failsafe does not interfere with normal operation
When RF signal is healthy (packets arriving >once per 2 seconds), failsafe SHALL remain inactive. Servo responds normally to all master commands. No failsafe watchdog timer shall trigger false positives due to normal RF packetization delays.

#### Scenario: Healthy RF operation
- **WHEN** master transmits ControlPacket every 20ms (50 Hz) continuously
- **THEN** slave receives all packets; watchdog timer resets every 20ms; failsafe_active remains FALSE throughout

### Requirement: Watchdog timeout accuracy
The 2000ms timeout duration SHALL be maintained to within ±50ms (1950ms–2050ms acceptable). Measurement is the elapsed time from last valid packet reception to watchdog ISR trigger.

#### Scenario: Timeout accuracy measurement
- **WHEN** last valid packet received at T=100ms; no further packets arrive
- **THEN** watchdog ISR fires at T ≈ 2100ms (within 1950–2050ms window); failsafe activated

### Requirement: Failsafe logging and diagnostics
The slave SHALL log all failsafe activation events (timestamp, reason: "no valid packet received in 2000ms") and all failsafe recovery events (timestamp, new state from resuming master). Logs SHALL include message_id and uptime_ms of resuming packet for diagnostics.

#### Scenario: Failsafe activation log
- **WHEN** watchdog timeout occurs
- **THEN** serial output: "[2000ms] [WARN] FAILSAFE: No packet received in 2s - servo moved to safe position (0°)"

#### Scenario: Failsafe recovery log
- **WHEN** master resumes and sends valid ControlPacket (state=1, message_id=500, uptime_ms=15000)
- **THEN** serial output: "[2050ms] [INFO] FAILSAFE RECOVERED: Resumed from master (state=1, msg_id=500)"

### Requirement: LED failsafe indicator (optional)
If GPIO 6 is configured as LED output, the LED SHALL blink in fast pattern (5 Hz: 100ms on, 100ms off) when failsafe_active=TRUE. LED SHALL return to slow blink (1 Hz: 500ms on, 500ms off) when failsafe_active=FALSE. LED SHALL remain off only if firmware crashes (no LED update ISR running).

#### Scenario: LED during failsafe
- **WHEN** failsafe_active = TRUE
- **THEN** GPIO 6 (LED) blinks at 5 Hz (on for 100ms, off for 100ms, repeating)

#### Scenario: LED during normal operation
- **WHEN** failsafe_active = FALSE
- **THEN** GPIO 6 (LED) blinks at 1 Hz (on for 500ms, off for 500ms, repeating)

### Requirement: Failsafe timeout is not user-adjustable in baseline
The 2000ms failsafe timeout duration SHALL be hardcoded (not tunable at compile-time in v1.0). A user or administrator SHALL NOT be able to change this timeout without recompiling firmware. This ensures consistent safety behavior across deployments.

#### Scenario: Fixed timeout enforcement
- **WHEN** firmware is compiled and deployed to slave
- **THEN** failsafe timeout is exactly 2000ms; no configuration UI to adjust it
