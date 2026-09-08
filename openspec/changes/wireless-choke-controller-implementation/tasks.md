## 1. Project Setup & Build Environment

- [x] 1.1 Initialize git repository and .gitignore (exclude `.pio/`, build artifacts)
- [x] 1.2 Create platformio.ini with `master` and `slave` environments plus `-debug` variants, `esp32dev` board, Arduino framework
- [x] 1.3 Create `src/` module layout and `main.cpp` with compile-time `NODE_ROLE` branching
- [x] 1.4 Implement `log.h`: LOGE/LOGW/LOGI/LOGD over `ets_printf`, level fixed at compile time via `-D LOG_LEVEL`
- [x] 1.5 Create `config.h` as the single home for every pin, timing and peer MAC
- [x] 1.6 Verify `pio run` builds all four environments clean under `-Wall -Wextra`
- [x] 1.7 Verify serial monitor shows the boot banner at 115200 baud
- [x] 1.8 Write README.md: build instructions, pin mapping, wire format, troubleshooting
- [x] 1.9 Commit project structure

## 2. Shared Protocol

- [x] 2.1 Create `protocol.h` with `ChokeState` and `ActuatorState` as C++ scoped-base enums, shared by both roles
- [x] 2.2 Define the 13-byte packed `ControlPacket`: version, kind, choke, actuator, message_id, uptime_ms, crc8
- [x] 2.3 Add a `static_assert` pinning the on-wire size
- [x] 2.4 Implement CRC-8/SMBUS (poly 0x07, init 0x00) over the frame less its CRC byte
- [x] 2.5 Implement `protocol_build()` and `protocol_parse()` with a `ProtoResult` reason code
- [x] 2.6 Add `PROTOCOL_VERSION` and document the flash-both-boards discipline
- [x] 2.7 Remove the unused `STANDBY` choke state

## 3. Master Node - Switch Inputs

- [x] 3.1 Create `inputs.h` guarded by `#if NODE_ROLE == MASTER` so slave-side calls fail to build
- [x] 3.2 Implement `inputs_init()`: GPIO 2 / 4 / 19 as `INPUT_PULLUP`, debouncers seeded from the present level
- [x] 3.3 Implement a non-blocking debouncer: one sample per loop pass, accept a level after 20 ms stable
- [x] 3.4 Implement `inputs_choke()` and `inputs_actuator()` over the debounced levels
- [x] 3.5 Treat both actuator throws closed as a harness fault and command `ACTUATOR_STOP`
- [x] 3.6 Move change detection to `main.cpp`, comparing against the last transmitted state
- [x] 3.7 Log the initial switch position at boot
- [ ] 3.8 Bench test: verify each switch position is detected and logged correctly
- [ ] 3.9 Bench test: verify a fast flip through centre does not produce a spurious reversal

## 4. Slave Node - Servo & Relays

- [x] 4.1 Create `outputs.h` guarded by `#if NODE_ROLE == SLAVE`
- [x] 4.2 Implement `outputs_init()`: LEDC channel 0 on GPIO 25 at 50 Hz / 10-bit, relays low, choke parked released
- [x] 4.3 Map choke states to pulse widths by name, not by array index — **fixes an inverted position table in which `CHOKE_OFF` drove 1500 µs and `CHOKE_ON` drove 1000 µs**
- [x] 4.4 Compute duty from pulse width at runtime so a trim change cannot desynchronise the two
- [x] 4.5 Make `outputs_command_choke()` non-blocking: write duty, start a travel timer, return — **removes a 200 ms `delay()` that ran on the WiFi task**
- [x] 4.6 Report settled position only after `SERVO_TRAVEL_MS`, advanced by `outputs_task()`
- [x] 4.7 Apply NVS trims to both end positions, clamped to 500–2500 µs
- [x] 4.8 Implement break-before-make relay control with a 50 ms reversal dead time
- [x] 4.9 Ignore a repeat of the state already requested, including mid-changeover, so the heartbeat cannot cancel its own dead time
- [x] 4.10 Implement `outputs_go_safe()` as the failsafe entry point
- [ ] 4.11 Bench test: scope GPIO 25 for 50 Hz at 1000 µs and 1500 µs
- [ ] 4.12 **Bench test: confirm `CHOKE_ON` engages the choke and `CHOKE_OFF` releases it** (see 4.3)
- [ ] 4.13 Bench test: verify the 50 ms reversal dead time on a scope across both relay drives — a release-build log cannot show this, as the reversal message is DEBUG level; use `slave-debug`
- [ ] 4.14 Bench test: confirm whether the DOWN relay clicks at reset (GPIO 5 strapping)

## 5. ESP-NOW Link

