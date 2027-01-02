# Requirements

Who it is for: a machinist who is technical and capable but not a computer
person. The interface must never be dumbed down, and must never leave him
wondering what to press.

Status: **Done** means it is built and tested in the simulator. Nothing is
proven on the lathe yet.

## 1. Guided setup

| Requirement | Status |
|---|---|
| On first power-up, a walk-through covers the controls, Wi-Fi and the spindle pickup | Done |
| Each step is one plain instruction, with a way back and a way to skip | Done |
| Skipping the pickup is allowed (bench use); the unit offers setup when a pickup later starts pulsing | Done |
| Setup can be run again from the System screen | Done |
| Wi-Fi is set up on the device: a list of networks and an on-screen keyboard, by knob or touch | Done. On the prototype, searching, an absent network, canceling, a wrong password (when the router gives no clear refusal, the screen says to check the password and the router), joining a real network, and joining it again after a power cut were tested |
| The Wi-Fi network can be changed or forgotten from the System screen | Done. Forgetting a saved network was tested on the prototype |
| Wi-Fi from a phone | Planned, for later |
| A new axis scale is noticed when plugged in, and walks through its own setup | Planned with the axes. Design in [ARCHITECTURE](ARCHITECTURE.md#noticing-new-sensors) |

## 2. Dropout detection

| Requirement | Status |
|---|---|
| A single missed pulse does not make the reading dip | Done |
| Repeated missed pulses raise a visible weak-signal warning that says what to check | Done |
| A signal that vanishes while running shows as lost, with dashes, never as zero or "stopped" | Done |
| A real stop, a coast-down and a hard brake are not mistaken for faults | Done |
| An unplugged pickup is reported as unplugged | Done in logic; needs the presence wire described in ARCHITECTURE |
| Electrical noise pulses are rejected and counted | Done |

## 3. Prompts match the physical buttons

| Requirement | Status |
|---|---|
| The bottom row names what each of the four buttons and the knob do right now | Done |
| Labels sit directly above their controls, placed from the housing's dimensions | Done; to be confirmed on the assembled unit |
| A control with no function shows a dash, and pressing it does nothing | Done; enforced by one shared table and a test |
| Touch does the same things: tapping a label acts as that control, and tapping any option the knob can select selects it | Done |
| The knob's cell shows what turning does and what pushing does, separately | Done |

## 4. Remembers where it was

| Requirement | Status |
|---|---|
| Powers up on the MODE screen it was last on | Done |
| Remembers target speed, work diameter and mute | Done |
| Damaged or out-of-range saved settings are rejected, never half-used | Done |
| Flash is written after a short settle, not on every knob click | Done |

## 5. Fluid, quiet animation

| Requirement | Status |
|---|---|
| Screens cross-fade in about 150 ms | Done |
| State colors ease in about 190 ms; faults appear instantly | Done |
| The target marker glides; footer prompts fade when they change | Done |
| Live digits are never animated, and never shift sideways | Done |
| The full "Finding Center" start-up animation from the design reference | Simplified to a fade for now |

## 6. Speeds and feeds library

| Requirement | Status |
|---|---|
| A library of materials, tools and operations with speeds and feeds | Planned |
| Editable on the unit with the knob | Planned |
| Easier entry from a phone or computer | Planned. Recommended approach in [ARCHITECTURE](ARCHITECTURE.md#speeds-and-feeds-library) |
| Shipped numbers are checked against the lathe and a cutting reference before use | Open |

## 7. Clear instructions, always

| Requirement | Status |
|---|---|
| Every message says what is wrong and what to do, in shop words | Done for the screens so far |
| No message depends on color alone | Done: each state has its own words and symbol |
| There is always a visible way forward or out | Done; enforced by a test |
| Turning the knob by accident on the main screen changes nothing | Done |

## 8. The knob never runs away

| Requirement | Status |
|---|---|
| A slow turn moves in the finest step: 5 RPM, or 0.005 in of diameter | Done |
| Turning faster moves in bigger steps (10 then 25 RPM; 0.025 then 0.100 in), so a far-off value is quick to reach | Done |
| A burst always starts fine and needs several detents at speed before it shifts up | Done |
| Any pause, or reversing to correct an overshoot, drops straight back to the fine step | Done |
| Values stay on round numbers and stop dead at the machine's limits (45 and 2,000 RPM) | Done |
| The timing is tuned on the real knob | Open: set by feel in the simulator so far |

## 10. Reset and calibration

| Requirement | Status |
|---|---|
| A full reset erases every setting, so the next power-up starts with first-time setup | Done. Erasing a saved Wi-Fi network with it has not been tried on the prototype |
| The full reset is hidden: switch on while holding MODE and MUTE, and keep holding for 6 seconds. It is not on any screen | Done |
| The reset cannot happen by accident: the keys must already be down at power-on, a warning counts down, and letting go cancels | Done |
| The spindle pickup's calibration is its magnets per turn: 8 for the standard collar, 1 to 16 settable for other rigs | Done |
| The pickup can be checked again, or forgotten, from the System screen without touching any other setting | Done |
| Backing out of a re-check leaves the old calibration in place | Done |
| Each axis scale gets its own calibration and its own reset on the System screen | Planned with the axes |

## 9. Says which gearing to use

| Requirement | Status |
|---|---|
| Names the speed range the target needs, in the manual's words (LOW, INTERMEDIATE, HIGH), with the symbol that is on the lathe's range selector | Done |
| Uses the manual's spans: Low 45 to 255, Intermediate 180 to 1,000, High 360 to 2,000 RPM | Done |
| Where two ranges reach the target, picks the lower one for torque, until the target is within 10 % of its top | Done |
| When stopped, says which range to use, since that is the only time it may be changed | Done |
| When the spindle is turning at a speed the needed range cannot give, says to stop and change range instead of "increase speed" | Done |
| Feed and threading: shows the positions for the sliding gear lever (A, B), gear selector (C, D, E) and thread-feed lever (1 to 9) for any of the gearbox's 54 feeds or threads, copied from the chart plate on the lathe | Done |
| The chart reads exactly as the lathe's own plate does, including the note that cross feed is half | Done; the two worn cells were confirmed at the lathe |
| Picks the feed for a material and operation by itself, and shows the levers for it | Planned, with the speeds and feeds library |


## 11. Other machines

| Requirement | Status |
|---|---|
| Nothing about the Clausing is written into the logic or the screens: its name, ranges, selector marks, lever names, chart and the manual's notes are one profile file | Done; every screen is unchanged, checked picture for picture |
| A machine is added by adding one file, with no code changes | Done for machines the layout can describe |
| The layout is written down as a schema, and one tool checks a profile and says what is wrong and where | Done |
| A profile must say where its numbers came from, and whether they were checked at the machine | Done |
| A machine with no feed chart has no chart screen and no key that leads to one | Done |
| Settings kept for one machine are never applied to another | Done |
| The simulator can run as any machine and save every screen for it | Done |
| Someone with no code skills can send a machine's details in | Done: an issue form |
| Machines with fixed speed steps | Planned |
| Metric charts; mill table feeds; lever positions lettered past E | Planned |
| Choosing the machine during first-time setup | Planned, once there is a second real machine |
