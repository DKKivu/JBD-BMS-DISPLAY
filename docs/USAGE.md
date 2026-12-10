# Operating the monitor

## Power-up sequence

At startup the firmware:

1. Initializes the serial port, status LED, CYD button, touch display, LVGL,
   and BLE stack.
2. Loads saved touch calibration and the last connected BMS MAC address from
   non-volatile storage (NVS).
3. Shows the start screen with START and DEMO actions.

On a device without saved touch calibration, the display first asks you to
touch several crosshairs. Complete each prompt; the calibration is persisted
for later boots.

Startup does not begin a BLE scan automatically. The saved MAC is used to mark
and prioritize the matching candidate during a scan initiated by the user.

## Touch controls

The primary workflow uses the resistive touchscreen:

### Start screen

- Tap **START** to scan for BLE devices.
- Tap **DEMO** to display simulated telemetry without connecting to a BMS.

### Scanning screen

- **CANCEL** stops the scan and returns to the start screen.
- **RESCAN** stops and restarts discovery.
- Candidate discovery continues until the application enters selection after
  its settle period, or for up to the 20-second no-device scan timeout.

### Candidate list

- Tap a candidate to select it; the selected row becomes orange.
- Hold a candidate for two seconds to connect to that candidate.
- **RESCAN** starts a new discovery cycle.
- **CANCEL** returns to the start screen.

The list is scrollable when the number of candidates exceeds the available
screen space.

### Dashboard

- Tap **SCAN** to disconnect and search for another BMS.
- Hold the screen for two seconds to start a new scan.

### Demo mode

- Hold the screen for two seconds to leave demo mode and return to the start
  screen.

## BOOT button controls

The CYD BOOT button is GPIO0 and is active-low. A stable two-second press is a
long press.

| State | Short press | Long press |
|---|---|---|
| Idle/disconnected | Start a scan | No separate action |
| Scanning | Stop the scan | No separate action in the button state handler; a touch hold cancels |
| Selecting | Move to the next candidate | Connect to the selected candidate |
| Connected/data | Start a new scan | No separate action in the button state handler; a touch hold starts a scan |
| Retrying | Stop retries and return to idle | No separate action |

Touch and button actions are complementary; the global two-second touch hold
is implemented separately from the physical-button state handler.

## Candidate list

The scanner accepts up to 12 discovered BLE addresses. After the scan settles,
it orders candidates by:

1. Last successfully connected device
2. Configured default device
3. RSSI, strongest signal first

The list currently displays each MAC address and RSSI. Saved/default status is
used for ordering but is not rendered as a separate marker.

A scanned address is not considered a validated JBD device until connection
succeeds and the expected service and characteristics are present:

- Service: `FF00`
- Notify characteristic: `FF01`
- Write characteristic: `FF02`

The BLE connection tests both public and random MAC address types.

## Dashboard

The current dashboard displays:

- State of charge in a circular arc and percentage label
- Total voltage
- Signed current
- Absolute power
- Temperature
- Cycle count

The application parses remaining capacity, nominal capacity, cell count, and
NTC count, but those values are not currently shown by the LVGL dashboard.

Demo mode uses generated values to exercise the same dashboard without a BLE
connection. Demo values are not battery telemetry.

## Changing the BMS

1. Tap SCAN on the dashboard.
2. Wait for the candidate list.
3. Tap a row to select it, or tap and hold it to connect immediately.
4. If the connection succeeds, its MAC address replaces the saved address in
   NVS.

A failed attempt does not erase the previous saved address.

## Reconnection and failures

The application polls the connected BMS every three seconds. It enters retry
mode when:

- The BLE link is lost, or
- No valid data is received for 15 seconds.

Retry mode attempts the saved device up to 10 times, waiting three seconds
between attempts. A 30-second connection-session deadline aborts stalled
connecting, connected-without-data, and retry sequences. Error screens are
shown briefly before the application returns to the candidate list or title
screen.

## Clearing saved data

There is no on-screen clear command.

- The last BMS MAC is stored by `PreferencesLastMacStore` in NVS namespace
  `jbd`, key `lastMac`.
- Touch calibration is stored in NVS namespace `touch`, key `cal`.

For development, values can be cleared temporarily in source and then restored
before committing, or `config::kTouchForceCalibrate` can force a new touch
calibration. A normal reboot or power cycle does not clear NVS.

## Serial diagnostics

Serial output is available at 115200 baud and reports state transitions, scan
results, connection attempts, retry attempts, touch actions, parser errors, and
BLE diagnostics.

## Limits and safety

The monitor sends the JBD basic-information request and does not configure,
balance, or otherwise modify the battery. Treat the firmware, BLE packet, and
displayed values as diagnostic aids only. They are not a replacement for the
BMS's protection functions or safe battery-system design and maintenance.
