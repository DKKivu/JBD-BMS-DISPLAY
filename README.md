# JBD BMS Monitor

Firmware for an ESP32 **Cheap Yellow Display (CYD)** that discovers a JBD
battery-management system over Bluetooth Low Energy (BLE), connects to it, and
shows live battery telemetry on the CYD's ST7789 color display.

## Features

- Touch-first LVGL interface with START, DEMO, SCAN, RESCAN, and CANCEL actions
- Resistive-touch calibration stored in non-volatile storage (NVS)
- BLE discovery using NimBLE
- Candidate ordering by saved device, configured default MAC, and signal strength
- Manual candidate selection and connection
- Last successfully connected BMS address stored in NVS
- Ten-second BOOT-button hold to clear the saved BMS address and restart pairing
- SOC arc plus voltage, current, power, temperature, cycle count, remaining and
  nominal capacity, cell count, and NTC count
- Connection-loss and data-timeout retries
- Status LED and serial diagnostics
- Simulated dashboard data through the built-in demo mode

The monitor remembers the last BMS address for candidate ordering, but the
current firmware does not scan automatically during boot. Use START to begin
discovery.

## Hardware

The active PlatformIO target is a CYD-compatible `esp32dev` board with:

- 320 x 240 landscape LVGL display
- ST7789 controller
- TFT_eSPI display driver
- Resistive touch input
- BOOT button on GPIO0
- Active-low red status LED on GPIO4

The display and touch GPIO assignments are defined as build flags in
[platformio.ini](platformio.ini). Application timing, BLE UUIDs, the default
MAC address, capacity fallback, and button/LED settings are in
[include/config.h](include/config.h).

The legacy SSD1306 backend remains in the repository for reference, but the
active build excludes `src/ssd1306_display.cpp`.

## Requirements

- A CYD-compatible ESP32 board
- One JBD BMS exposing BLE service `FF00`
- PlatformIO CLI or the PlatformIO IDE extension
- A USB data cable
- A 32-bit ESP32 Arduino environment configured by PlatformIO

Libraries and versions are declared in [platformio.ini](platformio.ini) and are
installed by PlatformIO on the first build.

## Quick start

1. Power on the JBD BMS and ensure no other application is connected to it.
2. From the repository directory, build the firmware:

   ```sh
   pio run -e cyd
   ```

3. Connect the CYD over USB and upload:

   ```sh
   pio run -e cyd -t upload
   ```

4. Open the serial monitor:

   ```sh
   pio device monitor -e cyd
   ```

The monitor runs at 115200 baud. On the first boot, follow the on-screen
crosshair prompts to calibrate touch input. Calibration is saved in NVS.

5. Tap START to scan for BLE devices.
6. After discovery settles, tap a candidate to select it or hold it for two
   seconds to connect.
7. If connection succeeds, wait for the live dashboard.

## Basic operation

- **Start screen:** START scans BLE; DEMO shows simulated telemetry.
- **Scanning:** CANCEL returns to the start screen; RESCAN restarts discovery.
- **Candidate list:** tap a row to select it and hold a row for two seconds to
  connect. The selected row is highlighted orange.
- **Dashboard:** tap SCAN to search for another device.
- **Global touch gesture:** hold the screen for two seconds for the action
  associated with the current state, such as cancel, connect, scan, or leave
  demo mode.
- **CYD BOOT button:** also provides short-press and two-second long-press
  actions as described in [docs/USAGE.md](docs/USAGE.md). Hold BOOT continuously
  for 10 seconds to clear the saved BMS MAC address, stop the active BLE
  session, and prepare to pair another device.

The firmware requests JBD basic-information data every three seconds. If data
stops for 15 seconds or the BLE link is lost, it retries the saved device up to
10 times with a three-second delay between attempts. Each connection session
also has a 30-second deadline.

## Candidate identification

Discovery records up to 12 BLE addresses and validates a candidate as a JBD
device only after connection, when service `FF00`, notify characteristic
`FF01`, and writable characteristic `FF02` are available. Candidates are
ordered by:

1. Last successfully connected device
2. Configured default MAC address
3. Strongest RSSI

The selected address is saved only after a successful JBD connection.

## Dashboard data

The live display contains:

- State of charge
- Total pack voltage
- Signed current
- Absolute power
- Temperature
- Cycle count
- Cell count
- Remaining capacity
- Nominal capacity
- NTC count

The detailed values are displayed in a compact 3 x 3 grid next to the SOC arc.

## Troubleshooting

- If the display is blank, verify USB power, ST7789 wiring/pins, backlight
  GPIO27, and the active `cyd` PlatformIO environment.
- If touch is inaccurate, recalibration can be forced temporarily by setting
  `config::kTouchForceCalibrate` in `include/config.h`, uploading once, and
  restoring it to `false`.
- If no BMS appears, move the devices closer, enable the BMS BLE radio, and
  ensure its mobile app or another central is disconnected.
- A generic BLE device can appear in the scan list and still fail JBD
  validation after connection.
- If upload fails, hold the CYD BOOT button while resetting the board, then
  retry.
- To forget the last BMS without modifying source, hold the BOOT button
  continuously for 10 seconds. The display confirms `MAC CLEARED`, then
  returns to the start screen.
- To select a different BMS, tap SCAN on the dashboard, choose another
  candidate, and hold it for two seconds.

## Project layout

```text
include/  Public interfaces, shared data types, configuration, and LVGL config
src/      Application state, BLE, parser, display, button, and storage code
docs/     Usage and development documentation
test/     PlatformIO test location (currently a placeholder)
```

See [docs/USAGE.md](docs/USAGE.md) for operating instructions and
[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) for build, configuration, and
verification guidance.

## License

This project is licensed under the [MIT License](LICENSE).

## Safety

This firmware only reads telemetry and sends the JBD basic-information request.
It does not modify BMS protection limits or settings. Battery systems can be
hazardous: do not treat displayed values as a replacement for the BMS's
protection functions or physical battery safety measures.
