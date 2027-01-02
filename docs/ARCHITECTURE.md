# Architecture

## Three layers

```
 machines/*.json  (one profile per machine)
        |  tools/machines.py build
        v
 pickup pulses, buttons, knob, touch, clock          flash storage
                  |                                        |
            +-----v----------------------------------------v-----+
            |  core/      dc_app: all behavior, no hardware      |
            |   dc_machine   the machine's profile, as a table   |
            |   dc_tach      speed and signal health             |
            |   dc_spindle   surface speed, target, range choice |
            |   dc_gearbox   feed and thread chart lookups       |
            |   dc_controls  what each control does, and where   |
            |   dc_panel     switch bounce, knob clicks          |
            |   dc_settings  what is remembered                  |
            +-----+----------------------------------------------+
                  | state to draw
            +-----v-----+
            |  ui/      |   LVGL screens: draw the state, turn touches into inputs
            +-----+-----+
                  |
       sim/ (desktop window)   or   firmware/ (the display board)
```

`core/` is plain C11 with no heap, no clock and no hardware calls. Time comes
in as microsecond timestamps. That is what lets every rule be tested on a desk:
the tests feed in pulse trains and button presses and check what comes out.

`ui/` never decides anything. Each frame it reads the app's state and draws it.
A touch is turned into the same input a button would send.

`sim/` and `firmware/` are thin: they supply a display, a clock, storage, and
the pulses and button presses. They also say which machine the unit is for.

## Machine profiles

Nothing about a particular machine is written into `core/` or `ui/`. A machine
is one file in `machines/`, laid out as `machines/machine.schema.json`
describes:

| In the profile | Used for |
|---|---|
| Name | Start-up screen, System screen |
| Words: machine, what to turn by hand, what the diameter belongs to | Setup instructions, pickup prompts, the diameter tile |
| Magnets on the standard collar | Where the pickup check starts |
| Speed ranges: name, span, and the mark beside each on the machine | Range advice, the target's limits, the Speed Range tile |
| What the manual calls the range control | "Stop the spindle, then turn the ... to ..." |
| Starting target speed | A new unit's target |
| Chart: lever names and positions, every thread and feed as printed, where it opens, cross feed, notes | The Feeds & Threads screen |

`tools/machines.py build` checks every profile and writes them out as one
constant table, `core/src/dc_machines_data.c`. That file is generated and
committed; it is never edited by hand, and a test fails if it does not match
the profiles. `dc_machine.h` gives the table's layout and the functions to
find a machine by id. `dc_app_init` is handed the machine, and everything else
reaches it through `app->machine`.

Why a built table and not a file read on the device: there is nothing to parse
at run time, so nothing can be malformed there, and the profile checks happen
once, on a desk, with messages a person can act on.

The split between data and screen is by ownership. **Names and numbers belong
to the machine** and come from its profile: range names, lever names, the
manual's notes. **Sentences belong to the screen**: "Target is 750 RPM. Use
the ... range." is written once in `ui/`, so every machine gets the same plain
wording with its own names dropped in.

Two things vary by machine beyond names:

- **A machine may have no chart.** Then there is no Feeds & Threads screen:
  MODE goes from the spindle screen straight to System and the "Feed chart"
  key is blank. That is a separate row in the controls table
  (`DC_CTX_SPINDLE_PLAIN`), so the prompts still match exactly what the
  controls do.
- **Range marks** are drawn from the profile: each is up to four rectangles on
  a 42 by 42 grid. A machine whose selector is marked with words has none, and
  the range name moves left to take the space.

What a profile cannot describe yet is listed in [MACHINES.md](MACHINES.md):
fixed speed steps, metric charts, mill table feeds.

## Dropout detection

The pickup gives one pulse per magnet, eight per turn. `dc_tach` keeps the
last 16 pulse spacings and reports one of six states:

| State | Meaning | Screen |
|---|---|---|
| LIVE | Pulses arriving, reading good | The speed |
| WEAK | Reading good, but three or more pulses were missed in ten seconds | The speed, plus "Pickup is missing pulses. Check its gap to the magnets." |
| STOPPED | No pulse for 1.5 s after a normal slow-down | 0 and STOPPED |
| LOST | Pulses vanished mid-run | Dashes and SIGNAL LOST |
| UNPLUGGED | The presence line says nothing is plugged in | Dashes and PICKUP UNPLUGGED |
| NOT SET UP | No pickup configured | Dashes and an offer to set one up |

How it tells them apart:

- **Speed** is taken from the sum of the last eight spacings, which is exactly
  one turn. Magnets glued a few percent off their ideal positions cancel out.
- **A missed pulse** shows as a gap close to two, three or four normal
  spacings. The gap is split evenly so the reading does not dip, then the next
  pulse decides: if the spacing is back to normal it was a miss and is counted;
  if not, the spindle really slowed and the true gap is put back.
- **Lost versus stopped.** A spindle cannot go from a steady speed to nothing
  within a few magnet spacings; the spacings would grow first. So steady pulses
  followed by silence, above 300 RPM, means the signal went, not the spindle.
  Below 300 RPM a quick stop is believable and is treated as one.
- **Noise.** A pulse under 1 ms after the last, or far sooner than the recent
  spacing allows, is rejected and counted.
- **Coast-down.** Once a pulse is overdue, the shown speed falls no faster or
  slower than the silence itself allows, then reads zero at 1.5 s.

LOST stays until pulses return (two are needed) or the operator dismisses it.
It never turns into STOPPED by itself, because the unit does not know that.

### The presence wire

A Hall pickup's output looks the same unplugged as it does parked between
magnets. To tell them apart with certainty, use the spare fourth pin of the
spindle socket: link it to ground inside the pickup's plug, and pull it up on
the board. Plugged in reads low; unplugged reads high. Without the link the
firmware reports the pin as unknown and everything still works, but an
unplugged pickup on a stopped lathe reads as STOPPED.

## Controls and prompts

`dc_controls.c` holds one table: for every situation (`dc_context_t`), the
label for each of the four buttons and for turning and pushing the knob. A
missing label means the control does nothing there. The footer draws from the
table and the input handler ignores any input the table has no label for, so a
prompt cannot say one thing while the button does another. Tests check that
every situation has a way forward or out, and that labels fit their cells.

The footer cells are placed from the housing's dimensions (key centers, key
width, knob center, and the lit area of the screen), so each label sits above
its control. If the housing changes, change the six numbers at the top of
`dc_controls.c`.

## Speed ranges

The ranges are the machine's own, from its profile. For the Clausing 1301 they
are from the Clausing 1300 series manual. The headstock has three ranges, chosen
with the speed range selector, and within each the speed is varied
hydraulically with the variable speed control:

| Range | Drive | Span | Mark on the selector |
|---|---|---|---|
| Low | Gear | 45 to 255 RPM | Two small squares |
| Intermediate | Gear | 180 to 1,000 RPM | A framed rectangle |
| High | Direct | 360 to 2,000 RPM | Two bars |

Two rules from the manual shape what the screen says. The range selector must
only be moved with the spindle stopped, so range advice is given when stopped,
and a running spindle in the wrong range is told to stop first. The variable
speed control must only be turned with the motor running, so "increase speed"
and "decrease speed" appear only while the spindle is turning.

The unit cannot sense which range is engaged. It can tell when the range is
wrong, though: if the spindle is turning more than 5 % outside the span of the
range the target needs, the machine must be in another one.

Both rules are applied to every machine as they stand. A profile cannot yet
say that its range control may be moved while running.

## Reset and calibration

There are two different things to undo, and they are kept apart.

