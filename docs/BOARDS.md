# Circuit boards for the second version

The owner has approved this plan and both boards' layouts. The base board's
schematic is at revision C and the control board's at revision A. The files
for the board maker are written, and the owner ordered both boards from
JLCPCB on January 1, 2027. Nothing is built. The
prototype's wiring is in
[HARDWARE](HARDWARE.md); this page is only about the second version.

The board design files are KiCad files, kept with the housing's CAD files and
not in this repository.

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
  USB, at the display or at the C6 board, cannot reach the converter. It is
  Adafruit's LM73100 board, which also cuts the 5 V feed off if the converter
  ever fails and passes its input voltage through.
- The boards are made by JLCPCB. Leads are JST-XH; the owner has the kit and
  the crimper.
- The owner tested the DROK board in its fixed 5 V mode and reports it good.

## The base board

```
PD trigger board (9 V, stays on its posts)
   -> J1 -> fuse F1 (2 A) -> J2 (rocker switch, out and back)
   -> U1 DROK converter (fixed 5 V) -> U2 one-way device -> 5 V rail
   (D1, a surge diode, sits across the 9 V line after the fuse)

5 V rail -> J3 to the display's CAN socket (5 V, ground, CAN high, CAN low)
         -> D2 -> U3 ESP32-C6 board (its 5 V pin; it makes its own 3.3 V)
         -> U4 CAN transceiver
         -> J4, J5, J6 sensor sockets, each through its own resettable fuse

Sensor signals -> pull-up, series resistor, small capacitor
               -> U5 Schmitt-trigger buffers at 3.3 V -> ESP32-C6
```

