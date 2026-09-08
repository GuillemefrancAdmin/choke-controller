## ADDED Requirements

### Requirement: Failsafe is derived state, not an independent timer
The slave's failsafe condition SHALL be computed as `link_since_last_rx() >= FAILSAFE_TIMEOUT_MS` (2000 ms), evaluated from the main loop. It SHALL NOT be maintained by a hardware timer, an interrupt service routine, or any timestamp other than the one the link module already keeps.

#### Scenario: Single source of truth
- **WHEN** the failsafe state and the link's liveness are both queried
- **THEN** both derive from the same receive timestamp, so they cannot disagree about whether commands are arriving

#### Scenario: No interrupt context involved
- **WHEN** the failsafe trips
- **THEN** the trip is detected and acted on entirely in loop context, with no ISR and no `volatile` flag mediating it

### Requirement: Failsafe is tripped at boot
The slave SHALL start with its failsafe tripped and SHALL remain tripped until it accepts its first valid command frame. A slave that has never heard from the master SHALL present identically to one that has lost a working link.

#### Scenario: Power-on before the master is available
- **WHEN** the slave powers on and the master is off
- **THEN** the outputs are held safe, the red LED blinks, and every other LED is dark

#### Scenario: Setup does not block waiting for the link
- **WHEN** the slave completes `setup()` with no master present
- **THEN** it enters `loop()` immediately, and the failsafe, the panel and the watchdog are all live while it waits

### Requirement: Loss-of-signal failsafe action
While tripped, the slave SHALL drive the choke servo to the released position (`CHOKE_OFF`, 1000 µs plus trim) and open both actuator relays. It SHALL re-assert this safe state on every pass of the main loop while tripped, not only on the trip edge.

#### Scenario: Timeout drives outputs safe
- **WHEN** 2000 ms elapse with no accepted command frame
- **THEN** the servo is commanded to the released position and both relays are de-energised

#### Scenario: Command accepted immediately before the trip
- **WHEN** a command energising a relay is accepted just before the timeout expires
- **THEN** the per-pass re-assertion opens that relay, so no output can be left energised by a race against the trip

#### Scenario: Re-assertion does not spam the log
- **WHEN** the failsafe remains tripped for an extended period
- **THEN** the safe state is re-asserted every pass but the trip is logged once, because the output routines ignore a command for the state already applied

### Requirement: Failsafe recovery
The first accepted command frame SHALL clear the failsafe. Normal command processing SHALL resume immediately. A choke position that was commanded before the outage SHALL be correctly re-applied after recovery.

#### Scenario: Link restored
- **WHEN** the master resumes transmitting and the slave accepts a frame
- **THEN** the failsafe clears, the recovery is logged, and the panel leaves fault mode

#### Scenario: Choke re-engaged after an outage
- **WHEN** the choke was engaged before the link dropped, the failsafe released it, and the link then returns with the choke still commanded on
- **THEN** the servo is driven back to the engaged position, because the output module compares against the last commanded position rather than the last received command

### Requirement: Repeated failsafe cycles
The system SHALL tolerate repeated loss and recovery without state corruption, hangs, or outputs left in an inconsistent position.

#### Scenario: Three consecutive cycles
- **WHEN** the link is interrupted and restored three times in succession
- **THEN** each interruption drives the outputs safe, each restoration resumes control, and no relay is left energised between cycles

### Requirement: Failsafe does not interfere with normal operation
While command frames are arriving at the 10 Hz heartbeat rate, the failsafe SHALL remain clear. Normal packetization jitter SHALL NOT produce a false trip.

#### Scenario: Healthy link
- **WHEN** the master transmits every 100 ms continuously
- **THEN** the elapsed time since the last accepted frame never approaches 2000 ms and the failsafe never trips

### Requirement: Failsafe logging
The slave SHALL log the trip edge at WARN level and the recovery edge at INFO level, each timestamped. It SHALL NOT log on every pass while the state is unchanged.

#### Scenario: Trip logged once
- **WHEN** the failsafe trips and remains tripped for ten seconds
- **THEN** exactly one trip message is emitted, followed by the periodic status line reporting `failsafe=tripped`

#### Scenario: Recovery logged once
- **WHEN** the link returns
- **THEN** exactly one recovery message is emitted

### Requirement: Failsafe indication on the panel
While the failsafe is tripped, the slave's panel SHALL show fault mode: the red LED blinking at `LED_ERROR_BLINK_MS` and every other LED dark. The indication SHALL persist for at least `LED_FAULT_MIN_MS` (3000 ms) from onset even if the link returns sooner.

#### Scenario: Fault indication
- **WHEN** the failsafe is tripped
- **THEN** GPIO 21 blinks and GPIO 13, 14, 16, 17 and 18 are all dark

#### Scenario: Brief dropout remains readable
- **WHEN** the link drops and returns within a few hundred milliseconds of the trip
- **THEN** the fault indication is held for the full minimum duration rather than flashing past unreadably

### Requirement: Loop supervision independent of the link failsafe
The firmware SHALL arm the ESP-IDF task watchdog over the main loop task at `TASK_WDT_TIMEOUT_S` (5 s) with panic enabled, on both roles. It SHALL arm it after the boot indicator sequence so that sequence cannot trip it. Failure to arm SHALL be logged at ERROR level.

#### Scenario: Stalled loop reboots the board
- **WHEN** the main loop fails to complete a pass within 5 s
- **THEN** the watchdog panics and reboots, and `setup()` re-runs, parking the outputs in the safe state

#### Scenario: Boot sequence does not trip the watchdog
- **WHEN** the two-second boot lamp test runs
- **THEN** the watchdog is not yet armed, so the deliberate delay cannot cause a reboot

#### Scenario: Watchdog cannot be armed
- **WHEN** `esp_task_wdt_init()` or the subscription fails
- **THEN** an ERROR-level message states that the loop is unsupervised, rather than the failure passing silently

### Requirement: Failsafe timeout is not runtime-adjustable
`FAILSAFE_TIMEOUT_MS` SHALL be a compile-time constant in `config.h`. It SHALL NOT be stored in NVS or adjustable at runtime, so that safety behaviour is identical across deployments of the same firmware.

#### Scenario: Fixed timeout
- **WHEN** the firmware is built and flashed
- **THEN** the failsafe window is exactly the compiled value, with no configuration path to change it in the field
