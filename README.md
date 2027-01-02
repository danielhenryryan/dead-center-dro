# Dead Center

A spindle tachometer and surface-speed readout for a Clausing 1301 lathe, built
to grow into a full digital readout (DRO). Everything about the machine is kept
in a [machine profile](docs/MACHINES.md), so other machines can be added
without touching the code. It runs on a Waveshare
ESP32-P4-WIFI6-Touch-LCD-7B (7 inch, 1024 x 600) and is worked with four
buttons and a knob, so it can be used with oily hands. The touchscreen works
too, but is never needed.

![Spindle speed screen](docs/screens/spindle-below-target.png)

**Status: version 0.1, early.** The logic and the first screens run in a
desktop simulator and are tested there. The firmware that puts them on the
display board is the next step. Nothing here has run on the lathe yet. The
three speed ranges are from the Clausing manual; there is no cutting data yet.

## What works today

- **Spindle speed** from a Hall pickup and an 8-magnet collar, steady across
  45 to 2,000 RPM even if the magnets are not evenly spaced.
- **Dropout detection.** Missed pulses are bridged and counted; repeated misses
  raise a weak-signal warning; a signal that vanishes mid-run shows as lost,
  never as "stopped". See [how it decides](docs/ARCHITECTURE.md#dropout-detection).
- **Prompts that match the controls.** The bottom row of the screen names what
  each button and the knob do right now, placed from the housing's real
  dimensions so every label sits above its control.
- **First-time setup** that walks through the controls, Wi-Fi and the spindle
  pickup, and notices a pickup plugged in later.
- **Says which gearing to use.** It names the speed range the target needs
  (Low, Intermediate or High, with the mark from the lathe's own selector), and
  if the spindle is turning in the wrong range it says to stop and change it.
- **Feed and thread chart.** Turn the knob through the gearbox's 54 feeds and
  threads and it shows where to put the three levers, as on the lathe's plate.
- **A knob that can't run away.** A slow turn moves 5 RPM at a time; turning
  faster shifts gently into bigger steps, and any pause or reversal drops back
  to fine.
- **Remembers** the screen it was on, the target speed, the work diameter and
  mute, and comes back to them at power-up.
- **Machine profiles.** The Clausing's ranges, selector marks, lever names and
  chart are one data file. Another machine is another file.

| Setup | Fault | Editing |
|---|---|---|
| ![Setup](docs/screens/setup-pickup.png) | ![Signal lost](docs/screens/spindle-signal-lost.png) | ![Edit target](docs/screens/edit-target.png) |

## Try it on a Mac

```sh
brew install cmake ninja sdl2
cmake -S . -B build -G Ninja
cmake --build build
./build/sim/dead-center-sim --fresh
```

The first build downloads LVGL (about 90 MB) and checks it against a pinned
checksum. In the window:

| Keys | What they do |
|---|---|
| `1` `2` `3` `4` | MODE, MATL, SET, MUTE |
| Left / Right, Enter | Turn the knob, push it |
| `g`, Up / Down, `s` | Run the machine a little under its target (570 RPM on the Clausing), faster or slower, stop |
| `m` | One magnet passes the pickup (turning the chuck by hand) |
| `f`, `x`, `u` | Missed pulses, cut the signal, unplug the pickup |
| `q` | Quit |

Its Wi-Fi networks are made up. The password `wrongpass` is refused and any other
of 8 characters or more works.

You can also click the bottom row of the screen, as you would touch it.

## Other machines

Each machine is one file in [`machines/`](machines), checked and built into the
program by one tool:

```sh
tools/machines.py list                 # what machines there are
tools/machines.py new my-lathe         # start a profile from an example
tools/machines.py check                # say what is wrong, and where
tools/machines.py build                # build the profiles into the program
./build/sim/dead-center-sim --machine my-lathe --shots out   # see every screen
```

[docs/MACHINES.md](docs/MACHINES.md) says what a profile can describe today,
what to collect at the machine, and how to send one in. Not a programmer?
[Open a machine issue](../../issues/new?template=new-machine.yml) with the
details and photos of the plates.

## Reset and bench testing

- **Full reset:** switch on while holding MODE and MUTE, and keep holding for
  six seconds. Everything is erased and the next start is first-time setup. In
  the simulator: `./build/sim/dead-center-sim --hold-reset`.
- **Testing on another machine:** in the pickup step of setup, turn the knob to
  set how many magnets your test rig has (one magnet on a drill chuck is
  enough). The System screen can check the pickup again later.

## Tests and checks

```sh
cmake -S . -B build-test -G Ninja -DDC_BUILD_SIM=OFF -DDC_SANITIZE=ON
cmake --build build-test && ctest --test-dir build-test --output-on-failure
tools/machines.py build --check   # the built machine table matches machines/
tools/security_check.sh           # secrets, personal content, static analysis
tools/screenshots.sh              # redraw every screen into docs/screens
```

## Layout

| Folder | What is in it |
|---|---|
| `machines/` | One profile per machine: ranges, selector marks, lever names, feed and thread chart. See [adding a machine](docs/MACHINES.md) |
| `core/` | All behavior, in portable C with no hardware or screen: speed measurement, controls, settings, setup flow |
| `ui/` | The screens, drawn with LVGL. Shared by the simulator and the board |
| `sim/` | Desktop simulator with a pretend lathe |
| `tests/` | Unit tests for `core/` and for the machine profile tool |
| `tools/` | Machine profiles (`machines.py`), screenshots, fonts, and the security check |
| `firmware/` | ESP-IDF project for the display board (just started: the screens, keys and knob work on the board, and it remembers its settings, but there is no pickup yet; see [its plan](firmware/README.md)) |
| `docs/` | [Requirements](docs/REQUIREMENTS.md), [architecture](docs/ARCHITECTURE.md), [machines](docs/MACHINES.md), [hardware and wiring](docs/HARDWARE.md), [second version's boards](docs/BOARDS.md), [base-to-display messages](docs/CAN.md), [roadmap](docs/ROADMAP.md), [interface design](docs/ui-design.md) |

## Safety

Dead Center only displays information. It does not control the lathe and must
not be relied on as a safety device: a spindle can be turning when the display
says otherwise, for example with the pickup unplugged. Check the machine itself
before reaching in.

## License

Code is under the [MIT license](LICENSE). The Barlow Semi Condensed font in
`ui/fonts/` is under the [SIL Open Font License](ui/fonts/OFL.txt). LVGL is
MIT-licensed and is downloaded at build time, not included here.