| Ref | Part | Notes |
|---|---|---|
| J1 | 2-pin JST-XH, side-entry (S2B-XH-A), on the underside | 9 V in, from the PD trigger board, which stays on its strengthened posts so its socket still meets the cable's nipple. Same model as the prototype's; the owner has spares |
| F1 | Mini blade fuse, 2 A, in a board-mount holder | The prototype draws under 0.4 A here at its brightest and loudest. Holder proposed: Keystone 3568 |
| D1 | P6KE18CA surge diode, across the 9 V line after the fuse | The converter is listed for 20 V at most, and a PD trigger board at fault could deliver that. Above about 17 V this diode conducts and takes the fuse with it. It has no polarity, so it cannot be fitted backward |
| J2 | 2-pin JST-XH, side-entry (S2B-XH-A), on the underside | Out to the rocker switch and back |
| U1 | DROK mini step-down board, fixed 5 V | 13.75 x 19.5 mm, 4.5 mm tall. Five pins in a row: EN, IN+, IN-, OUT-, OUT+. EN is left unconnected. Plugs into a 5-pin socket. Listed for 4.5 to 20 V in and about 2 A continuous. Its chip is not identified. The owner measured its pins at 2.54 mm apart |
| U2 | Adafruit LM73100 ideal diode board (product 6359), in a 9-pin socket | Lets current out to the 5 V rail and none back. 25.4 x 17.78 mm. Its header, in order: VIN, GND, EN, OVLO, PG, PGTH, DVDT, IMON, VOUT (read from Adafruit's published board file). Only VIN, GND, OVLO and VOUT are used. Its screw terminals are left off. Chosen over Adafruit's LM66200 board because that chip cannot survive more than 6 V and has no cut-off |
| R1, R2 | 390 k and 22 k, 1 %, in series from the converter's output to U2's OVLO pin | Sets U2 to shut off when its input passes about 5.7 V, so a failed converter cannot put 9 V into the display. See "The over-voltage setting" below |
| C1 | 100 uF, 16 V | On the 5 V rail |
| D2 | 1N5817 | Between the 5 V rail and the C6 board's 5 V pin, so a computer's USB at the C6 board powers that board alone |
| U3 | Waveshare ESP32-C6-DEV-KIT-N8-M, soldered down by its own two rows of pins (J7 and J8 on the schematic), with no sockets | Waveshare says its pinout matches Espressif's ESP32-C6-DevKitC-1, and the schematic uses Espressif's published pin order. The owner confirmed the rows are 22.86 mm apart, and sent Waveshare's own pinout drawing for this board, which agrees pin for pin |
| U4 | MCP2562 CAN transceiver, 8-pin DIP, in a socket | 5 V supply, with its VIO pin on 3.3 V so its logic matches the C6. STBY tied to ground |
| JP1, R3 | 2-pin jumper with a 120 ohm resistor | CAN termination at the base end |
| U5 | 74HC14, 14-pin DIP, in a socket, on 3.3 V | Six Schmitt-trigger inverters, one per socket signal. They invert; the firmware allows for it |
| R4 to R15, C7 to C12 | Per signal: 4.7 k pull-up to 3.3 V, 10 k in series, 100 pF to ground | The pull-up suits an open-collector Hall sensor. The series resistor lets a 5 V scale output drive the 3.3 V buffer |
| F2 to F4 | Resettable fuse, about 0.25 A hold, one per socket, with a 100 nF capacitor after each | Settles the open question of per-socket fuses. Part proposed: Bourns MF-R025 |
| J9 | 8 pads for a pin header, not fitted | 3.3 V, ground and the six spare pins, for whatever comes later |
| J3 | 4-pin JST-XH, side-entry (S4B-XH-A), on the underside | 5 V, ground, CAN high, CAN low, by a four-core lead up the neck to the control board, which passes them on to the display |
| J4, J5, J6 | 4-pin JST-XH, side-entry (S4B-XH-A), on the underside | To the GX12 sockets SPN, Y and X. Pin 1 is 5 V, pin 2 ground, pins 3 and 4 the two signals, as on the prototype's sockets |

### Where it goes (decided; fitted in the housing's model, nothing built)

The base as it stands has no room for this board. Its inside is 24.4 mm
high. Twelve magnet bosses cover most of the floor, with their lock nuts to
about 15 mm and their screw ends to about 16.6 mm above the lathe's lid. The
swivel's brake ring fills the middle from 18 mm up, out to 37 mm from the
axis, and its stop lug sweeps out to 44 mm over all but the rear third. The
sockets, the rocker and the trigger board fill the rear. What is left is a
horseshoe about 25 mm wide and 13 mm high.

The owner chose a taller base over a curved board, and the extra height over
a deeper base:

- The base grows from 36 mm to 48 mm. Its footprint, the magnets, the swivel
  and the neck do not change.
- The board lies flat, its underside 22.4 mm and its top 24.0 mm above the
  lathe's lid: above the magnets' screws, the sockets' nuts, the rocker and
  the trigger board. It hangs from six posts under the base's top, on M3
  screws from below, so every lead stays with the shell when the bottom
  plate comes off.
- Above the board there is 6 mm under the brake ring, 11 mm under the stop
  lug's sweep and 18 mm elsewhere. The layout keeps every part 0.8 mm under
  those figures.
- The C6 board is soldered to the base board by its own pins, with no
  sockets: on sockets it is too tall to pass under the stop lug and too wide
  to sit outside its sweep. The converter, the one-way board and both chips
  keep their sockets.
- Every lead connector is a side-entry type on the underside, so each plug
  can be reached and pulled with the bottom plate off, and the board itself
  stands between the leads and the swivel's moving parts. A first layout put
  five of them upright on top along the rear edge; the housing's model
  showed that none of those plugs could be reached once the board was
  screwed in, so they were moved.
- The board goes in before the sockets, the rocker and the trigger board,
  because it cannot pass them. Taking the board out again means taking those
  out first. Unplugging a lead does not.

### Its layout (approved by the owner, ordered)

`layout_base.py` in the boards folder writes the layout from the same list as
the schematic, as the control board's script does.

- Outline: the base's own D shape set in from the wall, 138 mm wide and
  about 107 mm front to back, with a 43 mm hole in the middle for the brake's
  screws and the chimney, and the rear corners cut back for the pillars.
- Post holes, in millimeters from the swivel axis, x to the right and y to
  the rear, seen from above: (47, -37.3), (-47, -37.3), (60, -27), (-60, -27),
  (18.5, 38.5), (-19.5, 38.5). The two rear ones are not mirror images: the
  right one is 1 mm nearer the middle, to stand 1.4 mm clear of the input
  chip's socket.
- The C6 board runs down the right side with its USB end to the rear. The
  converter and the one-way board plug in down the left side, with the fuse
  in front of them. The two chips, the sensor inputs' parts and the lead
  connectors are along the rear.
- The three sensor connectors are in a row under the front of the board,
  their mouths toward the center: J4 (SPN), J5 (Y), J6 (X) from left to
  right seen from above, the same order as their sockets. J1 (9 V in) and J2
  (rocker) are under the left side with their mouths toward the rear. J3
  (display) is under the rear with its mouth toward the chimney.
- No part on top comes through under a connector, which lies against the
  underside, and no connector lies over the end of a magnet's screw.
- Each connector is named in print on the underside.
- Tracks are 0.3 mm with 0.22 mm between them, and 1.0 mm for power. Ground
  is filled copper on both sides.

What was checked: the script's own check of every part's height against the
room above it and of every pad's distance from the edge, and KiCad's
design-rule check, which finds no unconnected pads, no shorts and no
clearance or keep-out faults. It lists 54 notes about library links and 24
about printed labels. The schematic, now revision C for the connector
types, was compared with KiCad's own netlist again: 52 parts, 42 nets, no
differences.

In the housing's 3D model (second version's housing, base 48 mm): the board
and its parts are drawn as blocks of each footprint and of the height the
layout allows, with a 12 mm block beyond each connector's mouth for its plug
and wires. Nothing overlaps as drawn. A look at 13 positions each of the
swivel and the tilt found no clash; that is not an exact sweep. The tightest
places, which are allowances and not hard parts where a plug's room is
named:

