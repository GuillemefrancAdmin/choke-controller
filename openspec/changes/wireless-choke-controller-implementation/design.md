## Context

Two ESP32-D0WD-V3 nodes communicate over ESP-NOW. A panel node reads an
operator's choke toggle and a centre-off actuator switch; an engine-bay node
drives a choke servo and a linear-actuator relay pair, and falls back to a
safe state when commands stop arriving.

**Current state:** Implemented at firmware v2.0.0, protocol v1. Both targets
build clean under `-Wall -Wextra` and are flashed to hardware. The bench
verification checklist has not been run.

**Constraints:**

- Compile-time role selection; no runtime switching
- Unencrypted ESP-NOW; trusted RF environment only
- A 2 s failsafe window must be enforced on the slave
- Sub-300 ms command latency, dominated by servo travel rather than the link
- Nothing on an ESP-NOW callback path may block
- 5 V supply with the ESP32 brownout detector enabled

**Stakeholders:** firmware (implementation), hardware (power supply, relay
drive, pin assignment), test (bench checklist), operators.

## Goals / Non-Goals

**Goals:**

1. A failsafe that is trivial to reason about and cannot silently fail to arm
2. Non-blocking loops on both nodes, with no actuation on a callback path
3. A wire format that rejects corrupt frames and mismatched firmware
4. A panel with exactly two visual modes, unambiguous at a glance
5. Compile-time role separation strict enough that cross-role calls fail to
   build
6. One authoritative home for every pin and timing value
7. Zero-warning builds under `-Wall -Wextra` on all four environments

**Non-Goals:**

- Encryption or authentication (trusted environment assumption)
- Multi-slave support; a single master/slave pair only
- OTA updates
- Servo position feedback
- Replay enforcement (`message_id` is carried but not checked)
- Runtime configuration beyond the two servo trims

## Decisions

### Decision 1: Compile-time node role

**Choice:** `-D NODE_ROLE=MASTER|SLAVE` selects the role, and role-specific
declarations sit behind `#if NODE_ROLE == ...` in their own headers.

**Rationale:** The guard placement matters more than the flag. Putting it in
the headers means calling into the wrong half of the firmware is a compile
error. The earlier arrangement compiled both halves for both roles and
provided silent no-op stubs for the inactive one, which turns a wiring
mistake into a runtime mystery rather than a build failure.

**Alternatives:** runtime NVS role selection (adds a boot-time dependency on
flash contents for a safety-relevant decision); DIP switch (extra GPIO, extra
failure mode).

### Decision 2: Bare-metal Arduino loop, no custom tasks

**Choice:** Standard `setup()` / `loop()` on the Arduino loop task. No
FreeRTOS tasks of our own.

**Rationale:** Two simple state machines with no contention. The concurrency
that does exist is not ours to schedule — the ESP-NOW callbacks run on the
WiFi task — and is handled by a spinlock-guarded mailbox rather than by
adding tasks.

**Alternatives:** task-per-subsystem (overengineered here, and would need the
same mailbox anyway).

### Decision 3: No actuation on the ESP-NOW callback path

**Choice:** `on_received()` validates the frame, copies it into a single-slot
mailbox under a `portMUX` spinlock, timestamps it, and returns. The loop
drains the mailbox and actuates.

**Rationale:** The receive callback runs on the WiFi task. The previous design
called the servo routine directly from it, and that routine contained a
200 ms `delay()` — stalling the WiFi task for 200 ms on every state change,
which drops the very packets the system depends on. Keeping the callback to
validate-and-post makes that class of bug structurally impossible.

A single slot is correct rather than a queue: this is state transfer, and the
newest command supersedes any older one still waiting.

### Decision 4: Non-blocking debounce

**Choice:** Sample each input once per loop pass; accept a level once it has
held for `DEBOUNCE_STABLE_MS` (20 ms).

**Rationale:** The previous implementation busy-waited with `delay(1)` up to
40 times per input, and read three inputs per pass — up to ~120 ms of the
100 ms heartbeat budget spent sampling switches. The debounce window is
unchanged; only the cost of applying it is.

**Alternatives:** interrupt-driven with a debounce timer (more moving parts
for a switch read that is already cheap at 5 ms resolution).

### Decision 5: 10 Hz heartbeat with a non-blocking change burst

