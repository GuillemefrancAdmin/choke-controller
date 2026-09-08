# System Specification: Wireless Choke Controller (ESP-NOW)

**Target Platform:** Visual Studio Code + PlatformIO
**Hardware Platform:** Espressif ESP32-D0WD-V3 DevKit (x2), `board = esp32dev`
**Actuators:** TowerPro SG90 micro servo (choke) + 12 V linear actuator via relay pair
**Power Infrastructure:** 12 V DC input, regulated to 5 V
**Protocol:** ESP-NOW, unencrypted, MAC-paired peer-to-peer (2.4 GHz)
**Firmware Version:** 2.0.0
**Protocol Version:** 1
**Status:** Implemented; bench verification outstanding (see §6.3)
**Last Updated:** 2026-09-07

---

## 1. Executive Summary

A two-node wireless control system replacing mechanical linkages and long
cable runs between an operator panel and an engine bay.

* **Master node:** reads a choke toggle and a three-position actuator switch,
  and transmits the operator's intent over ESP-NOW.
* **Slave node:** drives an SG90 servo for the choke and a relay pair for the
  linear actuator, and falls back to a safe state if commands stop arriving.

The loss-of-signal failsafe is the primary safety property of the system.
Everything else in this document exists to serve it.

**Reliability envelope:** designed for trusted, private RF environments.
Traffic is unencrypted and unauthenticated. Frames are accepted only from the
paired MAC address and only if they pass a CRC and protocol-version check;
this is integrity protection, not security. Do not deploy where a hostile
transmitter is part of the threat model.

---

## 2. Hardware Architecture & Wiring

### 2.1 Master Node (Panel Unit)

* **Microcontroller:** ESP32-D0WD-V3 DevKit
* **Power:** 12 V DC regulated to 5 V, supplied to the USB or 5 V pin
* **Inputs:** all switches close to GND against an internal pull-up

| Pin | Component | Function |
|---|---|---|
| `GPIO 2` | SPST toggle | closed = `CHOKE_ON` |
| `GPIO 4` | On-Off-On, one throw | closed = `ACTUATOR_UP` |
| `GPIO 19` | On-Off-On, other throw | closed = `ACTUATOR_DOWN` |
| `GND` | switch commons | ground |

The actuator switch is centre-off: with neither throw closed the commanded
state is `ACTUATOR_STOP`. A centre-off switch cannot close both throws at
once, so if both read closed the harness is faulty and the firmware commands
`ACTUATOR_STOP` rather than guessing a direction.

### 2.2 Slave Node (Engine Bay Unit)

* **Microcontroller:** ESP32-D0WD-V3 DevKit
* **Power:** 12 V DC regulated to 5 V, minimum 2 A peak for the servo

| Pin | Component | Function |
|---|---|---|
| `GPIO 25` | SG90 signal | LEDC PWM, 50 Hz, 10-bit |
| `GPIO 4` | UP relay drive | HIGH energises |
| `GPIO 5` | DOWN relay drive | HIGH energises |
| `5V` | SG90 red | servo supply, tapped from the 5 V bus |
| `GND` | SG90 brown, relay commons | shared ground |

> **GPIO 5 is an ESP32 strapping pin.** The bootloader holds it high for
> roughly 200 ms before `setup()` runs, so the DOWN relay is likely to click
> on every reset and on every watchdog reboot. This is a known hardware
> limitation of the current pin assignment, not a firmware defect. Move that
> relay to a non-strapping GPIO if a reset-time twitch is unacceptable.

Relay drive pins are logic-level outputs. They must drive a transistor or an
opto-isolated relay module, never a coil directly.

### 2.3 Indicator LEDs (both nodes, identical)

| Pin | LED | Meaning |
|---|---|---|
| `GPIO 13` | green | steady on while the link is up |
| `GPIO 14` | blue | choke engaged |
| `GPIO 16` | yellow | flashes for 100 ms on every 5th packet |
| `GPIO 17` | — | actuator commanded UP |
| `GPIO 18` | — | actuator commanded DOWN |
| `GPIO 21` | red | blinks at 1 Hz while in fault |

