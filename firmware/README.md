# Firmware

The ESP-IDF project for the Waveshare ESP32-P4-WIFI6-Touch-LCD-7B goes here.
Steps 1 to 7 of the order of work below are done: our own screens, keys, knob,
touch and saved settings, built on every push. The rest of this page is the plan for bringing the board up;
see also [the roadmap](../docs/ROADMAP.md), [the firmware
plan](../docs/ARCHITECTURE.md#firmware-plan) and [the hardware
notes](../docs/HARDWARE.md).

It will be a thin layer: it supplies the display, touch, clock, flash storage,
button and knob inputs and pickup pulses to the same `core/` and `ui/` code the
simulator runs.

## Build and flash

Needs ESP-IDF 5.5.5 with the `esp32p4` tools installed, and its `export.sh`
loaded into the shell. Read "Before the first flash" below before the USB cable
goes in.

```sh
cd firmware
idf.py build
idf.py -p /dev/cu.usbmodemXXXX flash monitor    # Ctrl-] leaves the monitor
```

`sdkconfig.defaults` holds every setting of ours. `sdkconfig` is generated from
it and is not committed; after changing the defaults, delete `sdkconfig` and
build again. The first build downloads the board package and its libraries into
`managed_components/`, which is not committed; `dependencies.lock` is, since it
pins them. The version comes from the `VERSION` file at the top of the
repository.

The build is for the Clausing. For another machine in `machines/`, use
`idf.py -DDC_MACHINE=example-mill build`. The choice is remembered until it is
given again or `build/` is deleted.

`components/` holds no code, only the build files that take in `core/` and
`ui/`. `partitions.csv` divides the flash: two 4 MB slots for the firmware, so
that an update can go into the spare one, and 52 KB for settings. An update
cannot change that division, so it must be right before the unit is given away.

An update cannot change the bootloader either, which has 56 KB. Measured with
ESP-IDF 5.5.5: 23.2 KB as it is, 23.3 KB able to roll back a bad update, and
40 KB with the chip's own signed start-up check (secure boot) as well. Only the
first is in use. Rolling back is the bootloader's job, so it must be turned on,
and flashed over USB, before the unit is given away.

## The prototype as it stands

The display board, the power chain in the base, the control strip (four keys
and the knob) and the speaker are wired and fitted in the housing. The board
runs our own screens, with its keys and knob, in place of the demo it shipped
with. The spindle pickup and the sensor sockets are not
wired yet.

## What is known, and where it came from

| Fact | Source |
|---|---|
| The chip is an ESP32-P4, revision v3.2; the Wi-Fi chip is an ESP32-C6 | Reported by the shipped demo on this board; the chip and its revision confirmed by `esptool` |
| The board is marked Rev1.1; the demo reports board version 1.0.0 | Silkscreen, and the demo |
| 32 MB of flash, 40 MHz crystal | Read from this board by `esptool` |
| The build setting for this chip in ESP-IDF 5.5.5: `CONFIG_ESP32P4_SELECTS_REV_LESS_V3` off and `CONFIG_ESP32P4_REV_MIN_301` on, which accepts v3.1 to v3.99 | ESP-IDF's own settings file; the board boots with it and its boot log reports v3.2 |
| Board package release: 3.0.0, pinned. Its pins, and its display and touch start-up code, are unchanged in the newest release, 3.0.2, but 3.0.1 and later insist on LVGL 9.5. The package's table still pairs hardware V1.0 with package version 1; version 3.0.0 starts the panel, backlight and touch chip on this board all the same | The source of releases 1.0.4, 2.0.0, 3.0.0 and 3.0.2, compared; the boot log |
| LVGL 9.4.0 in the firmware, the same as the simulator | Pinned in `firmware/main/idf_component.yml`; the boot log reports it |
| 32 MB of external memory, running at 200 MHz | The boot log |
| Keys and knob pins | `docs/HARDWARE.md`: wired, and tested on the prototype |
| Waveshare publishes a board support package, `waveshare/esp32_p4_wifi6_touch_lcd_7b`, on Espressif's component registry | The registry. Its notes name an EK79007 panel driver, a GT911 touch driver, Espressif's LVGL adapter and an audio codec driver, and ask for ESP-IDF 5.5.5 or newer |

Not yet known, and to be found out on the board, not guessed:

- Whether the board may be powered from the base and from a computer's USB at
  once. It must not be for now: see the warning below.

## Before the first flash

**Unplug the base's power lead from the display's CAN socket before the USB
cable goes in.** Switching the base off is not enough. USB power would reach
the 5 V converter's output back through that lead, and this converter can then
raise its own input past its rating. `docs/HARDWARE.md` has the detail.

1. Connect the computer to the port marked `USB TO UART`, with the board's own
   ON/OFF slide switch on. With it off, the computer sees no serial port.
2. Save what the board shipped with, so the demo can be put back:
   read the whole flash to a file with `esptool` and keep it out of this
   repository. It is a vendor's binary and must never be committed.
3. Note the chip revision that `esptool` or the boot log reports.

## Order of work for 0.2

Each step ends with something seen on the board. Say plainly in each commit
what was and was not seen working.

1. **An empty project that boots.** Target `esp32p4`, built for this chip
   revision. It prints the chip revision and the reset reason. **Done.** Seen
   in the boot log: chip v3.2, two cores, 32 MB of flash, reset reason
   power-on. Only a reset from the computer over the serial port was tried, and
   the chip reports that as power-on too; no other reset reason has been seen.
