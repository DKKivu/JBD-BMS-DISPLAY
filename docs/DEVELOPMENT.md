# Development guide

## Tooling

This is a PlatformIO Arduino firmware project for an ESP32 CYD board. The
active environment is `cyd` and the board type is `esp32dev`.

Dependencies are pinned through caret versions in
[platformio.ini](../platformio.ini):

- TFT_eSPI
- LVGL 9
- NimBLE-Arduino
- ArduinoJson

The active build uses `src/lvgl_display.cpp` and excludes the legacy
`src/ssd1306_display.cpp`.

## Build

From the repository root:

```sh
pio run -e cyd
```

The environment is configured with a 3 MiB factory application partition from
[partitions.csv](../partitions.csv).

## Upload and monitor

```sh
pio run -e cyd -t upload
pio device monitor -e cyd
```

The serial monitor uses 115200 baud.

## Display and touch configuration

TFT_eSPI is configured entirely through `build_flags` in
[platformio.ini](../platformio.ini):

- ST7789 driver
- 240 x 320 panel orientation before the runtime landscape rotation
- CYD SPI, control, backlight, and touch pins
- 40 MHz SPI
- Required GLCD/fonts
- Repository `include/` path

LVGL 9 options live in [include/lv_conf.h](../include/lv_conf.h), including
RGB565 color, 40 KiB LVGL memory, a 33 ms refresh period, enabled fonts, and the
widgets/layouts used by the UI.

Runtime display and touch calibration defaults live in
[include/config.h](../include/config.h). Calibration is persisted in NVS and
can be forced with `kTouchForceCalibrate` during development.

## Application configuration

Edit [include/config.h](../include/config.h) for:

- CYD button and LED GPIOs
- Logical display dimensions
- JBD service and characteristic UUIDs
- Default BMS MAC address
- Basic-information request bytes
- Scan, connect, polling, timeout, retry, refresh, and debounce timings
- Ten-second BOOT hold threshold for clearing the saved BMS MAC
- Maximum number of candidates
- Fallback battery capacity
- Touch calibration/NVS settings
- Connection deadline and temporary error-display duration

Keep per-device MAC addresses and local credentials or secrets in a reviewed
configuration change. Do not commit local credentials, private keys, or
machine-specific environment files.

## Code organization

- `Application` owns state transitions, physical-button behavior, the
  ten-second BOOT MAC-reset gesture, touch action requests, reconnects,
  polling, demo mode, and dashboard scheduling.
- `NimbleBmsClient` owns BLE discovery, candidate ordering, connection
  validation, GATT writes, and notification delivery.
- `FrameParser` assembles fragmented BLE notifications, validates JBD basic
  frames, and produces `Data` values.
- `LVGLDisplay` owns touch input, calibration, LVGL screens, dashboard
  rendering, and UI callbacks. Its dashboard combines an SOC arc with a 3 x 3
  telemetry grid for voltage, current, power, temperature, cycles, cells,
  remaining capacity, nominal capacity, and NTC count.
- `PreferencesLastMacStore` persists the successfully connected BMS address.
- `Button` handles active-low debounce and short/long press detection.
- Interfaces in [include](../include) separate these responsibilities and
  support alternate hardware or future tests.

`main.cpp` creates the concrete components, registers LVGL callbacks into the
application, and drives both the application loop and LVGL handler.

## UI action wiring

The display emits callbacks for:

- START
- DEMO
- SCAN
- RESCAN
- CANCEL
- Candidate selection and connection
- Global two-second touch long press

UI callbacks map to `Application::request...` methods rather than rendering
directly. The current screens are:

- Start
- Scanning
- Connecting/waiting for data
- Candidate selection
- Dashboard
- Temporary status/error message

When adding an action, update the display interface, concrete LVGL callback,
`main.cpp` wiring, and application state handler together.

## BLE and frame behavior

Discovery is not filtered by service UUID before candidates are displayed.
Validation happens when a candidate is selected: the client connects using both
public and random address types as needed and requires service `FF00`, notify
characteristic `FF01`, and writable characteristic `FF02`.

Notifications are assembled across fragmented BLE packets. The parser accepts
complete JBD response command `0x03` frames, checks the status byte and
16-bit checksum, rejects implausible voltage/SOC values, and emits parsed
telemetry outside the critical section.

For temporary raw parser tracing, add `-DDEBUG_BMS_BYTES` to the existing
single `build_flags` entry in [platformio.ini](../platformio.ini), rebuild, and
remove the flag when diagnostics are complete. Preserve the existing display
and LVGL flags.

## Persistence

Two NVS areas are used:

- Namespace `jbd`, key `lastMac`: last successfully connected BMS address
- Namespace `touch`, key `cal`: five-value TFT_eSPI touch calibration data

Normal reboot and upload operations do not clear NVS.

`Application::checkBootMacResetHold()` polls the active-low BOOT pin in the
main loop. Once `kVeryLongPressMs` is reached, `resetStoredMac()` stops or
disconnects BLE, clears `lastMac` through `ILastMacStore`, clears connection
and retry state, and displays a confirmation banner. This is intentionally
separate from the ordinary debounced two-second button handler.

## Verification checklist

Before submitting firmware changes:

1. Run `pio run -e cyd`.
2. Verify first boot without saved data, including touch calibration.
3. Confirm the START screen, DEMO flow, and DEMO exit behavior.
4. Tap START and verify discovery status, RESCAN, and CANCEL.
5. Select and connect to a real JBD device.
6. Confirm service/characteristic validation and the first valid data frame.
7. Confirm SOC, voltage, current, power, temperature, cycle, cell, NTC,
   remaining-capacity, and nominal-capacity values are plausible and agree
   with the BMS vendor application.
8. Reboot and verify touch calibration persists.
9. Verify the last connected device is prioritized during a later scan.
10. Test changing to another BMS and saving its MAC after success.
11. Hold BOOT for 10 seconds and verify BLE stops, the `MAC CLEARED`
    confirmation appears, the saved BMS MAC is removed, and touch calibration
    remains available after reboot.
12. Disconnect the BMS radio and verify retry, timeout, and error return paths.
13. Confirm the status LED and 115200-baud serial diagnostics remain useful.

## Automated tests

The [test](../test) directory is currently a placeholder and no automated test
suite is configured. Add focused PlatformIO tests when behavior can be isolated
from hardware. BLE, touch, and display changes also require the hardware
verification checklist above.

## Generated files

Do not commit `.pio`, downloaded dependency copies, build firmware, compilation
databases, logs, credentials, local environment files, or machine-specific
VS Code settings. See [.gitignore](../.gitignore).

Share only editor recommendations that are intentionally portable.