The panel has exactly two modes. In fault every LED is dark except the red
one; outside fault the red one is dark. An unlit panel is never ambiguous
about which mode it is in.

A fault stays displayed for at least 3 s (`LED_FAULT_MIN_MS`) so that a link
flapping at the edge of range produces a readable indication rather than a
strobe.

At power-on all six LEDs blink together for two seconds, which doubles as a
lamp test.

### 2.4 Power Supply Specifications

| Parameter | Value |
|---|---|
| Input voltage | 12 V ±10 % (10.8–13.2 V) |
| Output voltage | 5.0 V ±5 % (4.75–5.25 V) |
| Output current | 2.0 A continuous, 2.5 A peak (servo stall) |
| Protection | 1 A fast-blow fuse on the 12 V input |

**Decoupling**

* Regulator input (12 V): 47 µF electrolytic + 0.1 µF ceramic
* Regulator output (5 V): 10 µF electrolytic + 0.1 µF ceramic
* ESP32 power pins: 100 nF ceramic per rail
* Servo supply: bulk capacitance close to the servo, sized for the inrush

**Wiring**

| Run | Minimum gauge |
|---|---|
| 12 V input | AWG 18 |
| 5 V to ESP32 | AWG 22 |
| 5 V to servo | AWG 20 |
| Ground return | AWG 20, star-grounded at the power entry |

**Brownout.** The ESP32 arms its brownout detector at the lowest threshold the
part offers (sdkconfig `LVL_SEL_0`, ~2.43 V). On the current bench hardware it
fires reproducibly the instant `link_init()` keys the WiFi power amplifier,
rebooting the slave roughly every two seconds and leaving the pair unable to
link. Measured: 5 resets in 13 s.

It is therefore disabled by the `DISABLE_BROWNOUT_DETECTOR` build flag, and
both nodes log a warning at boot saying so. **This is a workaround.** A rail
that collapses below 2.43 V is a supply defect, and with the detector off a
board that browns out mid-command resumes from an undefined state rather than
resetting into the safe one. The task watchdog (§5.5) and the failsafe (§5.4)
are the remaining protection. Verify the 5 V rail under a transmit burst and
remove the flag.

### 2.5 Servo Mechanical

* Standard 3-wire RC servo connector: brown/red/orange = GND/5 V/signal
* Travel used: 0° (choke released) to 90° (choke engaged)
* Mount so that the mechanical stops sit outside the commanded pulse range;
  a servo buzzing at an end stop is stalled against its own linkage

---

## 3. Communication Protocol

### 3.1 Network Configuration

| Parameter | Value |
|---|---|
| Protocol | ESP-NOW over 802.11, station mode |
| Channel | 1 (2.412 GHz), pinned by `esp_wifi_set_channel()` |
| Encryption | none |
| Modem sleep | disabled (`WiFi.setSleep(false)`) |
| Pairing | hardcoded MACs, `MASTER_MAC` / `SLAVE_MAC` in `config.h` |

Both nodes pin their channel explicitly. Without that, a node can inherit
whatever channel a previous WiFi association left behind and silently fail to
hear its peer.

Current pairing:

| Node | MAC |
|---|---|
| Master | `04:B2:47:97:C3:6C` |
| Slave | `04:B2:47:97:C9:64` |

Each board prints its own MAC at boot. Swapping a board means editing
`config.h` and reflashing both.

### 3.2 Packet Definition

13 bytes, packed, little-endian. Defined in `src/protocol.h`.

| Offset | Field | Type | Notes |
|---|---|---|---|
| 0 | `version` | `uint8_t` | `PROTOCOL_VERSION`, currently 1 |
| 1 | `kind` | `uint8_t` | `PKT_COMMAND` (0x01) or `PKT_ACK` (0x02) |
| 2 | `choke` | `uint8_t` | `CHOKE_OFF` (0) or `CHOKE_ON` (1) |
| 3 | `actuator` | `uint8_t` | `ACTUATOR_STOP` (0), `UP` (1), `DOWN` (2) |
| 4–7 | `message_id` | `uint32_t` | per-sender sequence counter |
| 8–11 | `uptime_ms` | `uint32_t` | sender uptime, diagnostics only |
| 12 | `crc8` | `uint8_t` | CRC-8/SMBUS (poly 0x07, init 0x00) over bytes 0–11 |

