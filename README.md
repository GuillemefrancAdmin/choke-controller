# Wireless Choke Controller

A two-node ESP-NOW link between a panel and an engine bay. The **master**
reads the operator's switches; the **slave** drives a choke servo and a pair
of linear-actuator relays. Both nodes run the same source tree, built twice
with a different `NODE_ROLE`.

If the slave stops hearing from the master, it releases the choke and opens
both relays. That failsafe is the point of the system; everything else exists
to serve it.

- **Boards:** 2 x ESP32-D0WD-V3 DevKit (`esp32dev`)
- **Link:** ESP-NOW, channel 1, unencrypted, MAC-paired
- **Toolchain:** PlatformIO, `espressif32@7.1.0`, Arduino framework

## How it works

The master samples its switches every 5 ms with a 20 ms debounce and
transmits at 10 Hz. A change is sent as a four-frame burst 5 ms apart so a
single collision cannot swallow it. The slave applies the last command it
received and returns a 1 Hz acknowledgement.

Neither loop blocks. The ESP-NOW receive callback validates a frame and drops
it in a mailbox; all actuation happens on the main loop, because the callback
runs on the WiFi task and stalling it drops packets.

Two independent timeouts guard the link:

| Timeout | Node | Window | Effect |
|---|---|---|---|
| `FAILSAFE_TIMEOUT_MS` | slave | 2 s | choke released, relays open, red LED blinks |
| `LINK_TIMEOUT_MS` | master | 5 s | red LED blinks |

The slave's window is the shorter one deliberately: the actuator goes safe
before the panel admits there is a problem.

A task watchdog reboots either board if its loop stalls for 5 s. A reboot
re-runs `setup()`, which parks the outputs in the safe state.

## Wire format

13 bytes, little-endian, defined in [protocol.h](src/protocol.h).

| Field | Bytes | Notes |
|---|---|---|
| `version` | 1 | `PROTOCOL_VERSION`; mismatched frames are dropped |
| `kind` | 1 | `PKT_COMMAND` (master to slave) or `PKT_ACK` (slave to master) |
| `choke` | 1 | `CHOKE_OFF` / `CHOKE_ON` |
| `actuator` | 1 | `ACTUATOR_STOP` / `ACTUATOR_UP` / `ACTUATOR_DOWN` |
| `message_id` | 4 | per-sender sequence counter |
| `uptime_ms` | 4 | sender uptime, diagnostics only |
| `crc8` | 1 | CRC-8/SMBUS over the preceding 12 bytes |

A frame is accepted only if it comes from the paired MAC and passes CRC,
version, kind and range checks. Anything else increments the rejection
counter reported in the 10-second status line.

**Both boards must be flashed together.** Bump `PROTOCOL_VERSION` whenever
the struct changes, so a half-upgraded pair refuses to talk rather than
misinterpreting fields.

## Pin mapping

Peer MAC addresses are compile-time constants in [config.h](src/config.h)
(`MASTER_MAC` / `SLAVE_MAC`). Reflash both nodes if you swap a board.

### Indicator LEDs - identical on both nodes

| GPIO | LED | Meaning |
|---|---|---|
| 13 | green | steady on while the link is up |
| 14 | blue | choke engaged |
| 16 | yellow | flashes on every 5th packet |
| 17 | - | actuator commanded UP |
| 18 | - | actuator commanded DOWN |
| 21 | red | blinks at 1 Hz in fault |

The panel has exactly two modes. In fault every LED is dark except the red
one; otherwise the red one is dark. An unlit panel is never ambiguous.

A fault stays displayed for at least 3 s (`LED_FAULT_MIN_MS`) so a link
flapping at the edge of range does not produce an unreadable strobe.

### Master - switch inputs

All switches close to GND against an internal pull-up.

| GPIO | Component | Function |
|---|---|---|
| 2 | SPST toggle | closed = choke ON |
| 4 | On-Off-On, one throw | closed = actuator UP |
| 19 | On-Off-On, other throw | closed = actuator DOWN |

If both actuator throws read closed the harness is faulty, and the firmware
commands STOP rather than guessing.

### Slave - outputs

| GPIO | Component | Function |
|---|---|---|
| 25 | SG90 servo signal | LEDC PWM, 50 Hz, 10-bit |
| 4 | UP relay | HIGH energises |
| 5 | DOWN relay | HIGH energises |

Servo positions are 1000 us released (0 deg) and 1500 us engaged (90 deg),
each adjustable by a per-unit trim stored in NVS.

