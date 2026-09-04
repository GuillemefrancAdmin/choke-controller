## Context

The project requires replacing mechanical control linkages with wireless actuation over 10–100m range. Two ESP32-C3 SuperMini nodes communicate via ESP-NOW protocol: a master node reads a 3-position selector switch and broadcasts state changes; a slave node receives commands and drives an SG90 servo with automatic failsafe on signal loss.

**Current State:** Specification document (v1.0) complete with full hardware/software requirements. No firmware code exists; build environment not configured.

**Constraints:**
- Compile-time node role selection (no runtime switching)
- Unencrypted ESP-NOW (trusted RF environment only)
- 2-second failsafe timeout must be enforced
- Sub-300ms command latency required
- 5V power supply with <2% voltage regulation
- Servo position accuracy ±6° acceptable

**Stakeholders:** Firmware developers (implement firmware), hardware engineers (validate power supply), test team (verification checklist), end users (cockpit simulator operation).

## Goals / Non-Goals

**Goals:**

1. Establish PlatformIO build environment with master/slave dual-target compilation
2. Implement interrupt-driven GPIO input handler with 20ms debounce and state machine
3. Implement 50 Hz PWM servo control with 1000µs (0°) / 1500µs (90°) mapping
4. Establish ESP-NOW wireless link at 50 Hz heartbeat with 4×retransmit on state change
5. Implement 2-second watchdog failsafe (LOS detection → servo safe position)
6. Provide NVS configuration storage (node role, MAC addresses, PWM trim, debug level)
7. Deliver zero-warning clean build and pass all 10 pre-operation verification tests

**Non-Goals:**

- Encryption or authentication (acceptable for trusted environment)
- Multi-slave support (single master↔slave pair only in v1.0)
- OTA firmware updates (PlatformIO/USB flash only)
- Real-time telemetry dashboard (logging to serial console sufficient)
- Adaptive channel hopping or interference mitigation beyond channel selection
- Servo position feedback (no analog ADC on servo horn in baseline)

## Decisions

### **Decision 1: Compile-Time Node Role (MASTER vs SLAVE)**

**Choice:** Use `#define NODE_ROLE` compile-time constant selected via PlatformIO build flag.

**Rationale:**
- **Simplicity:** Avoids runtime NVS read on startup; conditional compilation reduces code size (~10% per target)
- **Safety:** Prevents accidental role misconfiguration in field (cannot be changed by user without recompile)
- **Alternatives Considered:**
  - Runtime NVS selection: More flexible but adds 50ms startup latency + vulnerability to NVS corruption
  - DIP switch: Requires additional GPIO + physical switch on board; complexity not justified for pairing
- **Decision:** Compile-time define is acceptable; dual PlatformIO environments (`[env:master]` and `[env:slave]`) manage builds

### **Decision 2: Bare-Metal vs FreeRTOS**

**Choice:** Bare-metal Arduino-style main loop with interrupt service routines (no FreeRTOS).

**Rationale:**
- **Scope:** Two simple state machines (master GPIO polling, slave servo control); no multi-tasking contention
- **Resource Overhead:** FreeRTOS adds ~50KB flash + context-switch latency; unnecessary for single-threaded control flow
- **Timing Accuracy:** ISRs provide tighter control for 50 Hz heartbeat and 2s watchdog
- **Alternatives Considered:**
  - FreeRTOS with task-based design: More extensible (future OTA/web dashboard) but overengineered for v1.0
  - Interrupt-only (no main loop): Impossible to implement debug logging/status
- **Decision:** Bare-metal + ISRs optimal for baseline; can migrate to FreeRTOS in Phase 2 if needed

### **Decision 3: 50 Hz Heartbeat + Retransmit Strategy**

**Choice:** 50 Hz periodic transmission (20ms interval); on state change: immediate transmit + 3 retransmits at 5ms spacing (total 15ms) then resume 50 Hz schedule.

**Rationale:**
- **Redundancy:** 4 packets over 15ms reduces single-packet loss from ~5% to ~0.0001% (if independent) → effective 0% loss in typical RF environment
- **Bandwidth:** 50 Hz = 450 bytes/sec of ESP-NOW traffic; well below channel capacity; doesn't interfere with other 2.4 GHz devices
- **Latency:** 20ms heartbeat + servo slew (~180ms for 0°→90°) = total ~200ms end-to-end; acceptable for aircraft simulator
- **Alternatives Considered:**
  - 10 Hz heartbeat: Would miss state changes; requires faster retransmit on change (same total traffic)
  - 100 Hz heartbeat: Unnecessary; increases power consumption and RF congestion
  - Slave ACK protocol: Increases latency and complexity; failsafe timeout handles packet loss adequately
- **Decision:** 50 Hz heartbeat with 4× retransmit burst is optimal for this use case

### **Decision 4: 2-Second Failsafe Timeout**

**Choice:** Hardware watchdog timer (timerBegin/timerAlarmWrite) with 2000ms timeout; trigger: servo moves to CHOKE_OFF (0°) and LED blinks fast.

**Rationale:**
- **Industry Standard:** 2s is common for safety-critical systems (gives pilot time to react in aircraft)
- **RF Characteristics:** 2s >> typical RF recovery time (~50ms); accounts for antenna deadzone/obstacles
- **Simplicity:** Single timer; no complex state machine
- **Alternatives Considered:**
  - 1s timeout: Too aggressive; normal RF dropout (furniture obstacle) would trigger failsafe; not user-friendly
  - 5s timeout: Too long; delayed failsafe on prolonged LOS; unsafe for moving platforms
  - Exponential backoff (adaptive timeout): Complex; difficult to tune; no evidence it's needed