A `static_assert` in `protocol.h` fails the build if this struct ever stops
being 13 bytes.

`kind` distinguishes the two directions so that a command and an
acknowledgement can never be confused for one another, independently of the
MAC filter.

**Version discipline.** Bump `PROTOCOL_VERSION` whenever the struct changes
and flash both boards together. A half-upgraded pair then refuses to talk —
visible as a climbing rejection counter — instead of silently misreading
fields.

### 3.3 Acceptance Rules

A received frame is acted on only if all of the following hold. Failing any
of them increments the rejection counter reported in the status line.

1. Source MAC equals the configured peer (checked first; non-peer frames are
   dropped without counting)
2. Length is exactly 13 bytes
3. CRC-8 matches
4. `version` equals `PROTOCOL_VERSION`
5. `kind` is the one this node expects
6. `choke` and `actuator` are within their enum ranges

### 3.4 Transmission Schedule

| Direction | Rate | Constant |
|---|---|---|
| Master → slave, steady state | 10 Hz | `ESPNOW_HEARTBEAT_MS` = 100 |
| Master → slave, on change | 4 frames, 5 ms apart | `ESPNOW_BURST_COUNT`, `ESPNOW_BURST_GAP_MS` |
| Slave → master | 1 Hz | `ESPNOW_ACK_INTERVAL_MS` = 1000 |

The change burst is not blocking. `link_send_command()` sends the first frame
and queues the remainder; `link_task()` releases them from the main loop at
5 ms spacing. Each retransmit carries a fresh `message_id`, so the serial log
distinguishes a retransmit from a duplicate delivery.

The slave withholds its acknowledgement while the failsafe is tripped. The
master therefore reports the link as down whenever the slave is not actually
under command, rather than whenever the radio happens to be working.

### 3.5 Liveness and Timeouts

| Timeout | Node | Window | Effect |
|---|---|---|---|
| `FAILSAFE_TIMEOUT_MS` | slave | 2 s | outputs safe, red LED blinks |
| `LINK_TIMEOUT_MS` | master | 5 s | red LED blinks |

The slave's window is deliberately the shorter of the two: the actuator goes
safe before the panel admits there is a problem. A panel that shows a fault
is therefore always reporting a condition the slave has already acted on.

Both are derived from a single timestamp — the moment the last accepted frame
arrived — so there is no second timer to drift out of step with the first.

### 3.6 Range

Range has **not** been measured for this build. The 2.4 GHz link with onboard
PCB antennas should be usable at tens of metres line-of-sight, but treat that
as an expectation to test (§7.2), not a specification.

---

## 4. Servo Control & Actuation

### 4.1 PWM Signal

| Parameter | Value |
|---|---|
| Peripheral | LEDC channel 0 |
| Frequency | 50 Hz (20 ms period) |
| Resolution | 10-bit (duty 0–1023, ~19.6 µs per step) |
| Released (0°) | 1000 µs, duty 51 |
| Engaged (90°) | 1500 µs, duty 76 |

Duty is computed from the pulse width at runtime — `pulse × 1023 / 20000` —
rather than stored as a second constant, so a trim change cannot leave the
two out of step.

### 4.2 Calibration & Trim

Two per-unit trims are held in NVS and added to the corresponding end
position:

| NVS key | Namespace | Type | Default | Applies to |
|---|---|---|---|---|
| `pwm_trim_off` | `choke_config` | `int16` | 0 | released position |
| `pwm_trim_on` | `choke_config` | `int16` | 0 | engaged position |

Trimmed pulse widths are clamped to 500–2500 µs, so a corrupt or absurd
stored value cannot command the servo past its travel.

The trims are the only thing kept in flash, because they are the only thing
that legitimately differs between two boards running identical firmware.
Everything else lives in `config.h`, where a change is visible in a diff.
Write them with `calibration_save()`.

