# Hardware

The one place that records how Dead Center is wired. If a wire, pin, connector
or housing dimension changes, change it here in the same commit as the code
that depends on it.

Each item is marked **Decided** (built or settled), **Proposed** (suggested,
not yet agreed or wired) or **Open** (still to choose).

Last updated: January 1, 2027.

## Parts

| Part | What it is | Status |
|---|---|---|
| Display board | Waveshare ESP32-P4-WIFI6-Touch-LCD-7B: 7 in, 1024 x 600, capacitive touch, ESP32-P4 with an ESP32-C6 for Wi-Fi. On hand: Waveshare-branded, circuit board marked Rev1.1 | Decided |
| ESP32-P4 chip revision | v3.2, as reported by Waveshare's demo on this board and confirmed by `esptool` (v4.14.0) over the `USB TO UART` port. `esptool` also reports a 40 MHz crystal and 32 MB of flash (maker code c8, device 4019). The firmware must be built for v3.x chips, which is a different build setting from v1.x. The demo reports the board as version 1.0.0; the silkscreen says Rev1.1. The Wi-Fi chip is an ESP32-C6 | Decided |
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
| MODE | Yellow | IO28 | Decided, wired |
| MATL | White | IO29 | Decided, wired |
| SET | Blue | IO30 | Decided, wired |
| MUTE | Green | IO31 | Decided, wired |
| Knob A | Blue | IO2 | Decided, wired |
| Knob B | White | IO3 | Decided, wired |
| Knob push | Yellow | IO4 | Decided, wired |
| Common ground | Black | GND | Decided |

All eight are on the upper 12-pin header (P3), through one of the display's
own 12-wire leads, so the whole control strip is one plug. The lead's unused
wires (3V3, IO5, IO34, IO36) are removed from the plug. Tested on the
prototype with the chip's own pull-ups: each key gives one press under its own
name, and ten clicks of the knob each way count as ten. The lower header (P1) carries the battery pin and is left for the
sensor leads from the base.

The knob's three wires reuse button colors, so keep them bundled and marked.
Red is kept for power only.

The knob gives four counts (one full cycle of A and B) for each click, and
clockwise counts up with A and B wired as above. Measured on the prototype.

On the encoder, the side with three legs is A, common, B (common in the
middle). The side with two legs is the push switch; one of them goes to ground.
The two large tabs only hold it to the board.

The pins were checked against Waveshare's schematic: each goes only to the
header, with no other part on it, and sits in a 3.3 V bank. See "Pins on the
display board's headers".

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
| 5 V into the display | The CAN socket's 5V and GND pins, through one of the board's own 4-wire leads with its other two wires (L, H) removed | Decided. Tested: the display runs Waveshare's demo from the base's power chain |
| Wire | 22 AWG for the power and ground pair, 26 AWG for signals | Decided |
| Grounds | One common ground point for power | Decided |
| Socket supply protection | A 0.2 to 0.5 A resettable fuse on each socket's 5 V pin | Proposed |

### The 5 V converter

A Pololu D36V28Fx step-down regulator (board marked `reg24g`, `0J13687`),
0.7 x 0.8 in, with a 5-pin right-angle header soldered along one edge. The
whole family shares this board, so the marking does not say which output
voltage it is. The 5 V version (D36V28F5) should read 4.8 to 5.2 V, and this
one does. It has no separate negative input: the two GND pins serve both the
input and the output.

Pins along the edge, reading the labels on the underside:

| Pin | Wire |
|---|---|
| OUT | Red, to the display and the sockets' pin 1 |
| GND | Black, from the PD board's negative |
| GND | Black, to the display and the sockets' pin 2 |
| IN | Red, from the rocker switch |
| EN | Nothing. The regulator is on by default |

- PG, the single hole set in from the edge, is not used.
- Seen from the component side the order is reversed: EN is the pin beside
  the mounting hole and OUT is at the corner.
- The nest on the prototype's bottom plate does not fit this board once its
  wires are on. On the prototype the nest was cut away and the converter sits
  on a nylon standoff between the PD board and its own mounting hole, with a
  little trimmed from one magnet well's wall. The second housing drops the
  nest: the converter plugs into the base board.

Status: **Decided.** It is the 5 V version: 9.25 V measured at its input from the PD board, and 5.08 V at the ends of the display's leads with no load.

### How the display board takes 5 V

From Waveshare's schematic:

```
USB-C ports -> one-way switches -> charger and VCC_5V -> ON/OFF slide switch -> Core_5V
                                                                                   |
                         CAN and RS485 sockets' "5V" pins are on Core_5V  ---------+
                         Core_5V -> 3.3 V regulator, backlight, everything else
```

- **The two 12-pin headers have no 5 V pin.** An earlier build step said they
  did; that was wrong.
- The "5V" pins of the CAN and RS485 sockets are the board's main 5 V rail
  (Core_5V), after the board's own ON/OFF slide switch. Feeding 5 V in there
  powers the board directly. The one-way switches keep it from flowing back
  out of the USB-C ports or into the battery circuit.
- Fed this way, the slide switch on the board no longer turns it off. The
  rocker switch on the base is the power switch.
- From a computer's USB the slide switch does matter: with it off, the board
  stays dark and the computer sees no serial port. With it on, the port marked
  `USB TO UART` shows up on a Mac as `/dev/cu.usbmodem` followed by a number,
  with no driver to install. Seen on the prototype, with the base switched off.
- **Nothing protects this input.** The USB ports have clamps; this pin has
  none, and there is no reverse-polarity protection. Check the lead with a
  meter at its plug, 4.9 to 5.3 V with the right polarity, before it ever
  goes into the board.
- No lithium cell is fitted, and none is charged when fed this way.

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

Status: Decided, from the housing design. Checked on the prototype: the footer
labels sit above their keys and the knob.

## Pins on the display board's headers

From Waveshare's schematic for the ESP32-P4-WIFI6-Touch-LCD-7B, and the
silkscreen of the board on hand (marked Rev1.1). The headers are 2 mm pitch
shrouded sockets (PH2.0), not pin headers. The board comes with two 12-wire
and four 4-wire leads that fit them, ending in single jumper sockets.

Upper header, P3:

| Pin | Marked | Notes |
|---|---|---|
| 12 | 3V3 | Output of the board's 3.3 V regulator |
| 11 | GND | |
| 10 to 7 | IO2, IO3, IO4, IO5 | Free. 3.3 V bank. They are the chip's JTAG pins at reset, which a switch to ground does not disturb |
| 6 to 3 | IO28, IO29, IO30, IO31 | Free. 3.3 V bank |
| 2 | IO34 | Read at reset to choose how the chip starts. Do not use |
| 1 | IO36 | Read at reset, with a 10 kOhm pull-up on the board. Do not use |

Lower header, P1:

| Pin | Marked | Notes |
|---|---|---|
| 12 | BAT | The lithium cell's terminal. Nothing of ours connects here |
| 11, 8 | GND | |
| 10 | 3V3 | |
| 9 | VO4 | The chip's own regulator output for the SD card's pin bank |
| 7 to 5 | IO46, IO47, IO48 | Free, but in the VO4 bank: their voltage follows VO4, which the firmware sets for the SD card. Use only once that is fixed at 3.3 V |
| 4 to 1 | IO49, IO50, IO51, IO52 | Free. 3.3 V bank |

- "Free" means the schematic shows the pin going to the header and nowhere
  else.
- **No key or knob wire goes on IO34 or IO36.** GPIO34 to GPIO38 are read at
  reset, and MODE and MUTE are held down at power-on for the full reset.
- Twelve pins are plainly usable (IO2 to IO5, IO28 to IO31, IO49 to IO52).
  The controls take seven. Three sockets with two signal wires each take six,
  which is one more than is left, so one sensor wire will need IO46 to IO48
  or a shared presence line. Open.
- Other pins the board already uses, for reference: GPIO7 and GPIO8 are I2C
  (touch, audio), GPIO20 reads the battery, GPIO21 and GPIO22 are CAN,
  GPIO26 and GPIO27 are RS485, GPIO35 is the BOOT button, GPIO39 to GPIO44
  are the SD card.
- The ESP32-C6 that does the Wi-Fi is on GPIO14 to GPIO17 (SDIO data 0 to 3),
  GPIO18 (clock), GPIO19 (command) and GPIO54 (its reset). From Waveshare's own
  Wi-Fi example for this board, and confirmed on the board on hand: the chip
  answers there and finds networks. None of these reach a header.

## For the firmware

- MODE and MUTE must be readable the moment the unit powers up, before the logo
  appears, since holding both at power-on asks for a full reset.
