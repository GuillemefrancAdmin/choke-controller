## ADDED Requirements

### Requirement: PlatformIO project structure
The project SHALL use PlatformIO. `platformio.ini` SHALL define four environments: `master`, `slave`, `master-debug` and `slave-debug`. Shared settings SHALL live in a common `[env]` section rather than being repeated per environment. Source SHALL live in `src/`.

#### Scenario: Environment selection
- **WHEN** the user runs `pio run -e master -t upload`
- **THEN** the firmware is compiled with `-D NODE_ROLE=MASTER` and uploaded over the serial bootloader

#### Scenario: Shared settings are declared once
- **WHEN** a common setting such as the monitor speed or a warning flag is changed
- **THEN** it is edited in one place and applies to every environment

### Requirement: Board and platform
`platformio.ini` SHALL specify `board = esp32dev` (ESP32-D0WD-V3 DevKit), `platform = espressif32@7.1.0` and `framework = arduino`. Monitor speed SHALL be 115200 baud. The exception decoder monitor filter SHALL be enabled so that a crash backtrace is readable.

#### Scenario: Board configuration
- **WHEN** a build is run
- **THEN** PlatformIO resolves the ESP32 pin definitions and peripheral mappings for `esp32dev`

#### Scenario: Crash backtrace is decoded
- **WHEN** a board panics and prints a backtrace while the monitor is attached
- **THEN** the addresses are resolved to function names and source lines

### Requirement: Compile-time role selection
Each environment SHALL define exactly one of `-D NODE_ROLE=MASTER` or `-D NODE_ROLE=SLAVE`. `config.h` SHALL fail the build if `NODE_ROLE` is undefined or is neither value.

#### Scenario: Missing role rejected
- **WHEN** a build is attempted without `NODE_ROLE` defined
- **THEN** `#error "NODE_ROLE must be defined..."` fails the build immediately

#### Scenario: Invalid role rejected
- **WHEN** `NODE_ROLE` is defined to a value that is neither `MASTER` nor `SLAVE`
- **THEN** the build fails rather than silently compiling neither role's code

### Requirement: Warning-clean builds
Build flags SHALL include `-Wall` and `-Wextra`. All four environments SHALL compile with zero warnings.

#### Scenario: Clean compilation
- **WHEN** any of the four environments is built from clean
- **THEN** no compiler warnings are emitted

#### Scenario: Warnings are visible rather than suppressed
- **WHEN** a change introduces an unused variable, a sign-comparison mismatch, or a format-string mismatch
- **THEN** the warning appears, because only `-Wno-unused-parameter` is suppressed and the rest of `-Wall -Wextra` is active

### Requirement: Compile-time log levelling
The log level SHALL be fixed at build time via `-D LOG_LEVEL=...`. Release environments SHALL build at `LOG_LEVEL_INFO` and debug environments at `LOG_LEVEL_DEBUG`. Suppressed log calls and their format strings SHALL be eliminated from the binary.

#### Scenario: Release build omits debug strings
- **WHEN** the `slave` environment is built
- **THEN** `LOGD` call sites and their format strings are absent from the binary

#### Scenario: Debug build includes them
- **WHEN** the `slave-debug` environment is built
- **THEN** `LOGD` output appears on the serial monitor at runtime

### Requirement: Optimisation level is documented rather than misstated
`platformio.ini` SHALL NOT declare an optimisation flag that the build cannot honour. Because the espressif32 platform appends its own `-Os` after `build_flags`, and the `build_unflags` required to displace it also strips `-Os` from the framework sources at a cost of roughly 39 KB of flash, the optimisation level SHALL be left at the platform default and this SHALL be explained in a comment.

#### Scenario: Configuration states the truth
- **WHEN** a developer reads `platformio.ini`
- **THEN** no `-O` flag is present that is silently overridden, and a comment explains why

#### Scenario: Debug environments still differ meaningfully
- **WHEN** a debug environment is built
- **THEN** it differs from its release counterpart by debug symbols and log level, both of which do take effect

### Requirement: Library dependencies
The firmware SHALL depend only on the Arduino framework and ESP-IDF components provided by the platform. `lib_deps` SHALL be empty.

#### Scenario: Build on a fresh clone
- **WHEN** the repository is cloned and built for the first time
- **THEN** the build completes without downloading third-party libraries

### Requirement: Source organisation and role guarding
Source SHALL be organised as one module per responsibility, each `.cpp` paired with a `.h`. Role-specific declarations SHALL be guarded by `#if NODE_ROLE == ...` in their headers, not merely in their implementations. Role-specific modules SHALL NOT provide no-op stubs for the inactive role.

#### Scenario: Modular layout
- **WHEN** `src/` is listed
- **THEN** it contains `config.h`, `protocol`, `link`, `inputs`, `outputs`, `failsafe`, `indicators`, `calibration`, `log.h` and `main.cpp`, each with a single stated responsibility

#### Scenario: Cross-role call fails to build
- **WHEN** master-role code calls a slave-only function such as `outputs_command_choke()`
- **THEN** compilation fails, rather than the call resolving to a stub that silently does nothing at runtime

#### Scenario: Header guards
- **WHEN** any header is included more than once in a translation unit
- **THEN** its include guard prevents redefinition

### Requirement: Wire format size is enforced by the build
`protocol.h` SHALL contain a `static_assert` fixing `sizeof(ControlPacket)`. A change to the structure that alters its on-wire size SHALL fail the build.

#### Scenario: Size drift caught at compile time
- **WHEN** a field is added, removed or reordered such that the packet is no longer 13 bytes
- **THEN** the build fails with the assertion message, before any board can be flashed with a mismatched format

### Requirement: Build artifacts and size reporting
The build SHALL produce `firmware.elf`, `firmware.bin` and `firmware.map` under `.pio/build/<environment>/`, and SHALL print a flash and RAM usage report on success. `.pio/` SHALL be excluded from version control.

#### Scenario: Artifacts produced
- **WHEN** an environment builds successfully
- **THEN** the binary and the size report are produced

#### Scenario: Build output not tracked
- **WHEN** `git status` is run after a build
- **THEN** `.pio/` is ignored and only source and configuration appear

### Requirement: Firmware and protocol versioning
`config.h` SHALL define `FIRMWARE_VERSION` and `protocol.h` SHALL define `PROTOCOL_VERSION`. Both SHALL be printed in the boot banner alongside the node role.

#### Scenario: Boot banner
- **WHEN** either node boots
- **THEN** the serial output includes the firmware version, the role, and the protocol version

#### Scenario: Protocol version discipline
- **WHEN** the wire format changes
- **THEN** `PROTOCOL_VERSION` is incremented and both boards are flashed together, so a half-upgraded pair refuses to interoperate rather than misreading fields

### Requirement: Upload and role verification
Boards SHALL be identified by MAC address before flashing, not by COM port assignment, which changes when boards are re-enumerated.

#### Scenario: Board identified before flashing
- **WHEN** preparing to flash
- **THEN** `esptool.py --port COMn read_mac` is used to match each board against `MASTER_MAC` or `SLAVE_MAC` in `config.h`

#### Scenario: Mis-flashed roles are diagnosable
- **WHEN** each board has been flashed with the other's role
- **THEN** both boot cleanly and neither links, and the boot-logged MACs identify the mistake

### Requirement: Clean rebuild
`pio run -t clean` followed by a build SHALL recompile from source with no stale artifacts.

#### Scenario: Clean rebuild succeeds
- **WHEN** the user runs a clean followed by a build of all environments
- **THEN** every environment compiles from scratch with zero warnings