### 4.3 Position Reporting

The firmware has no position feedback. `outputs_command_choke()` writes the
new duty and starts a `SERVO_TRAVEL_MS` (200 ms) timer; the position is
reported as settled only once that timer expires. The blue choke LED and the
acknowledgement frame both report the settled position, so neither claims the
choke has moved before it plausibly could have.

This is an assumption about travel time, not a measurement. A servo fighting
a stiff linkage will be reported as settled while still moving.

### 4.4 Actuator Relays

The relay pair forms a direction-reversing bridge. Closing both at once is a
fault, so:

* `relays_write()` always opens both coils before energising either
* A reversal (UP→DOWN or DOWN→UP) opens both for `RELAY_DEADTIME_MS` (50 ms)
  before the new contact closes
* A repeated command for the state already requested is ignored, including
  mid-changeover, so the 10 Hz heartbeat cannot keep resetting or
  short-circuiting the dead time

There is no stall or end-of-travel detection. The actuator's own limit
switches are expected to handle that.

---

## 5. Software Architecture

### 5.1 Compilation Targets

Role is selected at compile time by `-D NODE_ROLE=MASTER|SLAVE`. Role-specific
declarations sit behind `#if NODE_ROLE == ...` in their own headers, so
calling into the wrong half of the firmware is a compile error rather than a
silently stubbed no-op.

| File | Responsibility |
|---|---|
| `config.h` | every pin, timing and peer MAC |
| `protocol.h` / `.cpp` | shared states, wire format, CRC |
| `link.h` / `.cpp` | ESP-NOW transport and liveness |
| `inputs.h` / `.cpp` | master: non-blocking debounce |
| `outputs.h` / `.cpp` | slave: servo PWM and relays |
| `failsafe.h` / `.cpp` | slave: loss-of-signal |
| `indicators.h` / `.cpp` | the six LEDs, both roles |
| `calibration.h` / `.cpp` | servo trim in NVS |
| `log.h` | compile-time-levelled serial logging |
| `main.cpp` | setup and loop for each role |

### 5.2 Execution Model

Arduino `setup()` / `loop()` on the standard loop task. No custom FreeRTOS
tasks. Both loops run every 5 ms and **nothing in either loop blocks**.

The master loop:

1. sample the switches (one read per pin, no waiting)
2. service any queued retransmit
3. transmit on change, else on the heartbeat interval
4. update the LEDs

The slave loop:

1. service the link
2. take the most recent command, if any, and apply it
3. evaluate the failsafe
4. advance servo-travel and relay dead-time timers
5. acknowledge on the 1 Hz interval
6. update the LEDs

### 5.3 Concurrency

The ESP-NOW send and receive callbacks run on the WiFi task, not on the loop
task and not in a true ISR. They are kept to the minimum:

* `on_received()` validates the frame, copies it into a single-slot mailbox
  under a `portMUX` spinlock, timestamps it, and returns
* `on_sent()` bumps an activity counter

**All actuation happens on the loop task.** Nothing on a callback path
touches the servo, the relays or a `delay()`. Blocking the WiFi task drops
packets, which on this system means dropping commands.

Comms activity is counted rather than flagged, so a burst arriving between
two LED updates is not collapsed into a single flash.

### 5.4 Failsafe Implementation

The failsafe is derived state, not a separate timer:

```
tripped  ==  (time since last accepted frame >= FAILSAFE_TIMEOUT_MS)
```

It starts tripped at boot — a slave that has never heard from the master is
in exactly the position of one that has lost a working link — and it
re-asserts the safe state on every loop pass while tripped, so a command
accepted just before the trip cannot leave an output energised.

There is no hardware timer and no ISR. The previous design used one, but the
failsafe action needs loop context anyway, so the timer bought nothing and
cost an ISR-visible `volatile` flag.

Recovery is automatic: the first accepted frame clears the trip, and the next
command is applied normally. Because `outputs_command_choke()` compares
against the last *commanded* position, a choke command that was already
active before the outage is re-applied correctly after it.