**Full reset.** Switch the unit on while holding MODE and MUTE. After one
second a warning appears and counts down; after six seconds every setting is
back to its default and saved that way, and the platform is asked (through
`dc_wifi_take_request`) to forget the Wi-Fi network. Letting go at any point cancels. The
keys only count if they are already down when the unit powers up, so it cannot
be triggered while working. This is the one control function that is not in
the soft-key table, on purpose: it is meant to be hidden. The platform must
report held keys with `dc_app_keys_held` straight after start-up.

**Calibration.** Spindle speed is counted, not measured against a reference,
so it has no trim to adjust: it is as accurate as the board's clock. The one
thing to calibrate is how many magnets pass per turn. The pickup check sets
that (8 for the standard collar, 1 to 16 for anything else, such as a single
magnet on a drill press chuck for bench testing). The System screen can run
that check again or forget the pickup, and neither touches anything else.
Axis scales will each get the same: their own calibration and their own reset.

## Gearbox chart

The chart is part of the machine's profile; `dc_gearbox` looks things up in
it. The Clausing 1301's is from the plate on its quick-change gearbox: six
rows (B-C, B-D, B-E, A-C, A-D, A-E, the sliding gear lever and gear selector)
by nine positions of the thread-feed lever. Each of the 54 settings gives one
thread pitch (4 to 224 per inch) and one feed (.0374 down to .00067 in per
revolution), and the cross feed is half the longitudinal feed.

Values are stored as the plate prints them, so the screen and the lathe never
disagree. A test checks the copying: on this gearbox feed times threads per
inch is the same for every setting, and each row is double the pitch of the
one above, so a mistyped cell stands out. One cell is a known exception: the
plate prints .00136 at A-D-8 where the gearing gives about .00138, and the
plate's figure is kept.

The Feeds & Threads screen steps through the chart with the knob and shows the
lever positions for the setting on screen: three levers on the Clausing, and
however many the profile lists (one to three) on another machine. The same lookup will give the
levers for a feed chosen by the speeds and feeds library.

## Knob feel

`dc_knob` turns detents into steps. It has three gears, chosen from the average
spacing of the last three detents:

| Gear | Detents arriving | Target speed | Diameter |
|---|---|---|---|
| Fine | Slower than about 11 a second | 5 RPM | 0.005 in |
| Middle | About 11 to 28 a second | 10 RPM | 0.025 in |
| Coarse | Faster than about 28 a second | 25 RPM | 0.100 in |

Three rules keep it from running away. A burst always starts in the fine gear
and cannot shift up until three spacings have been timed, so a quick flick
stays fine. A pause of 150 ms or a change of direction drops back to fine at
once, so correcting an overshoot is always precise. And each step lands on the
next multiple of the gear's step, so values stay round and come back off a
limit on the same grid they went in on.

The three timing numbers are at the top of `core/include/dc/dc_knob.h`. They
were chosen without the real knob in hand; the owner tried them on the
prototype and they worked.

## Holding a key

`dc_hold` repeats a key that is held down, for anything a key steps one at a
time. The press is the first step. After half a second it repeats, first at
about 3 a second, each gap an eighth shorter than the last, up to 10 a second.
It stops when the key is let go or any other control is used. A late frame
gives one step, never a burst. Deleting a password with MUTE is its only use so
far. Any later one uses it too, so every held key feels the same. Values are
set with the knob.

## Settings

Stored as a 24-byte record: a marker, a format number, the machine's key, the
values, and a checksum. A record that fails any check is rejected whole and
the defaults are used, which sends the unit back through setup. That includes
a record kept for a different machine, and a target speed outside this
machine's limits. Changes are written one second
after the last one, so a burst of them is one write and does not wear the
flash. On the board the record is one entry in ESP-IDF's key-value storage
(NVS), which spreads the writes over its 52 KB. If that storage cannot be
opened, the unit runs with the defaults and remembers nothing.

Wi-Fi credentials are not part of this record. See the next section.

## Wi-Fi

`core/src/dc_wifi.c` holds the list, the keyboard, what has been typed and how
joining went. It touches no radio. It leaves one request at a time (search,
join, cancel, forget), and the platform takes it, carries it out and answers.
No answer within 20 seconds for a search, or 45 for joining, counts as a
failure, so a dead radio can never leave a screen waiting.