- **Decision:** Fixed 2s timeout is optimal; satisfies safety + usability trade-off

### **Decision 5: PWM Frequency & Pulse Range**

**Choice:** 50 Hz PWM (20ms period); 1000µs pulse = 0°, 1500µs pulse = 90° (standard RC servo range).

**Rationale:**
- **Standard:** SG90 datasheet specifies 50 Hz; 1.0–2.0ms pulse width for 0°–180° travel
- **ESP32-C3 LEDC:** Hardware PWM peripheral (LEDC) supports 50 Hz natively; minimal software overhead
- **Accuracy:** 10-bit resolution → 20µs step granularity; sufficient for ±6° servo accuracy
- **Alternatives Considered:**
  - Software bit-bang PWM: Consumes CPU cycles; jitter risk; rejected
  - Higher frequency (200 Hz): Unnecessary; servo internal controller already filters; increases power
- **Decision:** 50 Hz with standard 1000–1500µs mapping; proven approach

### **Decision 6: MAC Address Pairing Strategy**

**Choice:** Hardcode master/slave MAC addresses in firmware; flash with specific MAC pair after factory testing.

**Rationale:**
- **Security:** Hardcoded MACs prevent accidental RF interference from other devices; simple replay attack protection (message_id sequence counter)
- **Simplicity:** No pairing UI, button combo, or NVS runtime changes needed
- **Field Maintenance:** Requires recompile + reflash for pairing changes; acceptable for professional systems
- **Alternatives Considered:**
  - Runtime NVS pairing mode: More flexible; adds complexity + potential for mis-pairing
  - Button-combo factory reset: Requires GPIO button + state machine; not in v1.0 scope
- **Decision:** Hardcoded MAC addresses in firmware headers; NVS stores as backup for diagnostics

### **Decision 7: NVS Configuration Layout**

**Choice:** Single namespace `choke_config` with keys: `node_role`, `master_mac`, `slave_mac`, `pwm_trim_off`, `pwm_trim_on`, `failsafe_timeout_ms`, `debug_level`.

**Rationale:**
- **Simplicity:** Flat key-value store (no nested objects); avoids JSON parsing overhead
- **Extensibility:** Easy to add new keys (e.g., servo stall current threshold in Phase 2)
- **Defaults:** Hardware init function populates NVS with defaults if keys missing (first-boot safety)
- **Alternatives Considered:**
  - LittleFS file system: Overkill for small config; adds 100KB flash overhead
  - Plain EEPROM: Limited write cycles (~100K); NVS provides wear leveling
- **Decision:** NVS flat namespace is optimal for configuration management

## Risks / Trade-offs

| Risk | Impact | Mitigation |
|------|--------|-----------|
| **RF Interference** (WiFi router on channel 6) | Packet loss >10%; failsafe triggers | Fixed channel 1; add external antenna (Phase 2); operate in controlled RF environment (baseline: trusted lab only) |
| **Servo Stall Current** (mechanical jam) | 500mA draws regulator toward thermal shutdown | 2A regulator provides headroom; servo internal thermal cutoff at ~10s; firmware has no detection (acceptable: jams assumed rare) |
| **Manufacturing Variance** (servo position offsets ±10°) | User must recalibrate each servo | ±20µs PWM trim constants adjustable in code; calibration procedure documented (Section 4.2 of spec); firmware supports NVS storage of trim values |
| **Watchdog False Positive** (momentary RF dropout) | Servo returns to safe position; loss of momentary control | 2s timeout is conservative; brief dropouts common; servo recovers on next packet (user doesn't notice) |
| **Clock Frequency Drift** (aging crystal) | Heartbeat timing drifts >2%; servo movement may lag | ESP32-C3 uses internal 40 MHz oscillator; ±2% spec is maintained over life; no compensation needed |
| **Power Supply Sag** (servo draws 500mA) | Output voltage drops to 4.5V; servo torque reduced | LM7805 within spec at 4.5V min; servo still functional (reduced speed); system doesn't crash; automatic recovery when servo releases |
| **Compile-Time Role Lock** (cannot change master↔slave in field) | If deploying to wrong hardware, must recompile | Acceptable trade-off for simplicity; professional deployment process includes firmware verification; Phase 2 can add runtime NVS toggle if needed |
| **Unencrypted ESP-NOW** (RF eavesdropping) | Attacker learns servo commands; could replay | Acceptable for trusted environment assumption; `message_id` sequence counter mitigates exact replay; Phase 2 adds AES-128 encryption if needed |

## Open Questions

1. **External Antenna:** Will 10–100m range testing show need for external u.FL antenna? (Assumption: internal antenna sufficient for baseline; can add in Phase 2)
2. **Servo Position Feedback:** Should Phase 2 add analog ADC feedback from servo horn position for verification? (Deferred; baseline assumes servo mechanical accuracy sufficient)
3. **Multi-Slave Scaling:** If future use cases need 3+ servo channels, should design support parallel master→slave[1,2,3] or sequential multiplexing? (Out of scope for v1.0; Phase 2 decision)
4. **Thread Protocol Migration:** Is WiFi + ESP-NOW acceptable long-term, or should Phase 3 migrate to Thread/802.15.4 for lower power? (Deferred; assess based on battery constraints when known)