### 5.5 Supervision

The ESP-IDF task watchdog is armed over the loop task at
`TASK_WDT_TIMEOUT_S` (5 s) with `panic = true`. A stalled loop reboots the
board; the reboot re-runs `setup()`, which parks the outputs in the safe
state. It is armed after the two-second lamp test, so the boot sequence
cannot trip it.

If the watchdog cannot be armed, that is logged at ERROR level rather than
passing silently — unsupervised is a condition worth seeing in the log.

### 5.6 Logging

`log.h` provides `LOGE` / `LOGW` / `LOGI` / `LOGD` over `ets_printf`, which
writes to the ROM UART driver and needs no buffer, mutex or initialised
`Serial` object.

The level is fixed at compile time via `-D LOG_LEVEL=...`, so suppressed
calls and their format strings are removed from the binary rather than
tested at runtime.

---

## 6. Deployment & Configuration

### 6.1 Build & Flash

```bash
pio run                          # both release targets
pio run -e master -t upload      # flash the panel node
pio run -e slave  -t upload      # flash the engine-bay node
pio device monitor               # 115200 baud
```

| Environment | Role | Logging | Upload |
|---|---|---|---|
| `master` | master | INFO | 460800 baud |
| `slave` | slave | INFO | 115200 baud |
| `master-debug` | master | DEBUG | 460800 baud, `-g` |
| `slave-debug` | slave | DEBUG | 115200 baud, `-g` |

Both release targets build clean under `-Wall -Wextra`.

Optimisation is left at the platform default (`-Os`). Overriding it in
`build_flags` has no effect, because espressif32 appends its own `-Os` after
them, and the `build_unflags` needed to displace it also strips `-Os` from
the framework sources at a cost of roughly 39 KB of flash.

### 6.2 Pairing

Identify each board by MAC before flashing — do not assume a COM port
mapping, which changes when boards are re-enumerated:

```bash
esptool.py --port COMn read_mac
```

Match the result against `MASTER_MAC` and `SLAVE_MAC` in `config.h`, then
flash the matching role. Getting this backwards produces two nodes that boot
cleanly, blink correctly, and never talk to each other.

### 6.3 Verification Checklist

**None of the following has been run against this firmware build.** The
refactor to v2.0.0 changed the servo direction mapping, so item 4 in
particular must pass before the system goes near an engine.

| # | Test | Pass criterion |
|---|---|---|
| 1 | Power-on, both nodes | 5 V rail within 4.75–5.25 V under load |
| 2 | Lamp test | all six LEDs blink together for ~2 s at boot |
| 3 | Link established | green LED steady on both nodes within a few seconds |
| 4 | **Choke direction** | `CHOKE_ON` engages the choke; `CHOKE_OFF` releases it |
| 5 | Choke latency | servo begins moving within ~200 ms of the switch |
| 6 | Actuator UP / DOWN | correct relay energises; correct direction LED lights |
| 7 | Actuator reversal | UP→DOWN passes through ~50 ms with both relays open |
| 8 | Failsafe trip | power off master; slave releases choke and opens both relays within 2 s; red LED blinks |
| 9 | Failsafe recovery | power master back on; slave resumes control; red LED clears |
| 10 | Repeated cycles | three trip/recover cycles with no hang, no stuck relay |
| 11 | Rejection counter | stays at 0 in the 10 s status line during normal operation |
| 12 | Reset behaviour | note whether the DOWN relay clicks on reset (see §2.2) |

---

## 7. Testing & Environment

### 7.1 Operating Environment

| Parameter | Value |
|---|---|
| Temperature | −10 °C to +60 °C (ESP32 commercial range) |
| Humidity | non-condensing |
| Enclosure | sealed enclosure recommended for the engine-bay node |
| RF | private/trusted 2.4 GHz environment |

The engine-bay node shares an environment with ignition noise and a switching
12 V supply. Keep the relay drive wiring away from the servo signal line.

### 7.2 Procedures To Run