| Between | Gap |
|---|---|
| Display lead's plug room and the chimney | 1.2 mm |
| Rocker lead's plug room and a magnet's lock nut | 1.2 mm |
| 9 V lead's plug room and the trigger board's front edge | 1.4 mm |
| Capacitor C6's top and the brake ring's edge | 1.4 mm |
| Display lead's plug room and a brake screw's head | 1.6 mm |
| Board and rocker | 2.6 mm |
| Board and sockets | 3.0 mm |

The 9 V connector's mouth is 13.6 mm from the trigger board, so its plug
comes out with little to spare. It is the one to move if the board is laid
out again.

A socket's lead cannot have its plug fitted before the socket is in the
shell: a 4-way plug does not pass a GX12 socket's hole or nut. Its contacts
are crimped first and pushed into the plug afterward.

The converter sits parts up, with its 5-pin header soldered on its labeled
side. Held that way with the pins nearest, EN is the right-hand pin: the
owner read it off the module, and the maker's pictures of both faces agree.
The socket's pins are laid out to match, EN toward the middle of the board
and OUT+ toward its left edge, and both ends are named in print. An earlier
layout had this order reversed.

What was not checked: the height of the fuse holder with a fuse in it,
taken as 16 mm; and the depth of a side-entry connector below the board,
taken as 7 mm.

### ESP32-C6 pins (proposed)

Chosen to stay off the chip's strapping pins (GPIO4, 5, 8, 9, 15), its USB
pins (GPIO12, 13) and its console pins (GPIO16, 17).