- **Keys.** Three sets of 40: small letters, capitals, symbols. The digits are
  in all three. MODE is Back here as everywhere, and MUTE deletes,
  on and on while it is held.
- **Names are untrusted.** Anyone nearby can name a network anything. Names are
  shown as data, with whatever is not plain text replaced. Hidden networks are
  left out, and a name heard from several radios is listed once.
- **What can be joined.** WPA2 and WPA3 with a password, and open networks.
  Older kinds, and those that need a user name, are listed as "Can't be used".
  A network chosen as protected is never joined if an open one takes its name.
- **A wrong password keeps what was typed**, so one letter can be fixed. It is
  cleared once the network is joined or the operator backs out.
- **No answer may be the password too.** A router may go quiet instead of
  refusing; the one it was tried on does either. So on a network with a password, no answer says to check the
  password first, and leads back to the keys. If any of the three tries was
  plainly refused, that is what is reported.

On the board, `firmware/main/wifi.c` does the radio work on a task of its own,
because one call can take seconds. It and LVGL's task only pass messages, and
each answer carries its request's number, so a late one is dropped. The radio
is a second chip, an ESP32-C6, and the saved network is in that chip's flash,
kept by its Wi-Fi driver. A new network is tried from memory and written there
only once it has given an address, so a failed try does not lose the old one.

Espressif's library for that chip restarts the whole unit when the chip stops
answering, and adds a debug command line on USB. Both are turned off.

## Noticing new sensors

Today, for the spindle pickup: if no pickup is set up and three pulses arrive
within five seconds (or the presence line reports a plug), the main screen
offers "SPINDLE PICKUP FOUND. Push the knob to set it up." and opens that one
setup step.

For axis scales later, the same idea per socket: an unconfigured socket that
shows valid quadrature movement raises "Something is connected to socket 2.
Set it up?" and opens a short walk-through (which axis, which direction is
positive, resolution, and for the cross slide whether it reads radius or
diameter). A four-wire scale leaves no spare pin for a presence wire, so
detection there is by movement.

## Speeds and feeds library

Recommended approach, not built yet:

- The library is a small file on the unit, with a starter set shipped in this
  repository and updated with the firmware. Entries the owner adds are kept
  separately so an update never overwrites them.
- It is editable on the unit with the knob.
- For easier typing, the unit serves its own page on the shop network: open
  `http://deadcenter.local` on a phone or computer, with no account and no
  cloud. It can be added to a phone's home screen.

A true installable PWA needs HTTPS, which a device on a private network cannot
offer without certificate warnings, and a page hosted elsewhere over HTTPS is
not allowed by browsers to talk to a plain-HTTP device. So the page served by
the unit is the practical route.

## Firmware plan

- ESP-IDF with LVGL 9 and the board's support package.
- The app is ticked and drawn on LVGL's own task, once a frame. That makes it
  the app task: nothing else touches the app's state.
- Two firmware slots of 4 MB each in flash (`firmware/partitions.csv`).
- Pickup pulses time-stamped by hardware capture, queued to the app task.
  On the planned second version the capture happens in an ESP32-C6 on the
  base board, which sends the time-stamps to the display over CAN; `core/`
  sees the same microsecond time-stamps either way. Planned, not built.
- The pins are read every millisecond, the knob through the pulse counter.
  `dc_panel` in `core/` turns that into presses and clicks, which are queued to
  the app task with the time they happened. A key must hold steady for 10 ms to
  count. Keys already down at power-on are held but are not presses.
- Updates from this repository's GitHub releases over HTTPS with certificate
  checking, into the spare firmware slot, with a signature check and automatic
  roll-back if the new version does not start. Installing is refused unless the
  spindle is positively stopped.

See [SECURITY](../SECURITY.md) for the rules the firmware will follow.
