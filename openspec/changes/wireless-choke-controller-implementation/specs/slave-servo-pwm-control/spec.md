## ADDED Requirements

### Requirement: PWM initialization and frequency
The slave node SHALL configure GPIO 5 as a PWM output using the ESP32-C3 LEDC peripheral in PWM mode. The PWM frequency SHALL be set to 50 Hz (20ms period). The resolution SHALL be 10-bit (0–1023 counts), providing 20µs granularity for pulse width control.

#### Scenario: PWM startup
- **WHEN** slave node boots
- **THEN** GPIO 5 is configured as PWM output (LEDC channel), frequency set to 50 Hz, duty cycle initialized to neutral (1500µs = 7.5%)

### Requirement: Servo position mapping
The slave SHALL map servo positions using standard RC servo pulse width specification: 1000µs (0°), 1500µs (90°). The mapping SHALL be implemented as PWM duty cycle calculation: duty = (pulse_width_us / 20000) × 1023. For 1000µs: duty = 51 (4.98%); for 1500µs: duty = 77 (7.52%).

#### Scenario: CHOKE_OFF position
- **WHEN** slave receives ControlPacket with state=0 (CHOKE_OFF)
- **THEN** PWM duty cycle is set to 51 (1000µs); servo moves to 0° and holds position

#### Scenario: CHOKE_ON position
- **WHEN** slave receives ControlPacket with state=1 (CHOKE_ON)
- **THEN** PWM duty cycle is set to 77 (1500µs); servo moves to 90° and holds position

#### Scenario: STANDBY position
- **WHEN** slave receives ControlPacket with state=2 (STANDBY)
- **THEN** PWM duty cycle is set to 51 (1000µs); servo moves to 0°; system logs STANDBY mode active

### Requirement: PWM accuracy and jitter
The PWM signal SHALL maintain ±50µs pulse width accuracy over 100 consecutive cycles. Cycle-to-cycle jitter SHALL be <10µs (measured as peak-to-peak deviation). Frequency stability SHALL remain within ±2% of 50 Hz (49 Hz–51 Hz).

#### Scenario: Pulse width accuracy test
- **WHEN** oscilloscope measures GPIO 5 PWM at 1500µs setting over 100 cycles
- **THEN** mean pulse width is 1500µs ±50µs; no cycle exceeds ±60µs

#### Scenario: Jitter measurement
- **WHEN** oscilloscope measures cycle-to-cycle pulse width variation
- **THEN** maximum peak-to-peak jitter is <10µs across 100 cycles

### Requirement: Servo position accuracy and repeatability
The servo position (measured mechanically) SHALL be accurate to ±6° from target: 0° measurement ranges 0°–6°, 90° measurement ranges 84°–96°. Repeatability across 10 consecutive commands to the same position SHALL be ±2° standard deviation.

#### Scenario: Position accuracy at 0°
- **WHEN** PWM duty cycle set to 51 (1000µs) and servo allowed 200ms to settle
- **THEN** mechanical measurement (protractor) reads 0°±6° (acceptance range: 0°–6°)

#### Scenario: Position accuracy at 90°
- **WHEN** PWM duty cycle set to 77 (1500µs) and servo allowed 200ms to settle
- **THEN** mechanical measurement reads 90°±6° (acceptance range: 84°–96°)

#### Scenario: Repeatability test
- **WHEN** PWM state alternated between 0° and 90° ten times, each held 200ms
- **THEN** all 10 measurements of each position fall within ±2° of mean (e.g., all 0° reads 1°–3° or all 2°–4°)

### Requirement: Movement speed and slew rate
The servo speed (as specified by SG90 datasheet) is approximately 0.12 seconds per 60°, equivalent to 500°/second. Time to move from 0° to 90° SHALL be 150–200ms (90° travel at 500°/sec = 180ms nominal). Settling time (reaching stable position) SHALL be <100ms after reaching target. Total transition time (PWM command to stable position) SHALL be <300ms.

#### Scenario: 0° to 90° movement time
- **WHEN** PWM duty cycle changed from 51 to 77 (0°→90° command)
- **THEN** servo horn visibly begins movement within 5ms; reaches target position within 200ms; settles within additional 100ms

