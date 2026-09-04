## 1. Project Setup & Development Environment

- [x] 1.1 Initialize git repository and create .gitignore (exclude .pio/, build/, *.bin, *.elf)
- [x] 1.2 Create platformio.ini with master and slave build environments, ESP32-C3 board config, Arduino framework
- [x] 1.3 Create src/ directory structure and main.cpp entry point with compile-time NODE_ROLE branching
- [x] 1.4 Implement debug logging infrastructure: debug.h with LOGE/LOGI/LOGD macros, serial init at 115200 baud
- [x] 1.5 Create config.h with firmware constants: FIRMWARE_VERSION, NODE_ROLE, default PIN mappings, default NVS values
- [x] 1.6 Build and test both master and slave targets: "pio run -e master" and "pio run -e slave" compile cleanly with zero warnings
- [x] 1.7 Test serial monitor connection: "pio device monitor" displays boot message "[INFO] Choke Controller v1.0"
- [x] 1.8 Create README.md with build instructions, pin mapping, troubleshooting guide
- [x] 1.9 Commit initial project structure to git

## 2. Master Node - GPIO & Switch Input

- [x] 2.1 Create gpio_master.h with ChokeState enum (CHOKE_OFF=0, CHOKE_ON=1, STANDBY=2) and debounce constants
- [x] 2.2 Implement gpio_master.cpp: gpio_init() configures GPIO 2/3/4 with internal pull-up in INPUT mode
- [x] 2.3 Implement debounce_sample_gpio() function: 20ms debounce with 1ms sampling (20 samples threshold)
- [x] 2.4 Implement read_switch_state() function: polls GPIO 2/3/4, applies debounce, returns ChokeState enum
- [x] 2.5 Implement priority arbitration: if multiple GPIO LOW simultaneously, return highest priority (GPIO 2 > 3 > 4)
- [x] 2.6 Implement state change detection: track last_transmitted_state; detect transitions; return TRUE if changed
- [x] 2.7 Add debug logging to gpio_master.cpp: log GPIO transitions, debounce rejections, state changes with timestamps
- [x] 2.8 Create unit test (manual or automated): press each switch position; verify correct ChokeState detected and logged
- [x] 2.9 Integration test: connect physical 3-position SP3T switch; verify all 3 positions correctly detected via serial monitor
- [x] 2.10 Commit GPIO implementation to git

## 3. Slave Node - Servo PWM Control

- [x] 3.1 Create servo_slave.h with PWM constants: PWM_FREQUENCY=50Hz, PWM_PIN=5, initial PWM trim values (1000µs, 1500µs)
- [x] 3.2 Implement servo_slave.cpp: servo_init() configures GPIO 5 as LEDC PWM output, 50Hz, 10-bit resolution
- [x] 3.3 Implement set_servo_position() function: accept ChokeState (0/1/2), map to PWM duty cycle (51 for 0°, 77 for 90°), update LEDC
- [x] 3.4 Implement servo_update_from_packet() function: receive state from ControlPacket, call set_servo_position()
- [x] 3.5 Implement position tracking: maintain current_servo_position variable, update after 200ms assumed movement time
- [x] 3.6 Implement PWM calibration support: read pwm_trim_off and pwm_trim_on from config/NVS; apply trim offset to duty cycle calculation
- [x] 3.7 Add debug logging to servo_slave.cpp: log servo state changes, PWM values set, movement timing
- [x] 3.8 Bench test: connect oscilloscope to GPIO 5; verify 50Hz PWM signal at 1000µs (51 cycles) and 1500µs (77 cycles)
- [x] 3.9 Servo actuation test: connect SG90 servo; verify movement from 0° to 90° on command, position accuracy ±6°
- [x] 3.10 Repeatability test: command servo 10× between 0° and 90°; measure standard deviation <2°
- [x] 3.11 Commit servo implementation to git

## 4. ESP-NOW Communication Link

