# Hardware

The one place that records how Dead Center is wired. If a wire, pin, connector
or housing dimension changes, change it here in the same commit as the code
that depends on it.

Each item is marked **Decided** (built or settled), **Proposed** (suggested,
not yet agreed or wired) or **Open** (still to choose).

Last updated: December 31, 2026.

## Parts

| Part | What it is | Status |
|---|---|---|
| Display board | Waveshare ESP32-P4-WIFI6-Touch-LCD-7B: 7 in, 1024 x 600, capacitive touch, ESP32-P4 with an ESP32-C6 for Wi-Fi. On hand: Waveshare-branded, circuit board marked Rev1.1 | Decided |
| ESP32-P4 chip revision | Not read yet. It is separate from the board's Rev1.1 and decides a firmware build setting (v1.x and v3.x chips need different builds). Read it with `esptool chip-id` or from the boot log before the first build | Open |
| Buttons | Four 6 x 6 x 5 mm tactile switches: MODE, MATL, SET, MUTE | Decided |
| Knob | EC11-style rotary encoder with push switch (CYT1100) | Decided |
| Sensor sockets | Three GX12 4-pin sockets on the back of the base | Decided |
| Spindle pickup | Hall-effect switch with open-collector output (A3144 or SS441A class) | Type decided, exact part open |
| Magnet collar | Split ring on the spindle's rear tube, eight 6 x 3 mm magnets, evenly spaced | Decided |
| Speaker | The board's own speaker, in the neck, on the board's speaker connector | Decided |
| Power | USB-C PD trigger board set to 9 V, then a 2 A blade fuse, a rocker switch and a fixed 5 V converter rated for at least 20 V in | Decided |

Do not fit a non-rechargeable coin cell (such as a CR1220) in the board's clock
battery holder. It is for a rechargeable 3 to 3.3 V cell only.

## Buttons and knob

Every switch connects its GPIO to ground when pressed. The firmware turns on
the pin's pull-up to 3.3 V, so a pressed switch reads low. All switch grounds
and the encoder's common share one black wire.

| Control | Wire color | GPIO | Status |
|---|---|---|---|
| MODE | Yellow | Not assigned | Wire decided, pin open |
| MATL | White | Not assigned | Wire decided, pin open |
| SET | Blue | Not assigned | Wire decided, pin open |
| MUTE | Green | Not assigned | Wire decided, pin open |
| Knob push | Yellow | Not assigned | Wire decided, pin open |
| Knob A | Blue | Not assigned | Wire decided, pin open |
| Knob B | White | Not assigned | Wire decided, pin open |
| Common ground | Black | GND | Decided |

The knob's three wires reuse button colors, so keep them bundled and marked.
Red is kept for power only.

On the encoder, the side with three legs is A, common, B (common in the
middle). The side with two legs is the push switch; one of them goes to ground.
The two large tabs only hold it to the board.

GPIO numbers will be chosen once the board is on the bench and its free header
pins are confirmed. Seven are needed here, plus up to three per sensor socket.

## Sensor sockets

Three GX12 4-pin sockets sit in a row on the back of the base, 19 mm apart.

| Item | Detail | Status |
|---|---|---|
| Which socket is the spindle pickup | To be chosen and marked on the housing | Open |
| Markings on the housing | The printed base has none yet; setup tells the user to use "the socket marked SPINDLE" | Open |
| Pin layout | See the table below | Proposed |

Proposed pin layout, the same for every socket so a plug in the wrong socket
does no damage:

| Pin | Spindle pickup | Axis scale (later) |
|---|---|---|
| 1 | +5 V | +5 V |
| 2 | Ground | Ground |
| 3 | Pulse signal | Signal A |
| 4 | Presence: linked to pin 2 inside the pickup's plug | Signal B |

Confirm this against the pin numbers molded into the connectors before
soldering any socket.

### Spindle pickup signal

- The Hall switch is powered from 5 V. Its output is open-collector, so it only
  ever pulls the line to ground.
- The pull-up goes to **3.3 V**, never 5 V: the board's GPIO pins are not
  5 V tolerant. Start with 10 kOhm; drop to between 2.2 and 4.7 kOhm if the
  signal picks up noise over the cable.
- One pulse per magnet, eight per turn. At 2,000 RPM that is 267 pulses a
  second, 3.75 ms apart.
- The number of magnets on the standard collar is part of the machine's
  profile (`pickup.magnets` in `machines/clausing-1301.json`: 8). A profile is
  refused if its magnets would pass less than 1.5 ms apart at the machine's
  top speed, since pulses closer than 1 ms are treated as noise.

### Presence wire

