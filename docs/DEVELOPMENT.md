# Development guide

## Build

The project uses the `esp32-c3-devkitm-1` PlatformIO environment:

```sh
pio run -e esp32-c3-devkitm-1
```

Dependencies, framework versions, upload rate, USB CDC flags, and compiler
settings are defined in [platformio.ini](../platformio.ini).

## Upload and monitor

```sh
pio run -e esp32-c3-devkitm-1 -t upload
pio device monitor -e esp32-c3-devkitm-1
```

The serial monitor uses 115200 baud. USB CDC starts during boot, so the serial
connection may briefly disconnect while the board resets.

## Configuration

Edit [include/config.h](../include/config.h) for:

- OLED GPIOs and I2C address
- Button and LED GPIOs
- JBD service/characteristic UUIDs
- Default BMS MAC address
- Scan, connect, polling, data timeout, retry, and debounce timings
- Maximum number of candidates
- Fallback battery capacity

Keep per-board or per-device values in a reviewed configuration change rather
than committing local credentials or secrets.

## Frame tracing

For temporary raw BMS frame diagnostics, enable the commented tracing flag in
[platformio.ini](../platformio.ini):

```ini
build_flags = ${env.build_flags} -DDEBUG_BMS_BYTES
```

When the build flags line is duplicated, use one complete `build_flags`
definition so the existing USB and debug flags are preserved. Rebuild after
changing it and disable byte tracing for normal use.

## Code organization

- `Application` owns state transitions, button behavior, reconnects, periodic
  requests, and dashboard scheduling.
- `NimbleBmsClient` owns discovery, candidate handling, BLE connection, GATT
  writes, and notification delivery.
- `FrameParser` assembles fragmented BLE notifications and validates complete
  JBD frames.
- `SSD1306Display` renders messages, candidates, and battery telemetry.
- `PreferencesLastMacStore` persists the selected BMS address in NVS.
- Interfaces in [include](../include) isolate these responsibilities for future
  tests or alternate hardware.

## Verification checklist

Before merging firmware changes:

1. Run `pio run -e esp32-c3-devkitm-1`.
2. Verify first boot with no saved device and a manual scan.
3. Select and connect to a JBD device.
4. Confirm dashboard values agree with the BMS vendor application.
5. Confirm a reconnect occurs after reset.
6. Test scan cancellation and selection cycling.
7. Disconnect the BMS radio and confirm retry/connection-loss handling.
8. Confirm the OLED and serial messages remain readable.

## Generated files

Do not commit `.pio`, downloaded dependency copies, build firmware, compilation
databases, or machine-specific VS Code settings. See [.gitignore](../.gitignore).
Keep [.vscode/extensions.json](../.vscode/extensions.json) if it contains
shareable extension recommendations.