- [x] 5.1 Create `link.h` / `link.cpp` as transport only, with role-specific send functions behind `#if NODE_ROLE`
- [x] 5.2 Implement `link_init()`: WiFi STA, modem sleep off, channel pinned, peer registered
- [x] 5.3 Implement `on_received()` as validate-and-post only: MAC filter, `protocol_parse()`, copy into a `portMUX`-guarded mailbox, timestamp, return
- [x] 5.4 Ensure no actuation, logging or blocking call remains on either callback path
- [x] 5.5 Implement `link_take_command()` draining the single-slot mailbox from the loop
- [x] 5.6 Implement the 10 Hz command heartbeat and the four-frame change burst
- [x] 5.7 Make the burst non-blocking: queue the retransmits, release them from `link_task()` at 5 ms spacing
- [x] 5.8 Implement the 1 Hz slave acknowledgement, withheld while the failsafe is tripped
- [x] 5.9 Expose liveness as `link_since_last_rx()` — one timestamp both timeouts derive from
- [x] 5.10 Count rejected frames and report the total in the status line
- [x] 5.11 Move peer MACs into `config.h` as compile-time constants
- [ ] 5.12 Bench test: verify link establishment and steady packet flow at 1 m
- [ ] 5.13 Bench test: confirm the rejection counter stays at zero in normal operation
- [ ] 5.14 Field test: walk the range out and record where the failsafe begins tripping
- [ ] 5.15 Field test: re-run with a channel 1 access point active nearby

## 6. Failsafe & Supervision

- [x] 6.1 Create `failsafe.h` / `failsafe.cpp` guarded by `#if NODE_ROLE == SLAVE`
- [x] 6.2 Derive the tripped state from `link_since_last_rx()` — **removes the hardware timer, its ISR and its `volatile` flag**
- [x] 6.3 Start tripped at boot, so a slave that has never heard from the master presents identically to one that lost the link
- [x] 6.4 Re-assert the safe state on every loop pass while tripped
- [x] 6.5 Log trip and recovery edges only, not every pass
- [x] 6.6 Remove the blocking wait-for-first-packet loop from slave `setup()`
- [x] 6.7 Arm the ESP-IDF task watchdog over the loop task, 5 s, panic on expiry
- [x] 6.8 Arm it after the boot lamp test so the boot sequence cannot trip it
- [x] 6.9 Log at ERROR if the watchdog cannot be armed
- [x] 6.10 Express the brownout detector as an explicit build flag rather than a bare register write, announced in the boot log
- [ ] 6.11 Bench test: power off master, verify outputs go safe within 2 s and the red LED blinks
- [ ] 6.12 Bench test: power master back on, verify control resumes and the fault clears
- [ ] 6.13 Bench test: three trip/recover cycles with no hang and no stuck relay
- [ ] 6.14 Bench test: verify a choke command active before an outage is re-applied after it
- [ ] 6.15 **Fix the 5 V rail so `DISABLE_BROWNOUT_DETECTOR` can be removed** — the rail collapses below 2.43 V on WiFi keying, which is a supply defect (top hardware item)

## 7. Indicators

- [x] 7.1 Create `indicators.h` / `.cpp` driving all six LEDs for both roles from one input struct
- [x] 7.2 Remove the ~60 lines of LED logic duplicated between the master and slave branches of `loop()`
- [x] 7.3 Implement two exclusive panel modes: in fault, all dark except a blinking red; outside fault, red dark
- [x] 7.4 Unify the fault blink rate across both roles, which had drifted apart
- [x] 7.5 Hold a fault on display for at least 3 s to stop a flapping link strobing
- [x] 7.6 Count comms events rather than flagging them, so a burst is not collapsed into one flash
- [x] 7.7 Implement the two-second power-on lamp test
- [ ] 7.8 Bench test: verify each LED against the table in the README

## 8. Configuration Storage

- [x] 8.1 Replace the 198-line generic NVS accessor layer with `calibration.h` / `.cpp`
- [x] 8.2 Keep only the two servo trims in NVS; drop five keys no code read
- [x] 8.3 Implement `calibration_init()` with erase-and-retry on an unusable partition
- [x] 8.4 Implement `calibration_load()` defaulting to zero trim, and `calibration_save()`
- [x] 8.5 Call `calibration_init()` before `link_init()`, since the WiFi stack needs NVS
- [ ] 8.6 Provide a caller for `calibration_save()` — serial command interface (see design open question 4)
- [ ] 8.7 Bench test: write a trim, power cycle, confirm it persists and is applied

## 9. Documentation & Release

- [x] 9.1 Rewrite README.md against the implemented firmware
- [x] 9.2 Rewrite the system specification against the implemented firmware
- [x] 9.3 Update the OpenSpec proposal, design and specs to match
- [x] 9.4 Delete the stale `reconstruction_blueprint/` directory
- [x] 9.5 Document the GPIO 5 strapping-pin hazard in `config.h` and both documents
- [x] 9.6 Document why the optimisation level is left at the platform default
- [x] 9.7 Flash both boards, identifying each by MAC rather than COM port
- [x] 9.8 Commit and push
- [ ] 9.9 Run the §6.3 verification checklist and record the results
- [ ] 9.10 Tag the release once the checklist passes

## Success Criteria

- [x] 10.1 All four environments compile clean, zero warnings under `-Wall -Wextra`
- [x] 10.2 No blocking call remains on any ESP-NOW callback path
- [x] 10.3 Neither main loop blocks
- [x] 10.4 Failsafe state has a single source of truth, shared with the link's liveness
- [x] 10.5 Cross-role calls are a compile error, not a silent no-op
- [x] 10.6 Every pin and timing value has exactly one definition
- [x] 10.7 Firmware flashed to both nodes, roles verified by MAC
- [ ] 10.8 Choke direction confirmed correct on hardware
- [ ] 10.9 Failsafe verified to trip within 2 s and recover cleanly
- [ ] 10.10 Full verification checklist passed and recorded
