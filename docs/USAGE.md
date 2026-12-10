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
long press. Holding the same button continuously for 10 seconds performs a
saved-MAC reset regardless of the current application state.

| State | Short press | Long press |
|---|---|---|
| Idle/disconnected | Start a scan | No separate action |
| Scanning | Stop the scan | No separate action in the button state handler; a touch hold cancels |
| Selecting | Move to the next candidate | Connect to the selected candidate |
| Connected/data | Start a new scan | No separate action in the button state handler; a touch hold starts a scan |
| Retrying | Stop retries and return to idle | No separate action |

Touch and button actions are complementary; the global two-second touch hold
is implemented separately from the physical-button state handler.

### Clear the saved BMS

Hold the BOOT button for 10 continuous seconds to forget the last successfully
connected BMS. The application:

1. Stops scanning or disconnects the active BLE client.
2. Removes the saved BMS MAC from NVS and RAM.
3. Cancels demo, retry, automatic-connect, and selection state.
4. Shows `MAC CLEARED`, `READY TO PAIR`, and `TAP START TO SCAN`.
5. Returns to the start screen after the status banner times out.

The action clears the BMS address only. Saved touch calibration is preserved.
Because a two-second long press is detected before the ten-second reset, the
current state's normal long-press action may run while the button is still held;
the reset still executes when the hold reaches ten seconds.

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
- Cell count
- Remaining capacity in amp-hours
- Nominal capacity in amp-hours
- NTC count

The dashboard uses a 3 x 3 grid beside the SOC arc. Its rows show
voltage/current/power, temperature/cycles/cells, and
remaining/nominal-capacity/NTC count.

Demo mode uses generated values to exercise the same dashboard without a BLE
connection. It provides simulated voltage, current, power, temperature, SOC,
cycles, capacity, and sensor/count fields. Demo values are not battery telemetry.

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

There is no on-screen clear command. The supported runtime method for clearing
the saved BMS is to hold the physical BOOT button continuously for 10 seconds.

- The last BMS MAC is stored by `PreferencesLastMacStore` in NVS namespace
  `jbd`, key `lastMac`.
- Touch calibration is stored in NVS namespace `touch`, key `cal`.

The BOOT hold removes only the `lastMac` key. It does not clear touch
calibration. For development, `config::kTouchForceCalibrate` can force a new
touch calibration. A normal reboot or power cycle does not clear either stored
value.

## Serial diagnostics

Serial output is available at 115200 baud and reports state transitions, scan
results, connection attempts, retry attempts, touch actions, parser errors, and
BLE diagnostics. It also reports when the BOOT reset hold starts and confirms
when the saved MAC is cleared.

## Limits and safety

The monitor sends the JBD basic-information request and does not configure,
balance, or otherwise modify the battery. Treat the firmware, BLE packet, and
displayed values as diagnostic aids only. They are not a replacement for the
BMS's protection functions or safe battery-system design and maintenance.
