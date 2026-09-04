## ADDED Requirements

### Requirement: NVS namespace initialization
The system SHALL use ESP32-C3 Non-Volatile Storage (NVS) to persist configuration across power cycles. All configuration data SHALL be stored under the NVS namespace "choke_config". On first boot (NVS empty), the firmware SHALL automatically initialize default values for all keys. Subsequent boots SHALL read persisted values.

#### Scenario: First boot (empty NVS)
- **WHEN** slave firmware runs for the first time (NVS uninitialized)
- **THEN** system writes default configuration: node_role=SLAVE, pwm_trim_off=1000µs, pwm_trim_on=1500µs, failsafe_timeout_ms=2000, debug_level=1

#### Scenario: Subsequent boot (NVS populated)
- **WHEN** slave firmware restarts after prior initialization
- **THEN** system reads NVS namespace "choke_config"; uses stored values (e.g., pwm_trim_on=1510µs if user adjusted servo)

### Requirement: Node role configuration key
The key "node_role" (uint8_t) SHALL store the node's assigned role: 1=MASTER, 2=SLAVE. This value SHALL be readable by firmware at any time but only writable via recompilation and reflash (not user-adjustable at runtime in v1.0). Default: 2 (SLAVE for slave node firmware build; 1 for master build).

#### Scenario: Node role storage
- **WHEN** master firmware initializes NVS
- **THEN** node_role key is set to 1; readable via nvs_get_u8(handle, "node_role", &value)

#### Scenario: Role read at startup
- **WHEN** firmware boots
- **THEN** system reads "node_role" from NVS and configures GPIO/ESP-NOW accordingly (e.g., master enables transmit burst logic)

### Requirement: MAC address configuration keys
The keys "master_mac" and "slave_mac" (uint8_t[6] arrays) SHALL store the hardcoded MAC addresses for pairing. Master firmware SHALL populate "slave_mac" with the target slave's 6-byte MAC address. Slave firmware SHALL populate "master_mac" with the target master's 6-byte MAC address. These keys SHALL be read at startup and used for ESP-NOW MAC filtering. Values are writable only via recompile/reflash.

#### Scenario: Master MAC storage
- **WHEN** slave firmware initializes
- **THEN** "master_mac" key in NVS is set to 6-byte array [0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF] (hardcoded at compile-time)

#### Scenario: MAC-based packet filtering
- **WHEN** slave receives ESP-NOW packet from source MAC AA:BB:CC:DD:EE:FF
- **THEN** system compares source MAC to "master_mac" from NVS; packet is accepted only if exact match

### Requirement: PWM trim calibration keys
The keys "pwm_trim_off" and "pwm_trim_on" (uint16_t) SHALL store servo PWM pulse widths (in microseconds) for 0° and 90° positions respectively. Default: pwm_trim_off=1000µs, pwm_trim_on=1500µs. User/admin can adjust via debug command or firmware tools; adjusted values are persisted in NVS across power cycles.

#### Scenario: Default PWM trim
- **WHEN** system first initializes on servo with no calibration history
- **THEN** pwm_trim_off=1000µs, pwm_trim_on=1500µs used for all position commands

#### Scenario: User-adjusted trim
- **WHEN** user measures servo position error (+2° at 90°) and adjusts trim via debug interface: "set_pwm_trim_on 1510"
- **THEN** system writes 1510 to "pwm_trim_on" in NVS; subsequent reboots use new trim value

#### Scenario: Trim persistence
- **WHEN** user adjusts trim, then powers off and on
- **THEN** new trim values remain in NVS; servo uses adjusted values (e.g., 1510µs) on restart

### Requirement: Debug level configuration key
The key "debug_level" (uint8_t) SHALL store the logging verbosity: 0=OFF, 1=ERRORS, 2=INFO, 3=DEBUG. Default: 1 (ERRORS). At runtime, firmware checks this key before logging; messages above the configured level are suppressed. User can adjust via debug interface.