| Use | Pin | Where on the board's headers |
|---|---|---|
| SPN socket, signal on pin 3 (the pickup's pulse) | GPIO10 | J1 pin 10 |
| SPN socket, signal on pin 4 (presence, or a second signal) | GPIO11 | J1 pin 11 |
| Y socket, pins 3 and 4 | GPIO18, GPIO19 | J3 pins 10, 9 |
| X socket, pins 3 and 4 | GPIO20, GPIO21 | J3 pins 8, 7 |
| CAN transmit, CAN receive | GPIO22, GPIO23 | J3 pins 6, 5 |
| Status light | GPIO8, the board's own LED | not wired |
| Spare, brought to J9 | GPIO0, 1, 2, 3, 6, 7 | J1 pins 7, 8, 12, 13, 5, 6 |
| 3.3 V out, 5 V in, ground | | J1 pins 1, 14, 15; J3 pins 1, 12, 15 |

The header numbering is Espressif's for the ESP32-C6-DevKitC-1: J1 is 3V3,
RST, 4, 5, 6, 7, 0, 1, 8, 10, 11, 2, 3, 5V, G, NC; J3 is G, TX, RX, 15, 23,
22, 21, 20, 19, 18, 9, G, 13, 12, G, NC.

Waveshare's drawings of the board: 55 x 25.4 mm, 16 pins a side at 2.54 mm,
and mounting holes 1.77 mm in from the edges and 21.80 mm apart. Pin 1 of
each row is at the antenna end. Pin 16, which is not connected, is nearest
the USB socket and 12.00 mm from that end of the board.

Status: **Proposed, and drawn in the schematic.** Not wired, not tested.

### The over-voltage setting

The display's 5 V input has no protection of its own, and a step-down
converter that fails can pass its whole input through. U2 guards against
that. Adafruit's board already has three resistors on it (1 M, 580 k and
87 k, read from its board file) that set its cut-off to about 23 V. R1 and R2
on the base board, 412 k together, pull that down:

