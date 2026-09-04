## ADDED Requirements

### Requirement: GPIO input configuration
The master node SHALL configure GPIO 2, GPIO 3, and GPIO 4 as digital inputs with internal pull-up resistors enabled. All three pins SHALL be monitored continuously via interrupt-driven polling or dedicated ISR.

#### Scenario: GPIO initialization
- **WHEN** master node boots
- **THEN** GPIO 2, 3, and 4 are configured as inputs with internal pull-up and set to ISR mode

### Requirement: 3-position switch input
The master SHALL read a physical SP3T (Single Pole Three Throw) 3-position selector switch wired as: common pole to GND, throw 1 to GPIO 2 (CHOKE_ON), throw 2 to GPIO 3 (CHOKE_OFF), throw 3 to GPIO 4 (STANDBY). Only one GPIO SHALL be pulled LOW at any time (switch mechanical exclusive); all others HIGH (~3.3V).

#### Scenario: Switch in CHOKE_ON position
- **WHEN** user moves switch to position 1 (mechanical connection to GPIO 2)
- **THEN** GPIO 2 reads LOW (~0V), GPIO 3 reads HIGH (~3.3V), GPIO 4 reads HIGH

#### Scenario: Switch in CHOKE_OFF position
- **WHEN** user moves switch to position 2
- **THEN** GPIO 3 reads LOW, GPIO 2 reads HIGH, GPIO 4 reads HIGH

#### Scenario: Switch in STANDBY position
- **WHEN** user moves switch to position 3
- **THEN** GPIO 4 reads LOW, GPIO 2 reads HIGH, GPIO 3 reads HIGH

### Requirement: Software debounce
The master SHALL implement 20ms software debounce on each GPIO input. When a GPIO changes state, the master SHALL sample the GPIO every 1ms for 20 consecutive samples; only if all 20 samples match SHALL the state be considered valid. Bouncing transitions (changes within 20ms) SHALL be ignored.

#### Scenario: Valid state transition
- **WHEN** GPIO 2 transitions from HIGH to LOW and remains LOW for 20+ms
- **THEN** master recognizes CHOKE_ON state change and transmits new ControlPacket

#### Scenario: Mechanical bounce rejection
- **WHEN** GPIO 2 bounces: HIGH → LOW → HIGH → LOW (within 15ms total)
- **THEN** master ignores intermediate states and waits for 20ms stable LOW before recognizing change

### Requirement: State machine and priority arbitration
The master SHALL maintain a ChokeState enumeration (CHOKE_OFF=0, CHOKE_ON=1, STANDBY=2) representing the current switch position. If multiple GPIO pins are LOW simultaneously (indicating switch malfunction), the master SHALL apply priority: GPIO 2 > GPIO 3 > GPIO 4 (GPIO 2 has highest priority). The dominant state SHALL be transmitted and logged.

#### Scenario: Normal single-position switch
- **WHEN** switch is in valid position (exactly one GPIO LOW)
- **THEN** master maps LOW GPIO to ChokeState and transmits corresponding state

#### Scenario: Multi-position edge case
- **WHEN** switch transitions and briefly connects to multiple positions (bouncing)
- **THEN** master applies priority arbitration: if GPIO 2 and 3 both LOW, GPIO 2 (CHOKE_ON) takes priority; debug log shows priority used

### Requirement: State change detection and transmission
The master SHALL detect when ChokeState changes from previous cycle. On state change, the master SHALL immediately transmit a ControlPacket with new state, then trigger the 4×retransmit burst protocol (immediate + 3 retransmits at 5ms intervals).

#### Scenario: State change from CHOKE_OFF to CHOKE_ON
- **WHEN** debounced GPIO 2 (CHOKE_ON) is detected as different from last_transmitted_state
- **THEN** master transmits ControlPacket with state=1 immediately, then retransmits 3× within 15ms

#### Scenario: No state change (heartbeat only)
- **WHEN** switch position remains at CHOKE_OFF for 100ms
- **THEN** master transmits ControlPacket every 20ms (50 Hz heartbeat) with state=0, no burst retransmit

### Requirement: Input impedance and noise immunity
Each GPIO input SHALL present >1 MΩ impedance to the switch circuit (internal pull-up only, no external pull-down). The system SHALL tolerate up to 100mV electrical noise on GPIO pins; debounce (20ms) provides EMI immunity.

#### Scenario: High-impedance measurement
- **WHEN** voltmeter connected across GPIO 2 and GND (switch open, HIGH state)
- **THEN** GPIO reads ~3.3V with <1µA draw (high impedance confirmed)

#### Scenario: Noise immunity
- **WHEN** 50mV EMI noise appears on GPIO 3 line (from nearby servo PWM)
- **THEN** debounce logic filters noise; state remains stable, no spurious transitions

### Requirement: Logical levels and timing
GPIO HIGH level SHALL be defined as 2.4V–5.0V (CMOS logic). GPIO LOW level SHALL be 0V–0.8V. Debounce sampling interval SHALL be 1ms ±10%; total debounce time (20 samples × 1ms) SHALL be 20ms ±200µs.

#### Scenario: GPIO logical HIGH
- **WHEN** voltmeter reads 3.3V on GPIO 2 (switch open)
- **THEN** firmware interprets as HIGH (not pressed)

#### Scenario: GPIO logical LOW
- **WHEN** voltmeter reads 0.1V on GPIO 2 (switch position 1, mechanical contact)
- **THEN** firmware interprets as LOW (pressed); after 20ms debounce delay, state is valid

### Requirement: Logging and diagnostics
The master SHALL log all GPIO state changes (before debounce, after debounce), debounce rejection events, priority arbitration decisions, and ChokeState transitions. Logs SHALL include timestamp (milliseconds) and state value.

#### Scenario: Logging GPIO transition
- **WHEN** GPIO 2 transitions from HIGH to LOW and passes 20ms debounce
- **THEN** serial output contains: "[12345ms] [INFO] GPIO 2: HIGH→LOW (CHOKE_ON state) - transmitted"

#### Scenario: Logging debounce rejection
- **WHEN** GPIO 2 bounces and fails 20ms debounce
- **THEN** serial output contains: "[12350ms] [DEBUG] GPIO 2: bounce detected (samples 0-5 LOW, 6-8 HIGH) - rejected"