#### Scenario: Debug level OFF
- **WHEN** debug_level=0
- **THEN** no logs are output to serial console (silent operation)

#### Scenario: Debug level INFO
- **WHEN** debug_level=2
- **THEN** ERROR and INFO level messages are logged; DEBUG messages are suppressed

#### Scenario: Debug level DEBUG
- **WHEN** debug_level=3
- **THEN** all messages (ERROR, WARN, INFO, DEBUG) are logged to serial console

### Requirement: NVS read/write operations
All NVS operations (nvs_open, nvs_get_*, nvs_set_*, nvs_commit, nvs_close) SHALL complete within 100ms per operation. NVS reads during runtime (e.g., debug level check on every log) SHALL be cached to avoid repeated FLASH reads; cache is only refreshed on explicit user command.

#### Scenario: Cached debug level
- **WHEN** firmware boots and reads debug_level once, then logs 100 messages per second
- **THEN** debug_level is cached in RAM; no NVS reads occur for each log call (performance: <1µs per log instead of 100ms)

#### Scenario: NVS write latency
- **WHEN** user executes "set_pwm_trim_on 1510" command via debug interface
- **THEN** system writes to NVS and commits within 100ms; confirmation message returned

### Requirement: NVS corruption recovery
If NVS is corrupted (checksum mismatch, uninitialized partition), firmware SHALL detect this on boot and reinitialize NVS with default values. No user data loss is guaranteed; corruption is assumed to be very rare (single-bit FLASH error unlikely at small NVS size).

#### Scenario: NVS corruption detection
- **WHEN** NVS partition suffers bit flip or is uninitialized (e.g., first flash of board)
- **THEN** nvs_open fails or nvs_get_* returns NULL; system logs "NVS corrupted or empty" and writes defaults

#### Scenario: Automatic recovery
- **WHEN** corruption is detected and defaults written
- **THEN** system logs "[WARN] NVS: Recovered from corruption. Using defaults." and continues operation

### Requirement: NVS access protection
NVS read/write operations SHALL NOT block interrupt handlers or critical sections (ESP-NOW ISR, GPIO ISR, PWM updates). NVS operations SHALL be called only from main loop or low-priority tasks, with appropriate spinlock protection if needed.

#### Scenario: ISR does not access NVS
- **WHEN** ESP-NOW packet reception ISR fires during NVS write operation
- **THEN** ISR completes without NVS access; ESP-NOW packet is queued and processed in main loop

### Requirement: NVS layout documentation
Firmware SHALL provide a NVS schema documentation (comments or README) specifying: key name, data type, range of valid values, default, and purpose. Example:

```
NVS Namespace: "choke_config"
  Key: "node_role"           Type: uint8_t      Range: 1=MASTER, 2=SLAVE      Default: 2        Purpose: Identifies node role
  Key: "master_mac"          Type: uint8_t[6]   Range: valid MAC address      Default: 0x00...   Purpose: Master node MAC for filtering
  Key: "slave_mac"           Type: uint8_t[6]   Range: valid MAC address      Default: 0x00...   Purpose: Slave node MAC for addressing
  Key: "pwm_trim_off"        Type: uint16_t     Range: 950–1050µs            Default: 1000      Purpose: PWM pulse width for 0° position
  Key: "pwm_trim_on"         Type: uint16_t     Range: 1450–1550µs           Default: 1500      Purpose: PWM pulse width for 90° position
  Key: "failsafe_timeout_ms" Type: uint32_t     Range: 1000–5000ms           Default: 2000      Purpose: Loss-of-signal timeout
  Key: "debug_level"         Type: uint8_t      Range: 0=OFF, 1=ERR, 2=INFO, 3=DBG  Default: 1  Purpose: Serial logging verbosity
```

#### Scenario: NVS schema compliance
- **WHEN** firmware is audited
- **THEN** NVS usage matches documented schema; all keys are properly typed and ranged