2. **The screen.** The board support package brings up the panel, the
   backlight and LVGL. A plain test screen shows. **Done.** The owner
   checked the picture on the prototype: the border is whole on all four
   edges, every corner is the right way up and in its place, the colors are
   right, and the count runs without flicker or tearing. Touch starts but has
   not been tried.
3. **Our screens.** `core/` and `ui/` build as components, unchanged. The
   spindle screen shows, with dashes for the speed, since there is no pulse
   signal: never zero, and never "stopped". **Done.** The owner went through
   setup on the prototype and saw the spindle screen with dashes and NO PICKUP,
   and the footer labels above their keys. It runs at about 60 frames a second.
4. **Keys and knob.** Read on the pins in `docs/HARDWARE.md`, with the chip's
   pull-ups, and debounced. They send the same inputs as the simulator's keys.
   MODE and MUTE are read at power-on, before the logo, for the full reset.
   **Done.** Tested on the prototype, from the log: each key gave one press under its own
   name, ten slow clicks each way counted as ten, and push worked. The
   owner found the knob's slow and fast steps right, and saw the full reset's
   countdown with MODE and MUTE held at power-on. What it erases is covered
   by step 6.
5. **Touch.** Touches reach `ui/` as they do in the simulator. The first try
   put every touch in the opposite corner. The flip that caused it is turned
   off. **Done.** Confirmed on the prototype by the owner.
6. **Settings in flash**, through the same checked record the simulator
   stores. A full reset clears them. **Done.** Tested on the prototype by a
   temporary self-test, from the log: settings came back after a software
   restart; a record with one wrong bit and one that was too long were both
   refused and the defaults used; a full reset, with the held keys simulated,
   left the defaults saved. The owner then confirmed by hand that settings
   survive a power cut and that the full reset erases them. What the
   demo had left in the settings area (its partition table) was erased first. Before that step the backlight could stay off if the screen was busy
   from the start; it is now lit by LVGL's own task, and was seen in the log to
   light with the screen redrawn nonstop.
7. **Built by GitHub Actions** on every push. **Done.** It builds in
   Espressif's own ESP-IDF 5.5.5 image, pinned by checksum, from a clean
   checkout. It fails if the libraries differ from `dependencies.lock` or the
   firmware outgrows its slot. This shows that it builds, not that it runs:
   nothing is tried on a board, and the result is not kept or released.
8. **The pickup input**, once the sensor sockets are wired and their pins are
   chosen with the owner. Do not pick a pin for it here. Keep the code that
   supplies pulses to `core/` behind one small interface: on the prototype the
   pulses come from a pin on this board, and on the planned second version
   they arrive over CAN from a second chip in the base (see "The second
   version" in `docs/HARDWARE.md`).

Updates and sound come after 0.2; see the roadmap.

## Wi-Fi

`main/wifi.c` runs the radio, which is the board's ESP32-C6. See "Wi-Fi" in
`docs/ARCHITECTURE.md` for how, and `docs/HARDWARE.md` for its wiring.

Tested on the prototype by a temporary self-test, from the log:

- The radio is up about 3 seconds after the screens, which do not wait for it.
- Four searches took 2.5 seconds each.
- Joining a made-up network ended as "not found" after three tries, in 7
  seconds. Canceling part way, then searching again, worked.
- Frames were never more than 20 ms apart through all of it.
- With the Wi-Fi chip held in reset during a search, the unit kept running and
  the search ended as failed after 20 seconds. Whether Wi-Fi comes
  back without a restart was not tested.
- The made-up name and password were nowhere in the log.

Tested on the prototype by hand, with one real network: the right password
connected, the unit joined again by itself after a power cut, and the saved
network could be forgotten. A wrong password did not connect. The same router
does not always say that the password is wrong. Once, the three tries ended with
reasons 39 (timeout), 205 (connection failed) and 2 (authentication expired), 22
seconds in all. A weak signal may end the same way, so the screen then says to
check the password first, and the router second. Another time the password was
plainly refused, and the screen said it was incorrect.

A full reset with a network saved erased it.

**Not tested yet:** a second kind of router.

## Rules that apply here

- **Only LVGL's own task draws.** Other tasks may change the screen's objects
  while holding the display lock, but must not force a redraw. Drawing from
  the main task overran its stack and crashed the board.
- **Only LVGL's own task touches the app.** The app is ticked there and touches
  arrive there. Keys, the knob and pulses must be handed to it through a queue.
- **A save can hold everything up for about 30 ms.** Most take 5 to 12 ms, but
  about one in 42 has to erase a block of flash first, and nothing that runs
  from flash, the 1 ms key timer included, runs meanwhile. Measured on the
  prototype. Settings are only written a second after the last change, so it
  does no harm to the keys. The pickup input (step 8) must not lose pulses or
  their times to it.
- **Never log a network's name or password**, and keep the library's own line
  that does so turned off (`wifi_start` in `main/wifi.c`).
- All behavior stays in `core/`. This folder decides nothing.
- Never guess a pin. If `docs/HARDWARE.md` says Open or Proposed, ask the owner.
- When something about the board is learned here, write it into
  `docs/HARDWARE.md` in the same commit.
- Follow `SECURITY.md` as the firmware is written.
- Dead Center displays information only. It does not control the lathe.
