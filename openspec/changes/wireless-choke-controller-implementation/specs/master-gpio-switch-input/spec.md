## ADDED Requirements

### Requirement: Switch input configuration
The master SHALL configure three inputs as `INPUT_PULLUP`: the choke toggle on `SW_CHOKE_PIN` (GPIO 2), and the two throws of a centre-off actuator switch on `SW_ACTUATOR_UP_PIN` (GPIO 4) and `SW_ACTUATOR_DOWN_PIN` (GPIO 19). All switches close to ground, so a closed contact reads LOW.

#### Scenario: Input initialization
- **WHEN** `inputs_init()` runs
- **THEN** all three pins are configured with internal pull-ups, each debouncer is seeded with the level present at that moment, and the initial choke and actuator positions are logged

#### Scenario: Initial state reflects reality
- **WHEN** the master boots with the choke toggle already closed
- **THEN** the seeded state reports `CHOKE_ON` immediately, rather than reporting `CHOKE_OFF` until the first debounce window elapses

### Requirement: Non-blocking debounce
Each input SHALL be sampled exactly once per call to `inputs_poll()`, which is called once per pass of the main loop. A sampled level SHALL be accepted only after it has held unchanged for `DEBOUNCE_STABLE_MS` (20 ms). The debounce SHALL NOT block, delay, or sample in a loop.

#### Scenario: One sample per pass
- **WHEN** `inputs_poll()` is called
- **THEN** each pin is read once and the function returns, with no call to `delay()` and no repeated sampling

#### Scenario: Stable transition accepted
- **WHEN** a contact closes and stays closed
- **THEN** the new level is accepted 20 ms later and reported by `inputs_choke()` or `inputs_actuator()`

#### Scenario: Bounce rejected
- **WHEN** a contact bounces for 8 ms before settling
- **THEN** the bounce restarts the stability window and only the settled level is accepted, at the cost of loop passes rather than milliseconds of stalled loop

#### Scenario: Loop budget preserved
- **WHEN** all three inputs are bouncing simultaneously
- **THEN** the pass still completes in microseconds, leaving the 100 ms heartbeat schedule intact

### Requirement: Choke state reporting
`inputs_choke()` SHALL report `CHOKE_ON` when the debounced choke input is closed and `CHOKE_OFF` when it is open.

#### Scenario: Choke engaged
- **WHEN** the choke toggle is closed to ground and the level has been stable for 20 ms
- **THEN** `inputs_choke()` returns `CHOKE_ON`

#### Scenario: Choke released
- **WHEN** the choke toggle is open
- **THEN** `inputs_choke()` returns `CHOKE_OFF`

### Requirement: Actuator state reporting and fault handling
`inputs_actuator()` SHALL report `ACTUATOR_UP` when only the UP throw is closed, `ACTUATOR_DOWN` when only the DOWN throw is closed, and `ACTUATOR_STOP` when neither is closed. If both throws read closed, it SHALL report `ACTUATOR_STOP`.

#### Scenario: Centre position
- **WHEN** neither throw is closed
- **THEN** `inputs_actuator()` returns `ACTUATOR_STOP`

#### Scenario: Single direction selected
- **WHEN** the UP throw alone is closed
- **THEN** `inputs_actuator()` returns `ACTUATOR_UP`

#### Scenario: Both throws closed is treated as a harness fault
- **WHEN** both throws read closed, which a centre-off switch cannot physically produce
- **THEN** `inputs_actuator()` returns `ACTUATOR_STOP`, because a wiring fault must not be resolved by guessing a direction

### Requirement: Change detection drives transmission
The master SHALL compare the current debounced states against the last states it transmitted, and SHALL transmit a burst on any difference. It SHALL transmit a burst on its first pass after boot, so the slave receives the initial state without waiting for a heartbeat.

#### Scenario: Change transmitted immediately
- **WHEN** either the choke or the actuator state differs from the last transmitted state
- **THEN** the transition is logged and a four-frame burst carrying the new state is sent

#### Scenario: Initial state transmitted at startup
- **WHEN** the master completes its first loop pass
- **THEN** it transmits a burst carrying the current switch positions, whatever they are

#### Scenario: Unchanged state falls back to the heartbeat
- **WHEN** neither state has changed since the last transmission
- **THEN** the master transmits a single frame once `ESPNOW_HEARTBEAT_MS` has elapsed

### Requirement: Master-only compilation
The declarations in `inputs.h` SHALL be guarded by `#if NODE_ROLE == MASTER`, and the implementation SHALL compile to nothing for the slave role. Calling a master input function from slave-role code SHALL be a compile error rather than a silent no-op.

#### Scenario: Slave build excludes switch input code
- **WHEN** the slave target is built
- **THEN** `inputs.cpp` contributes no code and no stub functions exist to be called by accident

#### Scenario: Cross-role call fails to build
- **WHEN** slave-role code calls `inputs_choke()`
- **THEN** compilation fails, rather than the call returning a fabricated default at runtime
