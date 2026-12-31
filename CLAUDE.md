# Dead Center: notes for Claude

A spindle tachometer and surface-speed readout for a Clausing 1301 lathe,
growing into a full DRO. It is a gift for a machinist who is technical and
capable but not a computer person. The interface must never be dumbed down and
must never leave him wondering what to press.

Read these before changing anything:

- `docs/REQUIREMENTS.md`: what it must do, and what is done.
- `docs/ARCHITECTURE.md`: how it is put together and why.
- `docs/HARDWARE.md`: every wire, pin and connector.
- `docs/ROADMAP.md`: what comes next.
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
| A milestone is reached or re-planned | `docs/ROADMAP.md` |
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
- **Never show a guess as a measurement.** With no trustworthy pulse signal the
  screen shows dashes, never zero, and never "stopped".
- **Live digits are never animated**, and their positions never shift.
- **Stored data is untrusted**: check format, checksum and range, and reject it
  whole on any fault.
- **Words on screen**: plain shop language, American English, one instruction
  per sentence, and each fault says what to check. No state may rely on color
  alone.
- The three speed ranges are from the Clausing manual. Cutting speeds, feeds
  and gearbox lever settings are not: treat any such number as a placeholder
  until it is checked against the lathe's own chart, and say so.

## Build and test

```sh
# Core and tests, with sanitizers
cmake -S . -B build-test -G Ninja -DDC_BUILD_SIM=OFF -DDC_SANITIZE=ON
cmake --build build-test && ctest --test-dir build-test --output-on-failure

# Simulator (macOS: brew install cmake ninja sdl2)
cmake -S . -B build -G Ninja && cmake --build build
./build/sim/dead-center-sim --fresh          # window
./build/sim/dead-center-sim --shots shots    # no window: saves every screen

tools/screenshots.sh       # refresh docs/screens after a screen changes
tools/security_check.sh    # before every push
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

- Proven in the simulator and tests: the logic in `core/` and the screens so far.
- Not proven: anything on the display board or the lathe. `firmware/` is not
  started. Say plainly what was and was not tested when reporting work.