- Cut-off as the input rises: about 5.7 V (5.63 to 5.82 V across the chip's
  own tolerance, a little wider with the resistors').
- Back on as the input falls: about 5.2 V.
- The chip is listed to act in about 1.2 millionths of a second.

These are calculated from TI's datasheet and Adafruit's board file. The
cut-off is to be measured on the bench, with no display connected, before
the board is trusted with one.

### Power from two places

With U2 and D2 fitted, a computer's USB may be plugged into the display or
the C6 board while the base is powered. Waveshare's schematic shows each of
the display's USB ports passing through its own one-way switch before the
display's 5 V, so the base cannot push current into the computer either.
This is read from the schematics, not tested. The prototype has neither
part, and its rule stands: unplug its lead first.

## The control board

Takes the place of the printed switch plate in the head: same outline, same
four mounting holes, so the bezel does not change for it. It is also where the
head's leads meet. The display's own leads have its 2 mm plug on one end and
loose female jumper sockets on the other, so they plug onto plain 2.54 mm pin
headers here, and nothing is spliced.

| Ref | Part | Notes |
|---|---|---|
| SW1 to 4 | 6 x 6 x 5 mm tactile switches | MODE, MATL, SET, MUTE, at the same centers as now |
| Knob | The CYT1100 encoder is not soldered to the board. It mounts through a hole in the board with its own nut, as it does through the printed plate now, and a short four-wire lead soldered at its pins plugs into J4 | Its pins point away from its shaft, so soldered to the board it would stand the knob about 9 mm further out. Owner's caliper readings of the body: about 12.0 x 12.4 mm, and 14.8 mm over its mounting lugs |
| J4 | 4-pin JST-XH, side-entry (S4B-XH-A) | The knob's lead: A, B, push, common |
| J1 | 8-pin 2.54 mm pin header, right-angle | For the display's 12-wire lead, eight wires used. The loose sockets go on in a marked order, or into one 8-way housing so it is a single plug. Pin order: GND, MODE (IO28), MATL (IO29), SET (IO30), MUTE (IO31), knob A (IO2), knob B (IO3), knob push (IO4) |
| J2 | 4-pin JST-XH, side-entry (S4B-XH-A) | The four-core lead from the base board |
| J3 | 4-pin 2.54 mm pin header, right-angle | For the display's 4-wire lead to its CAN socket: 5 V, ground, CAN high, CAN low, passed straight through from J2 |
| C1 to C7 | Pads for a capacitor from each line to ground, not fitted | For later, if a key or the knob ever bounces. The display's own pull-ups hold the lines high, as on the prototype |
| JP, R | 2-pin jumper with a 120 ohm resistor across CAN high and CAN low | CAN termination at the display end. The display has its own header for this (H5, on its back between the UART and CAN sockets, the one marked CAN under "NC 120R"), but the owner found no jumper cap on it and Waveshare's schematic does not show how it is wired, so the termination is put here and H5 is left empty |

The connectors on the back of this board are side-entry and right-angle
types. In the second housing's model the back shell's inner wall is about
15 mm behind the board, which an upright header with its plug and wires
does not clear. The six support posts, the switch legs, the knob's body and
the four screw heads all share that face.

### Its layout (approved by the owner, ordered)

Positions are from the middle of the control strip, x to the right and z up,
seen from the front. The keys are on the front; everything else is on the
back.

| Part | Where | Plug goes on from |
|---|---|---|
| J1, display lead | Row of eight pads at z = +7, x = 21 to 38.78. Pin 1 (GND) is at x = 38.78 | Above. The sockets end about 1 mm inside the board's top edge |
| J3, display CAN lead | Row of four pads at z = +7, x = -30 to -22.38. Pin 1 (5 V) is at x = -22.38 | Above |
| J2, lead from the base | Column of four pads at x = -20, z = -8 to -15.5. Pin 1 (5 V) is the lowest | The left, seen from the front |
| J4, knob's lead | Column of four pads at x = +20, z = -8 to -15.5. Pin 1 (A) is the highest | The right, toward the knob |
| R1, JP1 | z = +7 to +9.5, x = -6 to +8 | |
| C1 to C4 | Above each key at z = +9.5 | |
| C5 to C7 | Left of J4, x = 8 to 13 | |

Also on the board: the knob's 7.4 mm hole and its tab slot, four 3.4 mm screw
holes, and four 2.1 mm holes at (+/-50, +/-23.5) for pegs on the printed ring.
No copper is left under the knob's body, its nut or the screw heads. Ground
is a filled area on both sides.

What was checked: KiCad's design-rule check on the routed board reports no
clearance faults, no shorts and no unconnected pads (its other 31 notes are
about library links and printed labels). The board was routed again when
the logo was added, with ground now joined by tracks as well as by the
filled copper; the parts did not move. The connector and plug positions
were checked by calculation against the housing model's numbers for the
posts, switch legs, knob, screw heads, the sloped right wall and the depth.

In the housing's model it is drawn as blocks and sits 0.2 mm off the back
shell's posts as intended. Nothing has been built. The solder tails of the back's parts come through
the front, where the button pad's flange leaves about 2.3 mm: they are to
be trimmed flush.

Two things follow for the second housing. The board is 1.6 mm thick where the
printed plate is 2.5 mm, so its support posts grow by 0.9 mm. The plate's
raised rim, which holds the button pad's flange against the bezel, becomes a
thin printed ring that sits on the board. The button pad does not change.

The pins are the prototype's: MODE IO28, MATL IO29, SET IO30, MUTE IO31,
knob A IO2, knob B IO3, knob push IO4, and ground. The header's 3V3, IO5,
IO34 and IO36 are not connected.

## Files for the board maker

`tools/make_fab.py` in the boards folder writes each board's Gerber layers
and drill files and zips them for JLCPCB: Protel file names, no X2
extensions, printing kept off the pads, drill files in millimeters with
plated and unplated holes apart. Both boards are two layers, 1.6 mm thick.

| Board | Size | Plated holes | Unplated holes |
|---|---|---|---|
| Base board, revision C | 138.1 x 106.6 mm | 262 (168 pads, 94 vias) | 6 |
| Control board, revision A | 187.1 x 52.1 mm | 60 (54 pads, 6 vias) | 8 |

Printed on the boards: the owner's Dead Center logo (read from his SVG by
`tools/logo.py`), the board's name and its revision, which is its
schematic's. The base board carries them on both faces, the control board on
its back. Neither board carries a marker for JLCPCB's order number: the
owner orders with that number left off. Printed text is no finer than
0.15 mm. On the base board each resistor's name is
inside its own outline, and the six 100 pF capacitors share one label.