On a direction reversal both relay coils are opened for `RELAY_DEADTIME_MS`
(50 ms) before the other closes, so the pair is never driven in both
directions at once.

> **GPIO 5 is a strapping pin.** The bootloader holds it high for roughly
> 200 ms before `setup()` runs, so the DOWN relay may click on every reset.
> Move that relay to a non-strapping pin if a reset-time twitch is not
> acceptable on your hardware.

## Configuration

Pins and timings live in [config.h](src/config.h) so they show up in a diff.
The only thing kept in flash is the per-unit servo trim, which is the only
thing that legitimately differs between two boards running the same firmware.

| NVS key | Namespace | Type | Default | Meaning |
|---|---|---|---|---|
| `pwm_trim_off` | `choke_config` | `int16` | 0 | us added to the released position |
| `pwm_trim_on` | `choke_config` | `int16` | 0 | us added to the engaged position |

Trimmed pulse widths are clamped to 500-2500 us. See
[calibration.h](src/calibration.h).

## Build

```bash
pio run                          # both release targets
pio run -e master -t upload      # flash the panel node
pio run -e slave  -t upload      # flash the engine-bay node
pio device monitor               # 115200 baud
```

| Environment | Role | Logging | Notes |
|---|---|---|---|
| `master` | master | INFO | 460800 baud upload |
| `slave` | slave | INFO | 115200 baud upload |
| `master-debug` | master | DEBUG | `-g`, debug symbols |
| `slave-debug` | slave | DEBUG | `-g`, debug symbols |

Log level is fixed at compile time, so suppressed calls and their format
strings are stripped from the binary. Optimisation is left at the platform
default (`-Os`); see the comment in [platformio.ini](platformio.ini) for why
overriding it is not worth the flash.

Both release targets build clean under `-Wall -Wextra`.

## Source layout

| File | Responsibility |
|---|---|
| [config.h](src/config.h) | every pin, timing and peer MAC |
| [protocol.h](src/protocol.h) / [.cpp](src/protocol.cpp) | shared states, wire format, CRC |
| [link.h](src/link.h) / [.cpp](src/link.cpp) | ESP-NOW transport and liveness |
| [inputs.h](src/inputs.h) / [.cpp](src/inputs.cpp) | master: non-blocking debounce |
| [outputs.h](src/outputs.h) / [.cpp](src/outputs.cpp) | slave: servo PWM and relays |
| [failsafe.h](src/failsafe.h) / [.cpp](src/failsafe.cpp) | slave: loss-of-signal |
| [indicators.h](src/indicators.h) / [.cpp](src/indicators.cpp) | the six LEDs, both roles |
| [calibration.h](src/calibration.h) / [.cpp](src/calibration.cpp) | servo trim in NVS |
| [log.h](src/log.h) | compile-time-levelled serial logging |
| [main.cpp](src/main.cpp) | setup and loop for each role |

Role-specific declarations sit behind `#if NODE_ROLE == ...` in their
headers, so calling into the wrong half is a compile error rather than a
silently stubbed no-op.

## Troubleshooting

**Slave sits in fault and never clears.** It has not received a valid frame.
Check that both boards were flashed from the same commit - a
`PROTOCOL_VERSION` mismatch is silent apart from the rejection counter in the
status line. Then check `MASTER_MAC` / `SLAVE_MAC` against the MAC each board
prints at boot.

**Rejection counter climbing.** Frames are arriving from the right MAC but
failing CRC or version. Mixed firmware, or genuine RF corruption at range.

**Board reboots in a loop.** Brownout. Measured on this hardware: with the
detector armed, the slave reset roughly every two seconds the moment
`link_init()` keyed the WiFi amplifier, and the pair could not link at all.
The detector is therefore disabled by the `DISABLE_BROWNOUT_DETECTOR` flag in
`platformio.ini`, and both nodes log a warning at boot saying so.

That is a workaround, not a fix. The ESP32 arms the detector at the lowest
threshold it offers (~2.43 V), so there was nothing left to tune - a rail
collapsing that far is a supply problem. Until the 5 V rail is verified to
hold through a transmit burst, a board that browns out mid-command resumes
from an undefined state rather than resetting into the safe one; the task
watchdog and the failsafe are what stand between that and a stuck output.
Remove the flag once the supply is sorted.

**Servo hunts or buzzes at an end stop.** Trim it via `calibration_save()`;
the mechanical stop is probably inside the commanded travel.

## License

Proprietary - internal use only.
