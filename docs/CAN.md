# Messages between the base and the display

Status: **Proposed.** Nothing here is written in code or tried on a bus. It
is for the second version, where an ESP32-C6 on the base board reads the
three sockets and the display shows the result (see [BOARDS](BOARDS.md)).
The prototype does not use it: it reads the pickup on the display's own pins.

It follows the rules in
[BOARDS](BOARDS.md#what-the-displays-firmware-work-asks-of-it): the C6 does
all the timing, every message carries running totals, every message carries
a counter, messages never stop while the base is alive, and the C6 keeps no
settings.

## The link

| | |
|---|---|
| Kind | Classic CAN, 11-bit identifiers, up to 8 data bytes |
| Bit rate | 500 kbit/s, to be confirmed on the bench |
| Ends | Two: the display and the C6. A 120 ohm jumper at each end |
| Byte order | Little-endian for every field wider than one byte |
| Times | Microseconds on the C6's own clock since it started, low 32 bits. They wrap about every 71.6 minutes |
| Unused bits and bytes | Sent as 0, ignored on receipt |

A lower identifier wins the bus, so measurements go ahead of housekeeping.

| Identifier | From | What | How often |
|---|---|---|---|
| 0x100 | C6 | SPN socket | On every pulse, and at least every 20 ms |
| 0x110 | C6 | Y socket | Reserved |
| 0x120 | C6 | X socket | Reserved |
| 0x180 | C6 | Status and clock | Every 100 ms |
| 0x181 | C6 | Identity | Every second |
| 0x200 | Display | Settings for the C6 | Every 500 ms, and at once on a change |
| 0x300 to 0x3FF | Both | Firmware update of the C6 | Reserved, not designed |

## 0x100: a pulse socket

| Byte | Field | Meaning |
|---|---|---|
| 0 | `seq` | Adds 1 with every message sent on this identifier, and wraps |
| 1 | `flags` | Bit 0: the presence wire is in use on this socket. Bit 1: a plug is present (only when bit 0 is set). Bit 2: the signal is active now, a magnet is in front of the pickup. Bit 3: at least one pulse has been counted since the C6 started |
| 2, 3 | `total` | Pulses counted since the C6 started, low 16 bits |
| 4 to 7 | `t_last` | The C6's time at the latest counted pulse. 0 until bit 3 is set |

A pulse is the moment the socket's signal pin goes from high to low: a
magnet arriving at an open-collector pickup. That is said at the socket. The
base board's buffer turns the signal over on its way to the C6's pin, which
is the C6 firmware's business and does not show here.

When messages go out:

- One on every pulse, so each pulse normally has its own message and its own
  time.
- Never more than one a millisecond. Pulses inside that millisecond are
  counted and ride in the next message's `total`. The display treats pulses
  under 1 ms apart as noise already, and no allowed machine profile has
  magnets passing closer than 1.5 ms.
- When nothing has happened for 20 ms, the last message is sent again with
  `seq` moved on and the flags brought up to date. A stopped spindle
  therefore sounds like 50 messages a second, and silence means a fault.

What the display does with them:

- `total` minus the last `total` it saw, taken as 16-bit arithmetic, is how
  many pulses happened in between. None: nothing to do. One: a pulse at
  `t_last`. More than one: that many pulses, the last of them at `t_last`,
  the others' times not known.
- A gap in `seq` means messages were missed. Nothing is lost by it but the
  detail inside the gap: the counts and the latest time are still right. The
  gaps are counted so a bad lead can be seen.
- After the link has been down, the first message only sets the starting
  point. Nothing is worked out across the break.

## 0x180: status and clock

| Byte | Field | Meaning |
|---|---|---|
| 0 to 3 | `now` | The C6's time as this message was handed to the bus |
| 4, 5 | `boot_id` | A number picked at random each time the C6 starts. Never 0 |
| 6 | `stamp` | The stamp of the settings the C6 is using. 0: it has none yet |
| 7 | `faults` | Bit 0: since the last status, a message could not be sent. Bit 1: since the last status, the C6's CAN controller dropped off the bus and came back. Bit 2: no settings message for 3 s |

The display needs the C6's idea of "now" for one thing only: to know how
long it has been since `t_last`, for the coast-down and for calling the
spindle stopped. It gets that by comparing `now` with its own clock when the
status arrives, and keeping the smallest difference of the last several, so
a message that arrived late does not count. A 30 ms stall on the display can
make this "now" wrong by that much for a moment. That is harmless for a
1.5 s stop rule, and it never touches the spacing between pulses, which is
made of C6 times only.

## 0x181: identity

| Byte | Field | Meaning |
|---|---|---|
| 0 | `protocol` | 1 for this page |
| 1, 2, 3 | `version` | The C6 firmware's version: major, minor, patch |
| 4 | `reset` | Why the C6 last started, as its chip reports it |
| 5 to 7 | | Reserved |

A display that does not know the `protocol` number shows no measurement from
the base and says the base's firmware does not match.

## 0x200: settings for the C6

The C6 keeps nothing, so the display tells it what is plugged in, and keeps
telling it.

| Byte | Field | Meaning |
|---|---|---|
| 0, 1 | `following` | The `boot_id` the display is following. 0: none yet |
| 2 | `spn` | What the SPN socket is: see below |
| 3 | `y` | What the Y socket is |
| 4 | `x` | What the X socket is |
| 5 | `stamp` | 1 to 255. Changes whenever bytes 2 to 4 change. Never 0 |
| 6, 7 | | Reserved |

| Value | The socket is |
|---|---|
| 0 | Off. The C6 sends nothing for it |
| 1 | A pulse pickup, with pin 4 as its presence wire |
| 2 | A pulse pickup, with pin 4 not used |
| 3 | A scale with signals A and B. Reserved |

## Starting, and starting again

The danger is a C6 that restarts without the display noticing: its counts
and its clock both go back to zero, and a count that wrapped looks the same
as one that started over.

1. The C6 starts. It picks a `boot_id` and sends status and identity only.
   It sends no measurements.
2. The display sees a `boot_id` it is not following. It throws away what it
   knew about every socket, and sends settings with `following` set to that
   `boot_id`.
3. The C6 sees settings that name its own `boot_id`. It takes them, puts
   their `stamp` in its status, and starts sending measurements.
4. If the display restarts instead, it sees the C6's status, sends settings
   naming the `boot_id` already in use, and the C6 carries on counting.

The display trusts a socket's messages only while the status it last heard
names the `boot_id` it is following and carries the `stamp` it last sent.

## When the link is not well

| The display has heard | It treats the base as |
|---|---|
| No 0x100 for 200 ms while the SPN socket is set as a pickup | Not answering |
| No 0x180 for 500 ms | Not answering |
| A `protocol` it does not know | Not matching |

In each case the speed is not known, and the screen must say so and say what
to check. It is not a stopped spindle and not a lost pickup signal: the
pickup may be fine and the lead up the neck at fault. The words and the
screen state for this do not exist yet.

200 ms is well clear of the display's own stall of about 30 ms while it
saves.

## A scale, later

Reserved, and only a sketch, because no scale has been chosen:

| Byte | Field | Meaning |
|---|---|---|
| 0 | `seq` | As for a pulse socket |
| 1 | `flags` | Bit 0: signal A now. Bit 1: signal B now. Bit 2: since the last message, both signals changed at once, so counts may have been missed |
| 2 to 5 | `position` | Counts since the C6 started, signed, 32 bits |
| 6, 7 | | Reserved |

A position counted from the C6's start is lost when the C6 restarts. The
display would have to say that the axis needs its zero set again, and never
carry an old position across a new `boot_id`.

## Updating the C6

Not designed. What is settled: its updates come over this link, in the
identifiers set aside above; the C6 writes to its flash for nothing else;
and an update is refused unless the spindle is positively stopped. Here that
means both ends agree: the link is well, the pickup is set up and present,
and no pulse has been counted for a length of time still to be chosen.

## What this asks of the code

- **One description, used at both ends.** Packing and unpacking these
  messages, and the display's side of the link (following a `boot_id`,
  widening 32-bit times to 64, the time-outs, the `seq` gaps), belong in
  `core/` as portable C with tests, with no clock and no hardware calls. The
  C6's firmware and the display's firmware then share the same source.
- **A new way into `dc_tach`.** It takes one pulse at a time today. It needs
  to be told "this many pulses, the last one at this time" for the case
  where messages were missed or pulses shared a message, without calling
  the gap missed pulses and without inventing times it was not given.
- **"Now" on the C6's clock.** `dc_tach_update` compares "now" with the
  latest pulse, so both must be C6 times. The display's own clock goes no
  nearer the tachometer than the estimate described under status.
- **A new state for the screens**: the base is not answering, or does not
  match. It needs words that say what to check.
- **The simulator can stand in for the C6.** A made-up base that sends these
  messages, drops some, stalls and restarts would exercise all of the above
  with no hardware.

## Still open

- The bit rate and sample point, tried on the real lead.
- How the C6 catches a pulse's time: by a hardware capture if the chip
  offers one on these pins, otherwise in the pin's interrupt.
- How many messages the display must be able to hold while it is stalled.
  At the 1 ms limit that is about 30.
- How long "positively stopped" is.
- The scale messages, once a scale is chosen.
- The update messages.
- What the C6's own light shows.

## What has been tested

Nothing. This page has not been written as code, and no two boards have
exchanged a message.