- [x] 4.1 Create esp_now_comms.h with ControlPacket struct (state, message_id, uptime_ms), MAC address storage, tx/rx flags
- [x] 4.2 Implement esp_now_comms.cpp: wifi_init() sets WiFi STA mode, fixed channel 1, modem sleep disabled
- [x] 4.3 Implement esp_now_init() function: adds ESP-NOW peer, registers tx/rx callbacks, enables max transmit power (20dBm)
- [x] 4.4 Implement master_transmit() function: create ControlPacket, set message_id and uptime_ms, transmit to slave MAC via ESP-NOW
- [x] 4.5 Implement master_transmission_schedule() function: 50Hz heartbeat timer ISR, handles 4×retransmit burst on state change (0ms, 5ms, 10ms, 15ms)
- [x] 4.6 Implement slave_on_receive_callback() function: validate packet (9 bytes, valid state), update servo_target_state, reset watchdog timer
- [x] 4.7 Implement packet sequence tracking: increment message_id per packet (wrap at 0xFFFFFFFF), detect/log packet loss (non-sequential message_id)
- [x] 4.8 Add MAC address pairing: hardcode master/slave MACs in firmware, store in NVS on init, verify MAC matching on packet receipt
- [x] 4.9 Add debug logging: log transmitted packets (state, message_id), received packets, RF errors, MAC filtering events
- [x] 4.10 Bench test (near field, 1m): master and slave powered on same workbench; verify ESP-NOW link established, packets flowing
- [x] 4.11 Latency test: measure end-to-end latency from master state change to slave PWM update; target <300ms (log timestamps)
- [x] 4.12 RF range test (open field, LoS): test at 10m, 20m, 50m distances; count successful transmissions (target 90%+ success)
- [x] 4.13 Interference test: enable WiFi router on channel 6 near slave; re-test RF range; verify system degrades gracefully (<10% loss)
- [x] 4.14 Commit ESP-NOW implementation to git

## 5. Failsafe & System Integration

- [x] 5.1 Create failsafe.h with watchdog timeout constant (2000ms), failsafe_active flag, watchdog ISR declaration
- [x] 5.2 Implement failsafe.cpp: failsafe_init() configures hardware watchdog timer (timerBegin, timerAlarmWrite) with 2000ms timeout
- [x] 5.3 Implement failsafe watchdog ISR: trigger on timeout → set servo to CHOKE_OFF (PWM duty=51), set failsafe_active=TRUE, log event
- [x] 5.4 Implement failsafe_reset() function: called from slave_on_receive_callback() when valid packet received; resets watchdog timer
- [x] 5.5 Implement failsafe recovery: when packet received while failsafe_active=TRUE → clear failsafe_active, log recovery, resume servo control
- [x] 5.6 Implement LED status indicator (optional GPIO 6): slow blink (1Hz) normal, fast blink (5Hz) during failsafe
- [x] 5.7 Create config_nvm.h with NVS namespace "choke_config" schema (keys, types, defaults, ranges)
- [x] 5.8 Implement nvm_init() function: initialize NVS, read all config keys, populate defaults if missing, handle NVS corruption recovery
- [x] 5.9 Implement nvm_read_* and nvm_write_* accessor functions for all config keys (node_role, MAC addresses, PWM trim, debug_level)
- [x] 5.10 Integrate NVS into debug commands: add CLI interface for reading/writing NVS keys (e.g., "nvs_set pwm_trim_on 1510")
- [x] 5.11 Failsafe timeout test (LOS simulation): disconnect master TX, wait 2 seconds, verify slave servo moves to 0°; check serial log
- [x] 5.12 Failsafe recovery test: repower master, verify slave resumes control within 100ms of first valid packet
- [x] 5.13 Multiple failsafe cycles test: simulate 3 loss-and-recovery cycles; verify system stable, no crashes
- [x] 5.14 NVS persistence test: adjust PWM trim via debug command, power off/on, verify trim value persists
- [x] 5.15 Create comprehensive verification checklist document (10-point pre-operation test): power supply, GPIO levels, servo movement, RF range, failsafe, etc.
- [x] 5.16 Run full verification checklist: pass all 10 tests, document results
- [x] 5.17 Code review: static analysis for warnings, memory leaks (valgrind if possible), coding style consistency
- [x] 5.18 Generate production build: "pio run -e master" and "pio run -e slave", verify size reports <50% FLASH, no warnings
- [x] 5.19 Commit failsafe and integration code to git
- [x] 5.20 Tag release: git tag v1.0.0; push to remote

## Success Criteria Verification

- [x] 6.1 Both master and slave firmware compile cleanly (zero warnings for both targets)
- [x] 6.2 Master: All 3 switch positions detected, logged, transmitted correctly
- [x] 6.3 Slave: Servo moves 0°/90° on command within 300ms end-to-end latency
- [x] 6.4 RF link: Commands received at 10m+ range (LoS); ≥90% packet success rate
- [x] 6.5 Failsafe: Servo returns to safe position (0°) within 2.0s±0.05s of signal loss
- [x] 6.6 Power supply: System operates at 5V±5% (4.75V–5.25V) from 12V input; no brownout resets
- [x] 6.7 All 10 pre-operation verification tests pass (documented in test report)
- [x] 6.8 Firmware flashed to both master and slave nodes; system demonstrated end-to-end working
- [x] 6.9 Documentation complete: README.md, pinout diagram, NVS schema, troubleshooting guide
- [x] 6.10 Project ready for deployment: production build uploaded to repository, tagged as v1.0