**Choice:** 10 Hz steady-state command rate; on change, four frames at 5 ms
spacing, queued and released from the loop rather than sent in a blocking
burst. Each retransmit carries a fresh `message_id`.

**Rationale:** The failsafe window is 2 s; 10 Hz gives twenty heartbeats of
margin, and the burst covers the case that actually matters — a single
collision swallowing a state change. Sending the burst with `delay()` between
frames would have blocked the loop for 20 ms, which is the same mistake as
Decision 3 in a different place.

**Alternatives:** 50 Hz heartbeat (four times the RF traffic for no change in
failsafe behaviour); slave-driven polling (adds latency to every command).

### Decision 6: Failsafe as derived state, not a timer

**Choice:** `tripped == (time since last accepted frame >= FAILSAFE_TIMEOUT_MS)`,
evaluated in the loop. Tripped at boot. Re-asserted every loop pass while
active.

**Rationale:** The earlier design armed a hardware timer whose ISR set a
`volatile` flag that the loop then acted on — but the failsafe action needs
loop context anyway, so the timer bought nothing while adding an ISR, a
`volatile`, and a second source of truth that had to be kept in step with the
link's own timestamp. Deriving the state from that timestamp removes the
whole category.

Starting tripped is deliberate: a slave that has never heard from the master
is in exactly the position of one that has lost a working link, and should
present identically.

Re-asserting every pass rather than once on the edge means a command accepted
immediately before the trip cannot leave an output energised.

**Alternatives:** hardware timer + ISR (as above); trip only on the edge
(leaves the race described).

### Decision 7: Task watchdog for loop supervision

**Choice:** ESP-IDF task watchdog over the loop task, 5 s, `panic = true`.
Armed after the boot lamp test.

**Rationale:** The failsafe covers a lost link. It does not cover a slave
whose loop has stopped running — that slave holds its last commanded output
indefinitely. The task watchdog closes that gap: a stalled loop reboots the
board, and the reboot re-runs `setup()`, which parks the outputs safely.
Failure to arm it is logged at ERROR rather than passing silently.

### Decision 8: Versioned, CRC-protected wire format

**Choice:** 13-byte packed frame: `version`, `kind`, `choke`, `actuator`,
`message_id`, `uptime_ms`, `crc8` (CRC-8/SMBUS over the preceding 12 bytes).
A `static_assert` pins the size.

**Rationale:** The previous 10-byte frame was validated by enum range alone,
so a corrupted frame whose bytes happened to land in range was indistinguish-
able from a real command. The CRC closes that. The version field means a
half-upgraded pair refuses to talk — visible as a rejection counter — rather
than silently misreading fields. `kind` separates commands from acknowledge-
ments independently of the MAC filter.

**Trade-off:** both boards must be flashed together. They already were.

**Not included:** `message_id` monotonicity is not enforced. It would add
replay resistance and a packet-loss metric, but replay resistance is
meaningless without authentication, and this is a trusted-environment system.
Deferred rather than half-done.

### Decision 9: Break-before-make relay control

**Choice:** Always open both coils before energising either. On a direction
reversal, hold both open for `RELAY_DEADTIME_MS` (50 ms) before closing the
new contact. Ignore a repeat of the state already requested, including
mid-changeover.

**Rationale:** The relay pair forms a direction-reversing bridge; closing both
is a short. A centre-off switch cannot physically produce UP→DOWN without
passing through centre, but the 20 ms debounce can swallow a fast flip
through centre, so the firmware must not rely on the switch's mechanics for
this.

The "ignore a repeat" rule is load-bearing: without it the 10 Hz heartbeat
re-enters the changeover path every 100 ms and cancels its own dead time.

### Decision 10: Two panel modes, one shared indicator module

**Choice:** One `indicators` module drives all six LEDs on both roles from a
small input struct. In fault, every LED is dark except a blinking red one;
outside fault, red is dark. A fault is held on display for at least 3 s.

**Rationale:** The LED logic was previously duplicated verbatim between the
master and slave branches of `loop()`, which is how the two roles had drifted
into blinking at different rates for the same condition. Two exclusive modes
mean an operator never has to decide whether a lit red LED overrides a lit
green one. The 3 s hold stops a link flapping at the edge of range from
producing an unreadable strobe.

Comms activity is counted rather than flagged so that a burst arriving
between two updates is not collapsed into a single flash.

