# Circuit boards for the second version

A draft for the owner to review. Nothing here is drawn, ordered or built, and
every part marked "candidate" still has to be checked against its own
datasheet before the schematic is drawn. The prototype's wiring is in
[HARDWARE](HARDWARE.md); this page is only about the second version.

## What was decided

- Carrier boards: bare two-layer boards with through-hole connectors and
  sockets, soldered by hand. Bought modules plug into them. Every connection
  unplugs.
- The base board carries an ESP32-C6 that reads all three sensor sockets and
  talks to the display over the display's CAN socket. Four wires go up the
  neck: 5 V, ground, CAN high, CAN low.
- The 5 V converter is the DROK mini step-down board, set to its fixed 5 V
  output, not its trimmer.
- A one-way device sits at the converter's output, so power from a computer's
  USB, at the display or at the C6 board, cannot reach the converter.

## The base board

```
PD trigger board (9 V, stays on its posts)
   -> J1 -> fuse F1 (2 A) -> J2 (rocker switch, out and back)
   -> U1 DROK converter (fixed 5 V) -> U2 one-way device -> 5 V rail

5 V rail -> J3 to the display's CAN socket (5 V, ground, CAN high, CAN low)
         -> U3 ESP32-C6 board (its 5 V pin; it makes its own 3.3 V)
         -> U4 CAN transceiver
         -> J4, J5, J6 sensor sockets, each through its own resettable fuse

Sensor signals -> pull-up, series resistor, small capacitor
               -> U5 Schmitt-trigger buffers at 3.3 V -> ESP32-C6
```

| Ref | Part | Notes |
|---|---|---|
| J1 | 2-pin JST-XH | 9 V in, from the PD trigger board, which stays on its strengthened posts so its socket still meets the cable's nipple. Same model as the prototype's; the owner has spares |
| F1 | Mini blade fuse, 2 A, in a board-mount holder | The prototype draws under 0.4 A here at its brightest and loudest |
| J2 | 2-pin JST-XH | Out to the rocker switch and back |
| U1 | DROK mini step-down board, fixed 5 V | 13.75 x 19.5 mm, 4.5 mm tall. Five pins in a row: EN, IN+, IN-, OUT-, OUT+. EN is left unconnected. Plugs into a 5-pin socket. Listed for 4.5 to 20 V in and about 2 A continuous. Its chip is not identified |
| U2 | One-way device (ideal diode) on a small breakout board, socketed | Candidates: Adafruit's LM66200 board (2.5 A, up to 5.5 V) or its LM73100 board (5 A, up to 23 V). Either carries the measured current; the choice now rests on whether the LM73100 board's over-voltage cut-off can be set to guard the display's unprotected 5 V input |
| U3 | Waveshare ESP32-C6-DEV-KIT-N8-M, in two 16-pin sockets | Waveshare says its pinout matches Espressif's ESP32-C6-DevKitC-1. Row spacing and pin names to be checked on the board itself when it arrives |
| U4 | MCP2562 CAN transceiver, 8-pin DIP, in a socket | 5 V supply, with its VIO pin on 3.3 V so its logic matches the C6. STBY tied to ground |
| JP1 | 2-pin jumper with a 120 ohm resistor | CAN termination at the base end |
| U5 | 74HC14, 14-pin DIP, in a socket, on 3.3 V | Six Schmitt-trigger inverters, one per socket signal. They invert; the firmware allows for it |
| R, C | Per signal: 4.7 k pull-up to 3.3 V, 10 k in series, 100 pF to ground | The pull-up suits an open-collector Hall sensor. The series resistor lets a 5 V scale output drive the 3.3 V buffer |
| PTC1 to 3 | Resettable fuse, about 0.25 A hold, one per socket | Settles the open question of per-socket fuses |
| J3 | 4-pin JST-XH | 5 V, ground, CAN high, CAN low, by a four-core lead up the neck to the control board, which passes them on to the display |
| J4, J5, J6 | 4-pin JST-XH | To the GX12 sockets SPN, Y and X. Pin 1 is 5 V, pin 2 ground, pins 3 and 4 the two signals, as on the prototype's sockets |