**Range.** With both nodes powered and the master transmitting, walk the
slave out in a straight line. Watch the slave's status line for the rejection
counter and the master's green LED. Record the distance at which the failsafe
begins tripping intermittently, and treat half of it as the working range.

**Interference.** Repeat with a 2.4 GHz WiFi access point active on channel 1
near the slave. The system should degrade into intermittent failsafe trips,
not into incorrect actuation.

**Supply sag.** Scope the 5 V rail while the radio transmits and the servo
moves. The detector is currently disabled because the rail was collapsing
below 2.43 V on WiFi keying; the goal is to find and fix that so the flag can
be removed. This is the highest-priority hardware item.

**Timing.** With `LOG_LEVEL_DEBUG`, compare the master's command log
timestamp against the slave's servo log timestamp. End-to-end command
latency should be dominated by the 200 ms servo travel, not by the link.

### 7.3 Design Targets

Targets, not measurements. Nothing in this table has been verified for this
build.

| Metric | Target |
|---|---|
| Command latency, switch to servo motion | < 300 ms |
| Failsafe trip time | 2.0 s +0.1 / −0.0 |
| Packet acceptance rate at working range | > 95 % |
| Continuous operation without reset | indefinite |

---

## 8. Debugging & Telemetry

### 8.1 Serial Output

115200 baud, 8N1. Every line is timestamped with `millis()`.

Boot:

```
[       0] INFO Choke controller v2.0.0, role MASTER, protocol v1
[    2050] INFO Inputs ready: choke=GPIO2 up=GPIO4 down=GPIO19, debounce 20ms
[    2051] INFO Initial position: choke=OFF actuator=STOP
[    2180] INFO ESP-NOW up on channel 1. self=04:B2:47:97:C3:6C peer=04:b2:47:97:c9:64
[    2181] INFO Master ready
[    2182] INFO Task watchdog armed, 5s
```

Status, every 10 s on both nodes:

```
[   12345] INFO choke=ON actuator=STOP link=up rejected=0
```

`rejected` is the count of frames that arrived from the paired MAC and failed
CRC, version, kind or range validation. It should stay at zero. A climbing
value means either mismatched firmware between the two boards or genuine RF
corruption at range.

### 8.2 LED Indications

See §2.3. Summarised as a diagnostic:

| Panel appearance | Meaning |
|---|---|
| All six blinking together | boot lamp test, first 2 s |
| Red blinking, all others dark | fault: link down, or failsafe tripped |
| Green steady, red dark | link up, normal operation |
| Green steady, blue on | choke engaged |
| Yellow flashing | packets flowing (every 5th) |
| Everything dark | no power, or firmware not running |

### 8.3 Telemetry (not implemented)

The `uptime_ms` field is transmitted and validated but not currently used for
anything beyond logging. It is the natural anchor for a future telemetry
channel.

---

## 9. Security Considerations

### 9.1 Threat Model

| Property | Status |
|---|---|
| Confidentiality | none — frames are plaintext and observable |
| Authentication | none — MAC pairing only, and MACs are spoofable |
| Integrity | CRC-8 against corruption, not against a forged frame |
| Replay resistance | none — `message_id` is transmitted but not enforced |
| Availability | an attacker within radio range can trivially jam the link |

The CRC and version fields defend against corrupted frames and mismatched
firmware. They are **not** security controls. An attacker who can transmit on
channel 1 within range can spoof the master's MAC and command the actuator.

Jamming is the least interesting attack, because the system already treats
loss of signal as a safe condition: a jammed link trips the failsafe.

### 9.2 Recommendation

Trusted environments only. If the deployment environment stops being trusted,
the mitigation is ESP-NOW's built-in AES-128 (`peer.encrypt = true` with a
provisioned LMK), plus enforcing `message_id` monotonicity to close the
replay window. Both are additive changes to `link.cpp` and `protocol.cpp`.

---

## 10. Roadmap

**Near term**

* Run the §6.3 verification checklist and record the results here
* Resolve the GPIO 5 strapping-pin behaviour (§2.2)
* Serial command interface for writing servo trims, so `calibration_save()`
  has a caller

**Later**

