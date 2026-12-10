# Operating the monitor

## Power-up sequence

At startup the firmware:

1. Initializes the serial port, status LED, buttons, OLED, and BLE stack.
2. Loads the last connected MAC address from non-volatile storage (NVS).
3. Starts a scan and automatically selects that address when it is found, or
   displays the ready prompt when no saved address exists.

The startup scan follows the same 1.5-second discovery-settle period as a manual
scan. Automatic connection occurs only when the saved address is among the
discovered candidates after they are sorted.

## Controls

Both the main button on GPIO4 and the ESP32-C3 BOOT button on GPIO9 use the
same behavior.

| State | Short press | Long press |
|---|---|---|
| Idle/disconnected | Scan for BMS devices | No separate action |
| Scanning | Cancel scan | No separate action |
| Selecting | Move to the next candidate | Connect to selected candidate |
| Connected/data | Start a new scan | No separate action |
| Retrying | Stop retries and return to disconnected state | No separate action |

Buttons are active-low. A stable press of 2 seconds is treated as a long press.

## Candidate list

Candidates are sorted by:

1. Last connected device
2. Configured default device
3. Other devices by RSSI

The list shows at most 12 discovered devices. In the display, `>` identifies
the selection, `*` marks the saved last device, and `+` marks the default MAC
configured in [include/config.h](../include/config.h).

The scanner records BLE MAC addresses. It validates a candidate as JBD only when
connection succeeds and service `FF00` contains notify characteristic `FF01`
and writable characteristic `FF02`. The client tries both public and random BLE
address types. Generic BLE devices can therefore appear in the list and still
be rejected when selected.

## Dashboard

The live dashboard displays:

- Charging mode (`CHRG`), discharging mode (`DCHG`), or `IDLE`
- State of charge
- Total voltage
- Current (signed)
- Power
- Temperature
- Remaining and nominal capacity
- Cycle count
- Cell and NTC counts

The serial output provides state transitions, scan results, retry attempts,
parser errors, and BLE diagnostics at 115200 baud.

The status LED blinks every 500 ms while scanning, connecting, or retrying. It
is driven low while valid data is being received and high in other states.

## Changing the BMS

To select a different JBD device:

1. Short-press a button while connected to start a new scan.
2. Wait for the candidate list.
3. Short-press to move the selection.
4. Long-press to connect.

A successful connection replaces the saved last device in NVS. Failed attempts
do not erase the previous saved address.

## Clearing the saved device

There is no on-screen clear command in the current firmware. To clear it in a
development build, invoke
`PreferencesLastMacStore::clear()` during startup, upload once, then remove the
call. This is a development-only procedure in the current firmware. A normal
power cycle does not clear NVS.

## Reconnection and timeouts

The firmware sends a JBD basic-information request every 3 seconds. If the BLE
connection is lost or no data is received for 15 seconds, it attempts the saved
device every 3 seconds up to 10 times. The user can stop retries with a short
button press.

## Limits and safety

The monitor is read-only and periodically sends the JBD basic-information
request command. It does not configure or balance the battery. A BLE packet or
displayed value must not be treated as a replacement for the BMS's protection
functions or physical battery safety measures.