### ESP32-C6 pins (proposed)

Chosen to stay off the chip's strapping pins (GPIO4, 5, 8, 9, 15), its USB
pins (GPIO12, 13) and its console pins (GPIO16, 17).

| Use | Pin |
|---|---|
| SPN socket, signal on pin 3 (the pickup's pulse) | GPIO10 |
| SPN socket, signal on pin 4 (presence, or a second signal) | GPIO11 |
| Y socket, pins 3 and 4 | GPIO18, GPIO19 |
| X socket, pins 3 and 4 | GPIO20, GPIO21 |
| CAN transmit, CAN receive | GPIO22, GPIO23 |
| Status light | GPIO8, the board's own LED |
| Spare | GPIO0, 1, 2, 3, 6, 7 |

Status: **Proposed.** Not wired, not tested.

## The control board

Takes the place of the printed switch plate in the head: same outline, same
four mounting holes, so the bezel does not change for it. It is also where the
head's leads meet. The display's own leads have its 2 mm plug on one end and
loose female jumper sockets on the other, so they plug onto plain 2.54 mm pin
headers here, and nothing is spliced.

| Ref | Part | Notes |
|---|---|---|
| SW1 to 4 | 6 x 6 x 5 mm tactile switches | MODE, MATL, SET, MUTE, at the same centers as now |
| ENC1 | EC11-style rotary encoder with push switch | At the knob's center |
| J1 | 8-pin 2.54 mm pin header | For the display's 12-wire lead, eight wires used. The loose sockets go on in a marked order, or into one 8-way housing so it is a single plug |
| J2 | 4-pin JST-XH | The four-core lead from the base board |
| J3 | 4-pin 2.54 mm pin header | For the display's 4-wire lead to its CAN socket: 5 V, ground, CAN high, CAN low, passed straight through from J2 |
| R, C | Optional filter on each line | Footprints only at first |

The pins are the prototype's: MODE IO28, MATL IO29, SET IO30, MUTE IO31,
knob A IO2, knob B IO3, knob push IO4, and ground. The header's 3V3, IO5,
IO34 and IO36 are not connected.

## Leads

| From | To | Wires |
|---|---|---|
| PD trigger board | Base board J1 | 2 |
| Base board J2 | Rocker switch | 2 |
| Base board J3 | Control board J2, up the neck | 4 |
| Control board J3 | Display's CAN socket, by the display's own 4-wire lead | 4 |
| Base board J4, J5, J6 | GX12 sockets | 4 each |
| Control board J1 | Display's upper header, by the display's own 12-wire lead | 8 used |
| Speaker | Display's speaker socket | As now |

## Second firmware

The ESP32-C6 needs its own small firmware: time-stamp the pickup's pulses,
count the scales later, and send both to the display over CAN. The display
can then update it over the same two wires. The message format is not
designed yet.

## Current

Measured on the prototype at the rocker switch, on the 9 V side: **0.364 A at
most**, with a full white screen at full brightness and the volume all the way
up. That is about 3.4 W in, or roughly 0.6 A at 5 V after the converter. Wi-Fi
was not transmitting; its bursts will add to it for short moments.

Allowing for Wi-Fi bursts, the ESP32-C6 board, the CAN transceiver and three
sensors, the 5 V rail should stay near or under 1.2 A. The converter (about
2 A continuous), a 2 A fuse and either candidate for U2 all have room to
spare. To be measured again on the second version's own bench.

## Still open

- Whether the display's CAN socket already has a termination resistor.
- Input protection: the converter's ceiling is 20 V, and a fault in the PD
  trigger board could deliver that. To be decided.
- The C6 board's real dimensions and row spacing.
- Where the boards mount, and their outlines, which the second housing then
  follows.
- The CAN message format and bit rate.
