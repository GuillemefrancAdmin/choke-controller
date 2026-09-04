## ADDED Requirements

### Requirement: PlatformIO project structure
The project SHALL use PlatformIO for build management. Project root SHALL contain platformio.ini file defining at minimum two environments: [env:master] and [env:slave], each with complete board, framework, and compiler configuration. Source code SHALL be organized in src/ directory with platform-agnostic C++ code; hardware-specific code shall use compile-time conditional compilation (#if NODE_ROLE).

#### Scenario: PlatformIO environment selection
- **WHEN** user runs "pio run -e master -t upload"
- **THEN** system compiles firmware with -D NODE_ROLE=MASTER flag; uploads to connected ESP32-C3 via USB serial bootloader

#### Scenario: Dual-target build
- **WHEN** user runs "pio run -e slave -t upload" without modifying source code
- **THEN** system rebuilds with -D NODE_ROLE=SLAVE flag; produces different binary with GPIO/ESP-NOW slave configuration

### Requirement: ESP32-C3 board support
The platformio.ini file SHALL specify board=esp32-c3-devkitm-1 (or compatible ESP32-C3 SuperMini). Platform SHALL be espressif32 version 6.10.0 or later. Framework SHALL be Arduino (esp-idf wrapper). Upload speed SHALL default to 460800 baud; monitor speed 115200 baud for serial console.

#### Scenario: Board configuration
- **WHEN** platformio.ini contains [env:master] with board=esp32-c3-devkitm-1
- **THEN** PlatformIO recognizes ESP32-C3 board; loads correct pin definitions and peripheral mappings

#### Scenario: Serial upload
- **WHEN** user connects ESP32-C3 via USB-C cable and runs "pio run -e master -t upload"
- **THEN** PlatformIO auto-detects COM port; uploads firmware at 460800 baud; device reboots into new firmware

### Requirement: Compiler flags and build optimization
Build flags in platformio.ini SHALL include: -D NODE_ROLE=MASTER or -D NODE_ROLE=SLAVE (environment-specific). Additional flags: -Wall (enable all warnings), -Wno-unused-parameter (suppress common benign warnings), -O2 (optimization level 2 for code size/speed balance). Build SHALL complete with ZERO compiler warnings.

#### Scenario: Zero-warning compilation
- **WHEN** firmware compiles for master or slave target
- **THEN** compiler output contains "Compiling..." and "Linking..." messages; no warnings or errors; final message "Checking program size..."

#### Scenario: Compiler warning as error
- **WHEN** firmware code contains unused variable or missing return statement
- **THEN** compiler warns/errors; build fails; developer must fix code

### Requirement: Library dependencies
The firmware SHALL depend on: Arduino framework (built-in), esp-idf (built-in), no external third-party libraries in baseline. Serial debug uses Arduino Serial library (built-in). ESP-NOW uses esp-idf WiFi/ESP-NOW API (built-in). PWM (LEDC) uses esp-idf peripheral driver (built-in).

#### Scenario: Minimal dependencies
- **WHEN** platformio.ini is reviewed
- **THEN** lib_deps section is empty or contains only Arduino/esp-idf (already in platform)

#### Scenario: Build without external libraries
- **WHEN** user runs "pio run -e master" on first clone of repository
- **THEN** build completes without downloading additional libraries; all headers resolve to platform-provided code

### Requirement: Source code organization
Firmware source code SHALL be organized in src/ directory with at least: main.cpp (entry point), gpio_master.cpp (master GPIO polling), servo_slave.cpp (slave PWM control), esp_now_comms.cpp (ESP-NOW initialization/packet handling), failsafe.cpp (watchdog timer), config.h (compile-time constants and NVS definitions), debug.h (logging macros). Each .cpp file SHALL have corresponding .h header with function declarations.

#### Scenario: Modular build structure
- **WHEN** developer reviews src/ directory listing
- **THEN** files are logically organized; grep for NODE_ROLE shows conditional compilation in main.cpp routing to master/slave functions

#### Scenario: Header guards
- **WHEN** config.h is included multiple times
- **THEN** #ifndef CONFIG_H / #define CONFIG_H / ... / #endif prevents double-definition errors

### Requirement: Build output and artifacts
Build process SHALL generate: firmware.elf (executable), firmware.bin (FLASH image), firmware.map (symbol table). These artifacts SHALL be placed in .pio/build/<environment>/ directory. Size report SHALL be printed on successful build, showing FLASH used, RAM used, and remaining free space.

#### Scenario: Build artifacts generation
- **WHEN** master firmware compiles successfully
- **THEN** .pio/build/master/firmware.elf and firmware.bin are created; size report shows "Sketch uses XXX bytes of FLASH (YY%)"

#### Scenario: Binary size monitoring
- **WHEN** developer compiles slave firmware
- **THEN** size report shows total FLASH used <50% of 384KB (typical baseline ~100–150KB)

### Requirement: Serial monitor integration
PlatformIO serial monitor (pio device monitor) SHALL display USB serial output at 115200 baud, 8N1 format. Monitor SHALL auto-restart on board reset. Timestamps and log levels from firmware SHALL be displayed without corruption or buffering delays.

#### Scenario: Serial monitor connection
- **WHEN** user runs "pio device monitor" after uploading firmware
- **THEN** terminal connects to ESP32-C3 serial port; displays boot messages and real-time log output

#### Scenario: Log output format
- **WHEN** firmware outputs "[INFO] Choke Controller v1.0"
- **THEN** serial monitor displays line exactly as sent; no truncation or corruption

### Requirement: Debug build variant
An optional debug build variant SHALL be available (e.g., [env:master-debug]) with optimization level -O0 (no optimization, larger binary, better debugging). Debug symbols (-g flag) SHALL be retained for GDB debugging support. Debug variant may produce larger binary (~200KB); only used during development.

#### Scenario: Debug environment
- **WHEN** user creates [env:master-debug] with build_flags = -O0 -g
- **THEN** "pio run -e master-debug" compiles unoptimized binary with debug symbols

#### Scenario: GDB debugging
- **WHEN** developer connects debugger (e.g., pio debug)
- **THEN** debug symbols allow stepping through code, setting breakpoints, inspecting variables

### Requirement: Firmware versioning
Firmware SHALL include a version string (e.g., "v1.0.0") defined in config.h as #define FIRMWARE_VERSION "1.0.0". This version SHALL be printed on startup: "[INFO] Choke Controller v1.0.0". Version SHALL be updated for each release to match source control tags (Git).

#### Scenario: Version printing on boot
- **WHEN** master firmware boots
- **THEN** serial output includes "[INFO] Choke Controller v1.0"

#### Scenario: Version tracking
- **WHEN** new features added, version incremented to 1.1.0 and tagged in Git
- **THEN** compiled firmware reflects new version string; traceability is maintained

### Requirement: Clean build process
The command "pio run -e master -t clean && pio run -e master" SHALL remove all build artifacts and recompile from scratch. No stale object files or caches shall cause hidden build failures. Git repository SHALL include .gitignore to exclude .pio/ and build directories from version control.

#### Scenario: Clean rebuild
- **WHEN** user runs "pio run -e master -t clean && pio run -e master"
- **THEN** all .pio/ artifacts are removed; build starts from fresh source files

#### Scenario: Git ignoring build artifacts
- **WHEN** .pio/ directory contains build files
- **THEN** git status ignores .pio/; only source code and platformio.ini are tracked

### Requirement: Firmware upload verification
After upload completes, the device SHALL auto-reboot. Serial monitor (if running) SHALL display boot messages confirming successful startup. If upload fails (invalid COM port, board disconnected), PlatformIO SHALL report error with clear diagnostic message.

#### Scenario: Successful upload
- **WHEN** user runs "pio run -e master -t upload" with board connected
- **THEN** upload completes; ESP32-C3 reboots; serial monitor (if open) shows "[INFO] Choke Controller v1.0"

#### Scenario: Upload failure
- **WHEN** user attempts upload with board disconnected
- **THEN** esptool reports "Failed to connect" error; build/upload process halts

### Requirement: Documentation and README
Project root SHALL include README.md with: (1) project overview, (2) build instructions ("pio run -e master -t upload"), (3) serial monitor access ("pio device monitor"), (4) pin mapping reference (GPIO 2/3/4 for master, GPIO 5 for slave), (5) troubleshooting (common build errors, serial port issues). README SHALL be kept up-to-date as code evolves.

#### Scenario: Build instruction clarity
- **WHEN** new developer clones repository and reads README.md
- **THEN** instructions are clear and sufficient to build and flash both master and slave firmware without additional help

#### Scenario: Pin mapping reference
- **WHEN** README shows GPIO pin assignments
- **THEN** hardware integrator can wire components correctly without needing to grep source code