### Decision 11: Config in headers, calibration in NVS

**Choice:** Every pin, timing and peer MAC lives in `config.h`. NVS holds
exactly two values: the per-unit servo trims.

**Rationale:** The earlier NVS schema had seven keys, five of which no code
read, and a 198-line generic accessor layer serving two `uint16` reads.
Configuration that never varies between units belongs where a change shows up
in a diff and gets reviewed. The trims are the only values that legitimately
differ between two boards running identical firmware.

Trimmed pulse widths are clamped to 500–2500 µs so that a corrupt stored
value cannot command the servo past its travel.

### Decision 12: Compile-time log levelling

**Choice:** `-D LOG_LEVEL=...` fixes the level at build time; the debug
environments raise it.

**Rationale:** Suppressed calls and their format strings are removed from the
binary rather than tested at runtime. The previous runtime level was a global
that `setup()` immediately overrode to DEBUG, so the mechanism cost RAM and
branches while providing no actual control.

### Decision 13: Brownout detector disabled by an explicit build flag

**Choice:** Disable the detector via `-D DISABLE_BROWNOUT_DETECTOR` in
`platformio.ini`, with both nodes logging a warning at boot.

**History.** This was first changed the other way: the register write that
disabled the detector was removed, on the reasoning that a board browning out
mid-command should reset into the safe state rather than continue from an
undefined one. Bench testing refuted that as deployable. With the detector
armed, the slave reset roughly every two seconds the moment `link_init()`
keyed the WiFi amplifier — 5 resets in 13 s — and the pair could not link at
all. The ESP32 arms the detector at the lowest threshold it offers (~2.43 V),
so there was no threshold left to tune; the choice was binary.

**Rationale for the current state:** a system that cannot link is worse than
one whose brownout protection is deferred to the watchdog. Expressing it as a
build flag rather than a bare register write keeps the decision visible in
`platformio.ini`, announced in the boot log, and reversible in one line.

**Risk accepted:** with the detector off, a board that browns out mid-command
resumes from an undefined state. The task watchdog and the failsafe are the
remaining protection, and neither covers a corrupted-but-running board. A
rail collapsing below 2.43 V is a supply defect and remains the top hardware
item; the flag comes out when it is fixed.

## Risks / Trade-offs

| Risk | Impact | Mitigation |
|---|---|---|
| **Servo direction untested** — v2.0.0 corrected an inverted position table | Choke drives the wrong way; failsafe engages instead of releasing | Bench-verify item 4 of the checklist before operational use. This is the single highest-priority open item. |
| **GPIO 5 is a strapping pin** | DOWN relay clicks on every reset and watchdog reboot | Documented in `config.h` and both docs; move the relay to a non-strapping GPIO if unacceptable |
| **Brownout detector re-enabled** | A marginal 5 V rail now reset-loops | Troubleshooting entry points at the supply; fix the rail rather than the symptom |
| **Assumed servo travel time** | A servo fighting a stiff linkage is reported settled while still moving | 200 ms is conservative for an unloaded SG90; position feedback is on the roadmap |
| **No replay or authentication** | An in-range attacker can spoof the master and command the actuator | Trusted-environment assumption; ESP-NOW AES-128 is the additive fix if that stops holding |
| **RF interference on channel 1** | Failsafe trips intermittently | Failsafe trip is the safe outcome; range and interference procedures are documented but not yet run |
| **No stall detection** | A jammed actuator keeps a relay energised until the operator releases | The actuator's own limit switches are relied on; current sensing is on the roadmap |
| **Compile-time role lock** | Flashing the wrong role to a board yields two healthy-looking nodes that never link | Pairing procedure identifies boards by MAC, not by COM port |

## Open Questions

1. **Servo direction:** does `CHOKE_ON` engage the choke on the physical
   linkage? Must be answered on hardware before operational use.
2. **GPIO 5 relay click:** does it actually occur on this relay module, and
   does it move the actuator far enough to matter?
3. **Working range:** unmeasured. What distance does the link hold in the
   real installation, with the enclosure and metalwork in place?
4. **Trim entry:** `calibration_save()` has no caller. Is a serial command
   interface warranted, or is reflashing with edited defaults sufficient?
5. **Failsafe window:** is 2 s the right number for this actuator, or should
   it be shorter now that the loop is non-blocking and the link is faster to
   detect loss?