- A full reset also erases the stored Wi-Fi network, which is in the ESP32-C6's
  own flash. Erasing this chip's flash does not touch it.
- The ESP32-C6 came with software too old to report its version. The library
  here (ESP-Hosted 2.13.1) warns about it, but searching and failed joins work.
- The build is set for v3.1 chips and newer, in `firmware/sdkconfig.defaults`.
  It boots on this board, over USB, and reports a v3.2 chip.
- The boot log and our own messages come out on GPIO37 and GPIO38, which reach
  the `USB TO UART` port, at 115200 baud. Use those two pins for nothing else.
- The display runs on GPIO32 (backlight) and GPIO33 (panel reset), and touch on
  the I2C pins, GPIO7 and GPIO8, as set in Waveshare's board package. The
  touch chip is a GT911 and answers at address 0x14.
- The touch panel already reads the same way up as the picture. The board
  package flips it both ways by default, which put every touch in the opposite
  corner; the firmware turns that off.
- The speaker works, through the board's ES8311 audio chip (I2C, and I2S on
  GPIO9 to GPIO13) and its amplifier, switched by GPIO53. Tested on the
  prototype with a temporary build, over USB power: the owner heard steady
  tones and a sweep from 200 to 5,000 Hz, all clean. Not tested: how well it
  carries over a running lathe, and its power rating is not known. The
  firmware itself makes no sound yet.
- The log line `GPIO 32 is not usable, maybe conflict with others` is harmless:
  the board package sets up the backlight pin twice.
- A reset from the computer through that port is reported as a power-on, so the
  two cannot be told apart by the reset reason.

## What the prototype taught

The first housing is built and wired, and is now the prototype. Found while
building it:

- The 5 V converter's nest and the fuse's slot are both too small once the
  wires and spade connectors are on. The fuse lies loose in the base, with
  heat-shrink over all bare metal.
- The display board only just fits in the head's depth with its leads plugged
  into the back.
- The speaker would not slide into the neck with its lead attached until a
  notch was cut for the lead.
- Sprayed paint in the sunk key legends did not work. Sanding the TPU panel's
  face with 120, 180 and then 200 grit gives a good matte surface.
- The turntable, the tilt hinge and the magnetic base work well and are kept.

## The second version (planned, not built)

The owner's decisions. Nothing here is built or tested yet.

- **A second housing**, kept apart from the prototype's: 2 mm more depth in
  the head, a seating lip on the head's and the base's seams, a relief for the
  speaker's lead, room for washers under the screws on the back of the head,
  and two-color printed legend tiles on the keys in place of paint.
- **Its own circuit boards**, built as carrier boards: bare boards with
  through-hole connectors and sockets, soldered by hand, that the bought
  modules plug into. Every connection unplugs; no leads are soldered from
  part to part.
- **A base board** with the power chain (PD input, fuse, rocker, 5 V
  converter), a one-way device in the 5 V feed so a computer's USB cannot
  back-feed the converter, and an ESP32-C6 module.
- **The ESP32-C6 reads all three sockets**, the spindle pickup included, and
  talks to the display over the display's CAN socket. Only four wires go up
  the neck: 5 V, ground, CAN high and CAN low. This needs a second firmware,
  for the C6. The prototype keeps reading the pickup on the display's own
  pins.
- **A control board** in the head carries the four keys and the knob in place
  of the printed switch plate, and plugs into the display's upper header.
- **Socket labels**, from the rocker switch outward: SPN, Y, X.

The parts, connectors and pins chosen for it are in [BOARDS](BOARDS.md).

## Open items

- **Never connect a computer's USB to the display while the base's power lead
  is in the CAN socket.** USB power reaches the 5 V converter's output back
  through that lead, and this converter must not be fed that way: Pololu's
  staff applied a little over 5 V to the output of a D36V28Fx and measured
  over 60 V on its input, which is above the 50 V it is rated for. Switching
  the base off does not help. Unplug the lead first. Confirmed from Pololu's
  forum; the high voltage was not measured on this unit.
- Proposed, to remove that trap for good: an ideal-diode module in the red
  lead at the converter's output, which is the fix Pololu's staff suggest.
  Not bought or fitted. Whether base power and USB power may then be present
  together is still to be confirmed.
- Choose the GPIO pins.
- Agree the socket pin layout and the presence wire.
- Choose and mark the spindle socket.
- Decide on per-socket fuses.
