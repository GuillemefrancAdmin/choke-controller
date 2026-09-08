## ADDED Requirements

### Requirement: Configuration lives in headers, not in flash
Every pin assignment, timing constant and peer MAC address SHALL be defined in `config.h`. Values that do not legitimately differ between two boards running identical firmware SHALL NOT be stored in NVS.

#### Scenario: A configuration change is reviewable
- **WHEN** a pin assignment or a timeout is changed
- **THEN** the change appears in a source diff and goes through review, rather than being applied to one board's flash and invisible in the repository

#### Scenario: Two boards of the same role behave identically
- **WHEN** two boards are flashed with the same firmware and the same role
- **THEN** they behave identically apart from their servo trims, because nothing else is read from flash

### Requirement: NVS holds only the servo trims
The NVS namespace `choke_config` SHALL contain exactly two keys: `pwm_trim_off` and `pwm_trim_on`, both `int16`, both defaulting to 0. These are per-unit servo calibration offsets in microseconds.

#### Scenario: Schema
- **WHEN** the NVS namespace is inspected
- **THEN** it holds at most `pwm_trim_off` and `pwm_trim_on`, and no keys for node role, MAC addresses, failsafe timeout or debug level

#### Scenario: Role is not stored in flash
- **WHEN** the node role is determined
- **THEN** it comes from the compile-time `NODE_ROLE` flag, so a safety-relevant decision never depends on flash contents surviving intact

### Requirement: NVS partition initialization
`calibration_init()` SHALL initialize the NVS flash partition. If the partition reports no free pages or a new version, it SHALL be erased and reinitialized. A failure to initialize SHALL be logged at ERROR level and reported to the caller.

#### Scenario: First boot on a blank partition
- **WHEN** the slave boots with no NVS data
- **THEN** the partition initializes successfully and both trims default to 0

#### Scenario: Corrupt or outdated partition recovered
- **WHEN** `nvs_flash_init()` returns `ESP_ERR_NVS_NO_FREE_PAGES` or `ESP_ERR_NVS_NEW_VERSION_FOUND`
- **THEN** the partition is erased and reinitialized, and the recovery is logged at WARN level

#### Scenario: Initialization ordering
- **WHEN** the slave runs `setup()`
- **THEN** `calibration_init()` completes before `link_init()`, because the WiFi stack requires an initialized NVS partition

### Requirement: Trim loading with defaults
`calibration_load()` SHALL set both trims to 0 before reading, and SHALL leave a trim at 0 if its key is absent or unreadable. A missing namespace SHALL NOT be an error.

#### Scenario: Absent keys
- **WHEN** neither trim has ever been written
- **THEN** both load as 0, an informational message notes that no stored calibration was found, and the servo uses its nominal end positions

#### Scenario: One key present
- **WHEN** only `pwm_trim_on` has been written
- **THEN** the engaged trim loads its stored value and the released trim remains 0

### Requirement: Trim persistence
`calibration_save()` SHALL write both trims and commit them in a single transaction. A failure at any step SHALL be logged at ERROR level and reported to the caller.

#### Scenario: Trims persist across a power cycle
- **WHEN** trims are saved and the board is power-cycled
- **THEN** `calibration_load()` returns the stored values and they are applied to the servo end positions

#### Scenario: Write failure reported
- **WHEN** the namespace cannot be opened for writing, or the commit fails
- **THEN** the failure is logged and `calibration_save()` returns false rather than silently reporting success

### Requirement: Trim application
Loaded trims SHALL be handed to the output module via `outputs_set_calibration()` during startup, before the failsafe or the link can drive the servo. The applied values SHALL be logged.

#### Scenario: Applied at startup
- **WHEN** the slave completes `slave_setup()`
- **THEN** the trims have been loaded from NVS and applied, and the values appear in the boot log

#### Scenario: Trims bound the commanded pulse
- **WHEN** a stored trim would place a commanded pulse outside 500–2500 µs
- **THEN** the output module clamps it, so a corrupt stored value cannot command the servo past its travel
