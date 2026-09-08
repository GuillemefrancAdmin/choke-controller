## Why

This project replaces mechanical control linkages and long cable runs between
an operator panel and an engine bay with a low-latency wireless link. Two
ESP32 nodes communicate peer-to-peer over ESP-NOW: the panel node reads the
operator's switches, and the engine-bay node drives a choke servo and a
linear-actuator relay pair.

The loss-of-signal failsafe is the reason the system is built the way it is.
Every other decision — the transmission schedule, the non-blocking loops, the
two-mode LED panel — exists to make that failsafe trustworthy and legible.

## What Changes

- **Master node:** reads an SPST choke toggle and a centre-off three-position
  actuator switch with 20 ms non-blocking debounce, and transmits the
  operator's intent at 10 Hz with a four-frame burst on every change.
- **Slave node:** drives an SG90 servo over LEDC PWM for the choke and a
  break-before-make relay pair for the linear actuator, applying the last
  command received.
- **Failsafe:** 2 s without an accepted command releases the choke and opens
  both relays. The state is derived from the link's own receive timestamp, so
  there is no second timer to drift out of step with it.
- **Wire format:** a 13-byte packed frame carrying a protocol version, a
  direction discriminator and a CRC-8, so corrupt frames and mismatched
  firmware are rejected rather than acted on.
- **Indicators:** six LEDs on both nodes driven by one shared module, with
  exactly two panel modes — fault, and not.
- **Supervision:** the ESP-IDF task watchdog reboots either board if its loop
  stalls; the reboot re-runs the safe-state initialisation.
- **Firmware architecture:** compile-time role selection, role-specific
  declarations behind `#if NODE_ROLE`, and strict separation between the
  ESP-NOW callbacks and everything that actuates.
- **Build:** PlatformIO dual-target with debug variants, clean under
  `-Wall -Wextra`.

## Capabilities

### New Capabilities

- `esp-now-wireless-link`: MAC-paired peer-to-peer ESP-NOW on a pinned
  channel. 10 Hz command heartbeat, four-frame burst on change, 1 Hz
  acknowledgement. Frames carry a protocol version and CRC-8 and are accepted
  only from the paired peer.
- `master-gpio-switch-input`: non-blocking debounce over a choke toggle
  (GPIO 2) and a centre-off actuator switch (GPIO 4 / GPIO 19), sampling once
  per loop pass rather than blocking to sample.
- `slave-servo-pwm-control`: 50 Hz LEDC PWM on GPIO 25 mapping the choke to
  1000 µs (released) and 1500 µs (engaged), plus a break-before-make relay
  pair on GPIO 4 / GPIO 5 with a 50 ms reversal dead time. Non-blocking
  throughout.
- `failsafe-loss-of-signal`: 2 s loss-of-signal detection driving both outputs
  to their safe state, tripped at boot and re-asserted every loop pass while
  active.
- `system-nvm-configuration`: NVS storage for the two per-unit servo trims —
  the only values that legitimately differ between two boards running
  identical firmware.
- `firmware-build-infrastructure`: PlatformIO project with master and slave
  targets plus debug variants, compile-time log levelling, and zero-warning
  builds under `-Wall -Wextra`.

### Modified Capabilities

*None — this is a new system with no existing capabilities modified.*

## Impact

- **Code:** ~1450 lines of C++ across ten modules in `src/`
- **Hardware:** ESP32-D0WD-V3 DevKit (×2), SG90 servo (×1), 12 V linear
  actuator with a 2-channel relay module (×1), SPST toggle (×1), On-Off-On
  centre-off toggle (×1), 12 LEDs, 5 V regulation
- **Build dependencies:** PlatformIO, `espressif32@7.1.0`, Arduino framework,
  Python 3.7+ (esptool)
- **Affected APIs:** ESP-NOW, LEDC PWM, NVS, ESP-IDF task watchdog
- **System assumptions:** trusted RF environment; unencrypted and
  unauthenticated traffic acceptable; a 2 s failsafe window is
  safety-acceptable for this actuator
- **Known hardware limitation:** GPIO 5 is an ESP32 strapping pin held high
  by the bootloader, so the DOWN relay is expected to click on every reset
- **Verification status:** the firmware builds clean and is flashed, but the
  bench checklist has not been run. The v2.0.0 refactor corrected an inverted
  servo position table, so choke direction must be confirmed on hardware
  before operational use.
