## ADDED Requirements

### Requirement: Servo PWM configuration
The slave SHALL drive the choke servo from LEDC channel `SERVO_LEDC_CHANNEL` (0) on `SERVO_PWM_PIN` (GPIO 25) at `SERVO_PWM_FREQ_HZ` (50 Hz) with `SERVO_PWM_RESOLUTION` (10 bits), giving a 20 ms period and a duty range of 0–1023.

#### Scenario: PWM initialization
- **WHEN** `outputs_init()` runs
- **THEN** the LEDC channel is configured at 50 Hz / 10-bit, attached to GPIO 25, and the servo is driven to the released position

#### Scenario: Signal verification
- **WHEN** GPIO 25 is observed on an oscilloscope
- **THEN** a 50 Hz waveform is present with the pulse width corresponding to the commanded choke position

### Requirement: Choke position mapping
`CHOKE_OFF` SHALL map to `SERVO_PULSE_RELEASED_US` (1000 µs) and `CHOKE_ON` to `SERVO_PULSE_ENGAGED_US` (1500 µs). The mapping SHALL be selected by name, not by indexing a table with the state value.

#### Scenario: Released position
- **WHEN** the slave is commanded to `CHOKE_OFF`
- **THEN** the servo receives a 1000 µs pulse, plus the released trim

#### Scenario: Engaged position
- **WHEN** the slave is commanded to `CHOKE_ON`
- **THEN** the servo receives a 1500 µs pulse, plus the engaged trim

#### Scenario: Mapping cannot be silently inverted
- **WHEN** the enum values or their declaration order change
- **THEN** the mapping remains correct, because it branches on the named state rather than indexing an array whose order must be kept in step by hand

### Requirement: Duty computed from pulse width
The LEDC duty SHALL be computed from the trimmed pulse width at the time of the write, as `pulse × ((1 << SERVO_PWM_RESOLUTION) - 1) / SERVO_PWM_PERIOD_US`. Duty SHALL NOT be stored as an independent constant.

#### Scenario: Trim is reflected in duty
- **WHEN** a non-zero trim is applied to a position
- **THEN** the duty written to the LEDC channel reflects the trimmed pulse width, with no second constant to keep in step

### Requirement: Servo commands do not block
`outputs_command_choke()` SHALL write the new duty, record a travel deadline `SERVO_TRAVEL_MS` (200 ms) ahead, and return. It SHALL NOT wait for the servo to move. A command for the position already commanded SHALL return without rewriting the duty.

#### Scenario: Command returns immediately
- **WHEN** the choke position changes
- **THEN** the duty is written and the call returns in microseconds, regardless of how long the servo will take to travel

#### Scenario: Repeated command is a no-op
- **WHEN** the 10 Hz heartbeat repeatedly delivers the position already commanded
- **THEN** no duty write and no log entry occurs

#### Scenario: No blocking call reachable from the receive path
- **WHEN** a command frame changes the choke position
- **THEN** the servo write happens on the main loop and no `delay()` is reachable from the ESP-NOW callback

### Requirement: Settled position reporting
The slave SHALL distinguish the commanded position from the settled position. `outputs_task()` SHALL mark the position settled once the travel deadline passes. `outputs_choke_settled()` SHALL report the settled position, and it SHALL be the value used for the choke LED and for the acknowledgement frame.

#### Scenario: Position reported after travel
- **WHEN** the choke is commanded to engage
- **THEN** `outputs_choke_settled()` continues to report the previous position until 200 ms have elapsed, after which it reports the engaged position

#### Scenario: Indication does not lead the mechanism
- **WHEN** the choke LED and the acknowledgement frame are examined during travel
- **THEN** neither claims the choke has reached the new position before it plausibly could have

### Requirement: Per-unit servo trim
The slave SHALL apply `int16` microsecond trims to each end position, loaded from NVS at startup. The trimmed pulse width SHALL be clamped to `SERVO_PULSE_MIN_US`–`SERVO_PULSE_MAX_US` (500–2500 µs).

#### Scenario: Trim applied
- **WHEN** a released trim of +40 µs is stored
- **THEN** the released position commands a 1040 µs pulse

#### Scenario: Absurd stored trim cannot damage the servo
- **WHEN** a corrupt or out-of-range trim would place the pulse outside 500–2500 µs
- **THEN** the pulse is clamped to the limit, so a bad stored value cannot command the servo past its travel

### Requirement: Actuator relay outputs
The slave SHALL drive `RELAY_ACTUATOR_UP_PIN` (GPIO 4) and `RELAY_ACTUATOR_DOWN_PIN` (GPIO 5) as outputs, HIGH to energise. Both SHALL be de-energised at initialization.

#### Scenario: Relays start open
- **WHEN** `outputs_init()` runs
- **THEN** both relay drives are LOW before anything else is configured

#### Scenario: Direction commanded
- **WHEN** the slave applies `ACTUATOR_UP`
- **THEN** the UP drive is HIGH and the DOWN drive is LOW

### Requirement: Break-before-make relay sequencing
The relay pair forms a direction-reversing bridge and SHALL never be energised in both directions simultaneously. Every relay write SHALL drive both pins LOW before energising either. A reversal between `ACTUATOR_UP` and `ACTUATOR_DOWN` SHALL hold both open for `RELAY_DEADTIME_MS` (50 ms) before the new contact closes.

#### Scenario: Both coils opened before either closes
- **WHEN** any relay state is written
- **THEN** both drives are set LOW first, then at most one is set HIGH

#### Scenario: Direct reversal passes through a dead time
- **WHEN** the commanded state changes from `ACTUATOR_UP` to `ACTUATOR_DOWN`
- **THEN** both drives go LOW, 50 ms elapse, and only then does the DOWN drive go HIGH

#### Scenario: Dead time survives the heartbeat
- **WHEN** the master repeats the reversal command every 100 ms while the dead time is running
- **THEN** the repeats are ignored and the dead time runs to completion, rather than being reset or cut short by each repeat

#### Scenario: Stop during a changeover
- **WHEN** `ACTUATOR_STOP` is commanded while a dead time is pending
- **THEN** the pending direction is abandoned and both drives remain open

### Requirement: Safe output state
`outputs_go_safe()` SHALL command the choke released and the actuator stopped. It SHALL be the single entry point used by the failsafe.

#### Scenario: Driven safe
- **WHEN** `outputs_go_safe()` is called
- **THEN** the servo is commanded to the released position and both relays are de-energised

#### Scenario: Safe on every reboot
- **WHEN** the board resets for any reason, including a watchdog panic
- **THEN** `outputs_init()` parks both outputs safe before any command can be received

### Requirement: Slave-only compilation
The declarations in `outputs.h` SHALL be guarded by `#if NODE_ROLE == SLAVE`, and the implementation SHALL compile to nothing for the master role. Calling a slave output function from master-role code SHALL be a compile error.

#### Scenario: Master build excludes output code
- **WHEN** the master target is built
- **THEN** `outputs.cpp` contributes no code and no stub functions exist to be called by accident