What was checked: the drill files hold exactly as many holes as the boards
have pads and vias, and pictures drawn back from the Gerber files were
looked over on both faces of both boards. Full-size paper prints are in the
boards folder for laying the real parts on before ordering.

What was not: no one else has reviewed the boards, no part has been tried
on a paper print, and JLCPCB's own check has not been run.

Every part on both boards is through-hole and soldered by hand with an
iron. There is nothing for solder paste, a stencil or a hotplate, and the
files hold no paste layers. The three modules arrive already assembled and
must not be reheated.

## Leads

| From | To | Wires |
|---|---|---|
| PD trigger board | Base board J1 | 2 |
| Base board J2 | Rocker switch | 2 |
| Base board J3 | Control board J2, up the neck | 4 |
| Control board J3 | Display's CAN socket, by the display's own 4-wire lead | 4 |
| Base board J4, J5, J6 | GX12 sockets | 4 each |
| Control board J1 | Display's upper header, by the display's own 12-wire lead | 8 used |
| Control board J4 | The knob | 4 |
| Speaker | Display's speaker socket | As now |

## Second firmware

The ESP32-C6 needs its own small firmware: time-stamp the pickup's pulses,
count the scales later, and send both to the display over CAN. The display
can then update it over the same two wires. The message format is proposed
in [CAN](CAN.md); none of it is written or tested.

### What the display's firmware work asks of it

Two findings from the prototype's display firmware, reported by the owner,
shape this side.

**Saving settings stops the display's chip for up to about 30 ms**, roughly
once in every 42 saves. So the display cannot be trusted to time pulses, and
it must not be hurt by missing CAN messages in that window. Proposed rules
for the message format, none of them written or tested yet:

- The C6 time-stamps every pulse with its own clock. The display never times
  anything on the link.
- Every message carries running totals, never "since the last message": the
  count of pulses so far, the C6's time of the latest pulse, and later each
  scale's position. Speed comes from any two messages, so a missed one costs
  nothing and leaves no error behind.
- Every message carries a counter, so the display knows when it missed one
  and can say so instead of showing a stale number.
- Messages go out at a steady rate even with the spindle stopped, so silence
  means a fault, not a stopped spindle.
- The display's CAN receive handler should be kept running through a save.
  Espressif's flash notes say a handler not marked to run from RAM is held
  off while flash is being written.
- The C6 keeps no settings and writes nothing to its flash while it is
  measuring. Its only writes are firmware updates, which are refused unless
  the spindle is positively stopped.

**A flash layout can only be changed over USB.** The display's bootloader had
about 3 % of its space left, so its room was raised from 24 KB to 56 KB; it
uses 23.2 KB (see [firmware/README](../firmware/README.md#build-and-flash)).
For the C6 this matters more: its USB socket
is inside the closed base, and its updates arrive over CAN. Its layout, with
room to spare for the bootloader and two firmware slots, has to be right at
its first flash, before the base is closed.

## Current

Measured on the prototype at the rocker switch, on the 9 V side: **0.364 A at
most**, with a full white screen at full brightness and the volume all the way
up. That is about 3.4 W in, or roughly 0.6 A at 5 V after the converter. Wi-Fi
was not transmitting; its bursts will add to it for short moments.

Allowing for Wi-Fi bursts, the ESP32-C6 board, the CAN transceiver and three
sensors, the 5 V rail should stay near or under 1.2 A. The converter (about
2 A continuous), a 2 A fuse and U2 (5.5 A) all have room to
spare. To be measured again on the second version's own bench.

## Still open

- How the plug-in boards are held against vibration: the DROK and LM73100
  boards each hang from one row of pins.
- U2's cut-off, measured.
- The control board's plugs and the knob's lead, checked by hand in the
  head once a board exists. In the model it sits 0.2 mm off the back shell's
  posts as intended, with 3.5 mm from its display lead's plug room to the
  touch panel.
- The fuse holder's height with a fuse in it.
- The CAN message format, proposed in [CAN](CAN.md), and its bit rate, both
  untried.
- The C6's flash layout.
