# Dead Center: notes for Claude

A spindle tachometer and surface-speed readout for a Clausing 1301 lathe,
growing into a full DRO. It is a gift for a machinist who is technical and
capable but not a computer person. The interface must never be dumbed down and
must never leave him wondering what to press.

Read these before changing anything:

- `docs/REQUIREMENTS.md`: what it must do, and what is done.
- `docs/ARCHITECTURE.md`: how it is put together and why.
- `docs/HARDWARE.md`: every wire, pin and connector.
- `docs/MACHINES.md`: machine profiles, and how a machine is added.
- `docs/ROADMAP.md`: what comes next.
- `docs/BOARDS.md`: the second version's circuit boards.
- `docs/CAN.md`: the messages between the base and the display (proposed).
- `docs/ui-design.md`: colors, type, timing and screen designs.

## Where work happens

The housing (CAD), the wiring and the overall plan are worked out with the
owner in a separate Claude chat, not in this repository. That chat cannot be
seen from here. So:

- **Never guess a pin, wire or dimension.** If `docs/HARDWARE.md` says a thing
  is Open or Proposed, ask the owner.
- When something about the hardware is learned or decided here (a GPIO chosen,
  a pull-up value changed, a pin found to be unusable), write it into
  `docs/HARDWARE.md` in the same commit.

## Keep the docs true

These files are how the two sides stay in step. Update them in the same commit
as the change, not later:

| When this changes | Update |
|---|---|
| Any wire, pin, connector, part or housing dimension | `docs/HARDWARE.md` |
| A requirement is met, added or dropped | `docs/REQUIREMENTS.md` |
| Structure, a design decision, or how a mechanism works | `docs/ARCHITECTURE.md` |
| A machine's speeds, marks, lever names, chart or wording | `machines/<id>.json`, then `tools/machines.py build` |
| What a profile can hold (a new field or limit) | `machines/machine.schema.json`, `tools/machines.py`, `core/include/dc/dc_machine.h`, `docs/MACHINES.md` |
| A milestone is reached or re-planned | `docs/ROADMAP.md` |
| A message between the base and the display, or its timing | `docs/CAN.md` |
| A screen changes | `tools/screenshots.sh`, and commit `docs/screens` |
| Build steps, rules or conventions | this file and `README.md` |

## Rules of the code

- **All behavior lives in `core/`**: portable C11, no heap, no clock, no
  hardware calls. Time comes in as microsecond timestamps. Every rule there has
  a test in `tests/`. New behavior means a new test.
- **`ui/` only draws.** It reads `dc_app` state each frame and turns touches
  into the same inputs the buttons send. It decides nothing.
- **One table for the controls.** What each button and the knob do, in every
  situation, is `TABLE` in `core/src/dc_controls.c`. The footer prompts and the
  input handling both come from it. Never give a control a function without a
  label there, or a label without a function. The one deliberate exception is
  the hidden full reset (MODE and MUTE held at power-on).
- **A key that is held to keep stepping uses `dc_hold`**, never its own timing.
- **Nothing about one machine goes in `core/` or `ui/`.** A machine's name,
  ranges, selector marks, lever names, chart values and the manual's notes
  live in its profile in `machines/`. Sentences stay in `ui/` and take the
  machine's names as arguments. If a new machine needs something the profile
  cannot say, extend the schema; do not special-case the machine in code.
- **`core/src/dc_machines_data.c` is generated.** Never edit it. Change the
  profile and run `tools/machines.py build`, and commit both.
- **Text from a profile is data, never a format string.** Pass it as an
  argument to a literal format.
- **The Clausing's screens must not change by accident.** After touching
  `ui/` or a profile, `tools/screenshots.sh` should leave `docs/screens`
  unchanged unless a change was intended.
- **Never show a guess as a measurement.** With no trustworthy pulse signal the
  screen shows dashes, never zero, and never "stopped".
- **Live digits are never animated**, and their positions never shift.
- **Stored data is untrusted**: check format, checksum and range, and reject it
  whole on any fault.
- **Words on screen**: plain shop language, American English, one instruction
  per sentence, and each fault says what to check. No state may rely on color
  alone.
- **No obvious helper text.** Don't add a line that tells him what he would
  expect anyway, such as "It will join by itself from now on."
- **Touch works on anything the knob can pick.** Every row, option or key that
  TURN and PUSH can select is also selected by touching it.
- The Clausing's three speed ranges are from its manual, and its feed and
  thread chart is copied from the plate on the lathe. Cutting speeds for
  materials are not from either: treat any such number as a placeholder until
  it is checked, and say so.
- Every profile says where its numbers came from (`source`) and whether they
  were checked at the machine. Never write a chart value that was calculated
  or guessed, and never mark a profile checked on someone's say-so alone.

## Build and test

```sh
# Core and tests, with sanitizers
cmake -S . -B build-test -G Ninja -DDC_BUILD_SIM=OFF -DDC_SANITIZE=ON
cmake --build build-test && ctest --test-dir build-test --output-on-failure

# Simulator (macOS: brew install cmake ninja sdl2)
cmake -S . -B build -G Ninja && cmake --build build
./build/sim/dead-center-sim --fresh          # window
./build/sim/dead-center-sim --shots shots    # no window: saves every screen

tools/machines.py check    # after editing anything in machines/
tools/machines.py build    # then rebuild the table, and commit it
tools/screenshots.sh       # refresh docs/screens after a screen changes
tools/security_check.sh    # before every push

./build/sim/dead-center-sim --machine example-mill --shots shots-mill   # any machine

# Firmware, with ESP-IDF 5.5.5 loaded. Read firmware/README.md before plugging in
cd firmware && idf.py build
```

`core/` is compiled with `-Wall -Wextra -Wconversion -Werror` and more. It must
build clean with both gcc and clang.

## Before every push

This is a public repository.

1. Run the tests and `tools/security_check.sh`. Both must pass.
2. No passwords, keys, tokens, Wi-Fi names, home folder paths, email addresses,
   serial numbers or other personal details, in files or commit messages.
3. Commit with a GitHub no-reply address.
4. Do not weaken or skip a check to get a push through. Fix the finding.
5. After pushing, confirm the GitHub Actions run is green.

The firmware's security rules are in `SECURITY.md`. Follow them as the firmware
is written.

## Safety

Dead Center displays information only. It does not control the lathe and is not
a safety device. Firmware updates must be refused unless the spindle is
positively stopped.

## What is and is not proven

- Proven in the simulator and tests: the logic in `core/` and the screens so far,
  for the Clausing 1301 and for the two made-up example machines.
- Not proven: anything on the display board or the lathe. `firmware/` so
  far runs the screens, keys and knob on the board, saves its settings,
  and finds, joins and forgets Wi-Fi networks (tried by hand on one real
  network), and there is no pickup.
  Say plainly what was and was not tested when reporting work.