* Enforce `message_id` monotonicity (rejects replays, detects loss rate)
* ESP-NOW AES-128 encryption with provisioned keys
* Servo position feedback, to replace the assumed 200 ms travel time
* Actuator current sensing for stall detection
* OTA update

---

## 11. Appendices

### A. Bill of Materials

| Item | Qty | Notes |
|---|---|---|
| ESP32-D0WD-V3 DevKit | 2 | `board = esp32dev` |
| TowerPro SG90 servo | 1 | or compatible 9 g standard RC servo |
| 12 V linear actuator | 1 | with integral limit switches |
| Relay module, 2-channel | 1 | opto-isolated, logic-level input |
| SPST toggle switch | 1 | choke |
| On-Off-On toggle switch | 1 | centre-off, actuator |
| 5 mm LEDs | 12 | 6 per node: green, blue, yellow, red, 2 × any |
| LED series resistors | 12 | sized for the LED and 3.3 V drive |
| 5 V regulator, 2 A | 2 | with heatsink |
| Fuse, 1 A fast-blow | 2 | 12 V input |
| Decoupling capacitors | — | see §2.4 |

### B. Wiring Notes

* Star-ground at the power entry; do not daisy-chain grounds through the
  servo
* Keep the servo signal line away from relay drive and 12 V runs
* The relay module needs its own 5 V feed, not the servo's
* Both nodes need their full LED set: the firmware drives all six on both
  roles, and an unlit LED is a diagnostic signal

### C. Reference Documents

* `README.md` — build, pinout, troubleshooting
* `src/config.h` — authoritative pin and timing values
* `src/protocol.h` — authoritative wire format
* ESP-NOW API: <https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32/api-reference/network/esp_now.html>
* ESP32 strapping pins: Espressif ESP32 datasheet, §2.4

### D. Troubleshooting

**Slave sits in fault and never clears.** No valid frame has arrived. Check
that both boards were flashed from the same commit — a `PROTOCOL_VERSION`
mismatch is silent apart from the rejection counter. Then check the MACs each
board prints at boot against `config.h`.

**Two nodes that both look healthy but never link.** Almost always the roles
are flashed to the wrong boards. Verify by MAC (§6.2), not by COM port.

**Rejection counter climbing.** Frames from the right MAC failing CRC or
version. Mixed firmware, or RF corruption at range.

**Board reboots in a loop.** Brownout. Check the 5 V rail under servo load
rather than disabling the detector.

**Board reboots every 5 seconds.** Task watchdog. Something in `loop()` is
blocking — check anything recently added to the loop path.

**Servo moves the wrong way.** The v2.0.0 refactor corrected an inverted
position table. If the direction is now wrong for the linkage, reverse it
mechanically or swap the two pulse constants in `config.h` — do not
reintroduce the inversion in `outputs.cpp`.

**Servo buzzes at an end stop.** The linkage is reaching its stop before the
servo reaches the commanded pulse. Trim it in.

**A relay clicks on every reset.** Expected on GPIO 5; see §2.2.

---

## 12. Glossary

| Term | Meaning |
|---|---|
| **ESP-NOW** | Espressif connectionless 2.4 GHz protocol; no association, no IP |
| **Master** | The panel node; reads switches, transmits intent |
| **Slave** | The engine-bay node; drives the servo and relays |
| **Choke** | The servo-actuated engine choke; `CHOKE_ON` = engaged |
| **Actuator** | The 12 V linear actuator, driven UP/DOWN via relays |
| **Failsafe** | Slave state entered after 2 s without a command; outputs safe |
| **Fault** | Panel indication: red LED blinking, all others dark |
| **Dead time** | The 50 ms both relays are open during a direction reversal |
| **Trim** | Per-unit microsecond offset applied to a servo end position |
| **LEDC** | The ESP32 LED-control peripheral, used here as a servo PWM generator |
| **NVS** | ESP-IDF non-volatile key/value store in flash |
| **Task watchdog** | ESP-IDF supervisor that reboots the board if the loop stalls |
| **Strapping pin** | A GPIO the bootloader samples or drives at reset |
