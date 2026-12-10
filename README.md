# JBD BMS Monitor

Firmware for an **ESP32-C3** and **SSD1306 128x64 I2C OLED** that discovers a
Bluetooth Low Energy (BLE) JBD battery-management system, connects to it, and
shows live battery telemetry.

## Features

- BLE discovery using NimBLE
- Candidate ordering, selection, and manual connection
- Automatic reconnection to the last BMS stored in ESP32 NVS
- Voltage, current, power, temperature, SOC, capacity, cycles, cell count, and
  NTC count
- Configurable scan time, request interval, timeout, and retry behavior
- Built-in status LED and serial diagnostics
- PlatformIO build for `esp32-c3-devkitm-1`

## Hardware

| Component | ESP32-C3 GPIO | Notes |
|---|---:|---|
| OLED SDA | 6 | I2C address `0x3C` |
| OLED SCL | 7 | 400 kHz |
| Main button | 4 | Active-low, internal pull-up |
| BOOT button | 9 | Active-low, internal pull-up |
| Status LED | 8 | Blinks while scanning/connecting/retrying; driven low while receiving data |

Use a **3.3 V compatible** SSD1306 display and wire both buttons between the
listed GPIO and GND. Connect a common ground between the display and ESP32-C3.

Pins, BLE UUIDs, timings, default MAC address, and capacity defaults are kept in
[include/config.h](include/config.h).

## Requirements

- ESP32-C3 DevKit M-1 or a compatible ESP32-C3 board
- SSD1306 128x64 I2C OLED
- One JBD BMS with BLE using service `FF00`
- [PlatformIO](https://platformio.org/) CLI or the PlatformIO IDE extension
- USB data cable

Libraries are declared in [platformio.ini](platformio.ini) and are installed by
PlatformIO on the first build.

## Quick start

1. Connect the OLED and optional main button using the wiring table above.
2. Power on the JBD BMS and make sure no other application is connected to it.
3. From the project directory, build the firmware:

   ```sh
   pio run -e esp32-c3-devkitm-1
   ```

4. Connect the ESP32-C3 by USB and upload:

   ```sh
   pio run -e esp32-c3-devkitm-1 -t upload
   ```

5. Open the serial monitor:

   ```sh
   pio device monitor -e esp32-c3-devkitm-1
   ```

On first boot, press GPIO4 or BOOT briefly to scan. After a device is selected,
the monitor remembers its MAC address and attempts to reconnect automatically on
later boots.

See [docs/USAGE.md](docs/USAGE.md) for operating instructions and
[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) for development and diagnostics.

## Basic operation

- **Idle/disconnected:** short press either button to start a scan.
- **Scanning:** short press to cancel. The scan becomes a candidate list after
  discovery settles; it ends after 20 seconds if no device is found.
- **Candidate list:** short press cycles through devices. Long press (2 seconds)
  connects to the selected device.
- **Connected/data:** short press starts a fresh scan.
- In the candidate list, `*` marks the last connected device and `+` marks the
  configured default MAC address.

The firmware requests basic BMS data every 3 seconds. If data stops for 15
seconds or the connection is lost, it retries the saved device up to 10 times
with a 3-second delay between attempts. A scan also ends after 20 seconds when
no candidates were found.

## Troubleshooting

- If the OLED stays blank, verify SDA/SCL, 3.3 V power, common ground, and I2C
  address `0x3C`.
- If no BMS is found, move it closer, enable its BLE radio, and ensure its mobile
  app or another central is disconnected.
- Confirm candidates expose service `FF00` with notify characteristic `FF01` and
  writable characteristic `FF02`.
- A generic BLE device may appear in the candidate list, but it is rejected when
  the required JBD service and characteristics are not available.
- If upload fails, hold BOOT while resetting the board, then retry upload.
- To update the preferred BMS, scan, choose another candidate, and long-press.
  The selected MAC is saved in NVS only after a successful JBD connection.

## Project layout

```text
include/  Public interfaces, shared data types, and configuration
src/      Application, BLE, parser, display, button, and storage code
docs/     Hardware, usage, and development documentation
test/     PlatformIO test location
```

## License

This project is licensed under the [MIT License](LICENSE).

## Safety

This firmware reads telemetry but does not modify BMS protection limits or
settings. Battery systems can be hazardous; use appropriate electrical safety
practices and verify readings against the BMS manufacturer's tools.