Status: **Proposed.** Without it the firmware cannot tell an unplugged pickup
from a stopped spindle. With pin 4 linked to ground in the plug and pulled up
on the board, plugged in reads low and unplugged reads high. The firmware
treats an unwired presence pin as "unknown" and still works.

### Axis scales, later

Most linear scales put out 5 V signals. They must go through a 5 V-tolerant
Schmitt-trigger buffer powered from 3.3 V (74LVC14 or 74AHC14 class) before
reaching a GPIO. A four-wire scale uses all four pins, so it has no presence
wire and is detected by movement instead.

## Power

```
USB-C PD adapter -> 4 m USB-C cable -> PD trigger (9 V) -> 2 A fuse -> rocker switch
    -> 5 V converter -> display board 5 V and sensor sockets pin 1
```

| Item | Detail | Status |
|---|---|---|
| Wire | 22 AWG for the power and ground pair, 26 AWG for signals | Decided |
| Grounds | One common ground point for power | Decided |
| Socket supply protection | A 0.2 to 0.5 A resettable fuse on each socket's 5 V pin | Proposed |

### USB-C cable and its screw cap

The power cable enters through a threaded nipple on the base's rear face, and
a printed cap screws on behind the plug so a tug on the cable cannot pull it
out. Measured on the cable in use (round cable, knurled metal plug):

| What | Size |
|---|---|
| Cable diameter | 5.98 mm |
| Plug, cable end to metal tip | 32.94 mm |
| Smooth rear cap | 9.99 mm diameter, 5.96 mm long |
| Knurled collar | 11.29 mm diameter, 9.69 mm long |
| Front body, collar to metal | 10.48 mm long; flat section 9.87 x 5.74 mm |
| Metal tip | 6.99 mm long |
| Plug seated in the PD trigger: base's rear face to the plug's cable end | 27.7 mm |

- The cap is orange PETG, like the knob. Its depth is set from the 27.7 mm
  figure with 0.5 mm of end play, and it closes against the base's rear face
  so tightening it cannot press the plug into the socket.
- The socket, not the opening, is what stops the plug. The PD trigger's
  socket sits about 4.5 mm further out than the housing model first assumed.
- A different cable needs the 27.7 mm figure measured again and a new cap.

Status: **Decided**, measured on the bench. The cap is not printed yet.

## Where the controls sit under the screen

The footer labels are placed from these, in `core/src/dc_controls.c`. X is
measured from the middle of the head, positive to the viewer's right.

| Item | Value |
|---|---|
| Lit area of the screen | 154.58 mm wide, centered at -1.8 mm |
| Key centers | -67.0, -39.5, -12.0 and +15.5 mm (MODE, MATL, SET, MUTE) |
| Key width | 24 mm |
| Knob center | +58.0 mm |

Status: Decided, from the housing design. Still to check on the assembled unit.

## Pins on the display board's headers

Read from the silkscreen of the board on hand (marked
`ESP32-P4-WIFI6-Touch-LCD-7B Rev1.1`). The ESP32-P4 itself is under the
shield of the `ESP32-P4-Core` module, so its markings cannot be seen.

| Header | Pins, in order |
|---|---|
| 12-pin, upper | 3V3, GND, IO2, IO3, IO4, IO5, IO28, IO29, IO30, IO31, IO34, IO36 |
| 12-pin, lower | BAT, GND, 3V3, VO4, GND, IO46, IO47, IO48, IO49, IO50, IO51, IO52 |
| Small sockets | RS485 (5V, GND, A, B), CAN (5V, GND, L, H), UART (VCC, GND, RXD, TXD), I2C (VCC, GND, SDA, SCL), SPK, BAT |
| USB | `USB TO UART` (flashing and the serial log), a second USB-C, and a USB-A `USB OTG` |

- **Do not put a key or the knob on IO34 or IO36.** On the ESP32-P4, GPIO34 to
  GPIO38 are read at reset to choose how the chip starts, and MODE and MUTE
  are held down at power-on for the full reset. Check the others against
  Espressif's datasheet and Waveshare's schematic before any is chosen: which
  are free, and which voltage each bank runs at (VO4 sets one bank's level).
- Status: **Open.** No pin is assigned yet.

## For the firmware

- MODE and MUTE must be readable the moment the unit powers up, before the logo
  appears, since holding both at power-on asks for a full reset.
- A full reset sets `wipe_wifi`; the firmware must then erase the stored Wi-Fi
  network.

## Open items

- Read the ESP32-P4's chip revision from the board, and set the firmware build for it.
- Choose the GPIO pins.
- Agree the socket pin layout and the presence wire.
- Choose and mark the spindle socket.
- Decide on per-socket fuses.
- Confirm the footer labels line up with the keys on the assembled unit.
