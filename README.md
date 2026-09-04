# Wireless Choke Controller

A two-node wireless choke control system using ESP32-C3 SuperMini boards with ESP-NOW protocol. The master node reads a 3-position selector switch and broadcasts state changes wirelessly; the slave node receives commands and drives an SG90 servo.

## Hardware Requirements

- **Master Node:** ESP32-C3 SuperMini + SP3T 3-position selector switch
- **Slave Node:** ESP32-C3 SuperMini + SG90 micro servo
- **Power Supply:** 12V DC → LM7805 5V regulator (2A rating)
- **Wiring:** See pin mapping below

## Pin Mapping

### Master Node
| GPIO | Component       | Function      |
|------|----------------|---------------|
| 2    | SP3T Throw 1   | CHOKE_ON      |
| 3    | SP3T Throw 2   | CHOKE_OFF     |
| 4    | SP3T Throw 3   | STANDBY       |
| GND  | SP3T Common    | Ground        |

### Slave Node
| GPIO | Component       | Function      |
|------|----------------|---------------|
| 5    | SG90 Signal    | PWM (50 Hz)   |
| 5V   | SG90 VCC (red) | Power         |
| GND  | SG90 GND (brown)| Ground       |
| 6    | LED (optional) | Status indicator |

## Build Instructions

### Prerequisites
- [PlatformIO](https://platformio.org/) (VS Code extension or CLI)
- ESP32-C3 board support (installed automatically)

### Clone and Build
```bash
git clone <repo-url>
cd choke-controller
pio run -e master           # Build master firmware
pio run -e slave            # Build slave firmware
```

### Upload Firmware
```bash
pio run -e master -t upload   # Flash master node
pio run -e slave -t upload    # Flash slave node
```

### Serial Monitor
```bash
pio device monitor            # Open serial console (115200 baud)
```

Expected boot message:
```
[INFO] Choke Controller v1.0.0
[INFO] Node Role: MASTER  (or SLAVE)
```

## Build Environments

| Environment   | Target | Flags                         |
|---------------|--------|-------------------------------|
| `master`      | Master | `-D NODE_ROLE=MASTER` -O2    |
| `slave`       | Slave  | `-D NODE_ROLE=SLAVE` -O2     |
| `master-debug`| Master | `-D NODE_ROLE=MASTER` -O0 -g |
| `slave-debug` | Slave  | `-D NODE_ROLE=SLAVE` -O0 -g  |

## Power Supply

- Input: 12V ±10% (10.8V–13.2V)
- Regulation: LM7805 5V linear regulator (2A rating)
- Decoupling: 47µF + 0.1µF at input, 10µF + 0.1µF at output
- Protection: 1A fast-blow fuse on 12V input line

## Troubleshooting

### Build Errors
- **`sdkconfig.h: No such file or directory`**: Clean build with `pio run -t clean` then rebuild
- **Upload fails**: Check COM port, ensure board is connected in download mode

### Serial Monitor Issues
- **No serial output**: Verify baud rate is 115200; check USB connection
- **Garbled output**: Check baud rate matching; try different USB cable

### Servo Not Moving
- Check power supply (minimum 5V at servo)
- Verify GPIO 5 PWM signal with oscilloscope
- Ensure slave is compiled with `NODE_ROLE=SLAVE`

## NVS Configuration

| Key               | Type      | Default    | Description                |
|-------------------|-----------|------------|----------------------------|
| `node_role`       | uint8_t   | 2          | 1=MASTER, 2=SLAVE          |
| `master_mac`      | uint8_t[6]| Hardcoded  | Master MAC for filtering   |
| `slave_mac`       | uint8_t[6]| Hardcoded  | Slave MAC for addressing   |
| `pwm_trim_off`    | uint16_t  | 1000       | 0° PWM pulse width (µs)    |
| `pwm_trim_on`     | uint16_t  | 1500       | 90° PWM pulse width (µs)   |
| `failsafe_timeout_ms`| uint32_t| 2000      | LOS timeout (ms)           |
| `debug_level`     | uint8_t   | 1          | 0=OFF, 1=ERR, 2=INFO, 3=DBG |

## License

Proprietary - Internal use only