#### Scenario: Quick successive commands
- **WHEN** master sends alternating 0°/90° commands every 500ms for 5 cycles
- **THEN** servo responds to each command within 300ms; no apparent lag or hunting behavior

### Requirement: PWM calibration and trim
The system SHALL support ±20µs pulse width trim adjustments via firmware constants PWM_PULSE_CHOKE_OFF and PWM_PULSE_CHOKE_ON (default 1000µs and 1500µs). Trim values SHALL be adjustable at compile-time (C++ #define) or runtime (NVS storage). Trim adjustment SHALL NOT exceed ±50µs from nominal (range: 950–1550µs valid).

#### Scenario: Servo manufacturing tolerance
- **WHEN** a production servo reads 92° instead of 90° at 1500µs pulse (2° manufacturing error)
- **THEN** firmware trim constant is adjusted to PWM_PULSE_CHOKE_ON = 1510µs; recompiled and flashed; servo now reads 90°±6°

#### Scenario: NVS trim storage
- **WHEN** user measures servo position offset and logs new trim value to NVS via debug command
- **THEN** firmware reads NVS on startup; applies trim; servo positions correctly on next command

### Requirement: Servo connection and power
The SG90 servo signal line (yellow wire) SHALL connect to GPIO 5 PWM output via an optional RC filter (10kΩ resistor + 10µF capacitor, τ ≈ 100ms). The servo VCC (red wire) SHALL be powered from regulated 5V power bus. The servo GND (brown wire) SHALL be connected to common ground. Servo peak current draw (500mA stall) SHALL be supplied by the 2A voltage regulator.

#### Scenario: Servo signal connection
- **WHEN** servo signal line connected to GPIO 5 through RC filter
- **THEN** PWM signal is smoothed and servo responds to commands without glitching

#### Scenario: Servo power delivery
- **WHEN** servo draws 500mA during stall condition
- **THEN** 2A LM7805 regulator output remains ≥4.5V (within operating spec); servo continues holding torque; no thermal shutdown

### Requirement: Servo holding and stall characteristics
When servo reaches target position, it SHALL hold that position against external load up to its torque specification (1.8 kgf·cm ≈ 0.176 N·m). If mechanically jammed beyond torque limit, servo stall current SHALL be <650mA @ 5V (500mA typical), causing power supply voltage sag to ~4.5V. Servo internal thermal protection SHALL prevent damage (thermal cutoff ~10 seconds at stall current).

#### Scenario: Normal holding position
- **WHEN** servo at 90° position with 100g·cm load applied (within 1.8 kgf·cm torque limit)
- **THEN** servo holds position without slip; current draw is idle (~5mA)

#### Scenario: Mechanical jam/stall
- **WHEN** servo stuck mechanically (e.g., horn binding) and PWM command attempts movement
- **THEN** servo stall current ~500mA draws from regulator; voltage sags to ~4.5V; servo releases within 200ms; no firmware intervention required

### Requirement: Position tracking state machine
The slave SHALL maintain current_servo_position variable (enum: 0° or 90°) reflecting the last commanded position. When ControlPacket with new state is received, target_servo_position is updated; PWM output is changed; current_servo_position is updated after movement completes (200ms delay assumed safe).

#### Scenario: State change tracking
- **WHEN** slave receives state=1 (CHOKE_ON) and current_servo_position=0°
- **THEN** target_servo_position = 1; PWM changed to 77; after 200ms, current_servo_position = 1

#### Scenario: Redundant state command
- **WHEN** slave already at position 90° and receives state=1 (CHOKE_ON) again
- **THEN** target_servo_position = 1 (no change); PWM unchanged; servo continues holding at 90°

### Requirement: Diagnostics and logging
The slave SHALL log all servo position changes (time, old state, new state, PWM value set). Servo movement duration (time from PWM command to assumed position reached) SHALL be logged. Mechanical jam events (stall current detected, if ADC monitoring added) SHALL be logged.

#### Scenario: Servo command logging
- **WHEN** servo commanded from 0° to 90°
- **THEN** serial log: "[12345ms] [INFO] Servo: 0°→90° command (PWM=77, state=1)"

#### Scenario: Movement completion logging
- **WHEN** 200ms elapsed since PWM changed
- **THEN** serial log: "[12545ms] [INFO] Servo: movement complete, position now 90°"
