# Machines

Dead Center is not written for one lathe. Everything it knows about a machine
lives in a **machine profile**: one file per machine in [`machines/`](../machines).
The profile gives the machine's name, its speed ranges and the marks on its
range selector, the words its manual uses, and its feed and thread chart. The
logic and the screens read all of that from the profile.

To add a machine, add a file. No code changes.

| Machine | File | Status |
|---|---|---|
| Clausing 1301 | `machines/clausing-1301.json` | Speeds from the Clausing manual. Chart copied from the plate on the lathe. |
| Example lathe | `machines/example-lathe.json` | Made up. Shows a chart with two levers and a blank cell. |
| Example mill | `machines/example-mill.json` | Made up. Shows a machine with no feed chart. |

## What a profile can describe today

- **Speed:** one to four ranges, each covering a span of speeds through a
  variable control (a variable-speed drive with a range selector, or a back
  gear). Top speed up to 6,000 RPM.
- **Feed and thread chart:** optional. One to three levers or knobs, inch
  threads (TPI) and feeds (inches per revolution).

Not supported yet. A profile cannot describe these, so please
[open an issue](../../issues/new?template=new-machine.yml) instead of forcing
the numbers in:

- Machines with fixed speed steps (belt positions or a geared head with a
  speed plate).
- Metric charts, and charts with more than three controls.
- Table feeds in inches per minute, as on a mill.
- Lever positions lettered past E. The large type that draws them has only
  digits, a period, a hyphen and A to E.

## What to collect at the machine

Dead Center shows a machinist numbers he will set his machine by, so a profile
is only as good as where its numbers came from. Before writing one, gather:

1. **The name** as people say it: maker and model.
2. **The speed ranges.** For each: its name as the manual or the machine gives
   it, its slowest and fastest spindle speed, and a photo of any symbol stamped
   beside it. Say whether the numbers are from the manual, the nameplate, or
   measured.
3. **What the manual calls the control** that picks a range ("range selector",
   "back gear lever"), and whether it may be moved with the spindle turning.
4. **The feed and thread chart**, if there is one: a sharp, square-on photo of
   the whole plate, and a close-up of any worn cells. Note what each lever is
   called and how its positions are marked.
5. **Anything the plate or manual says about using the chart**: the cross feed
   ratio, which lever is used for threading, what must be stopped first.
6. **The spindle collar:** how many magnets yours has.

No code or computer skills? Put those in a
[new machine issue](../../issues/new?template=new-machine.yml) and someone can
write the file from them.

## Writing the file

```sh
tools/machines.py new my-lathe      # copies machines/example-lathe.json
tools/machines.py new my-mill --like example-mill
```

Then replace every value with your machine's. The parts:

| Part | What goes in it |
|---|---|
| `id` | Short name, lower-case with hyphens. Must match the file name. |
| `name` | The machine's name, 24 characters at most. Shown at start-up. |
| `kind` | `lathe`, `mill`, `drill-press` or `other`. |
| `words` | The plain words the instructions use: what the machine is called (`lathe`), what to turn by hand to check the pickup (`chuck`), and what the diameter belongs to (`work`, or `cutter` on a mill). |
| `pickup.magnets` | Magnets on the spindle collar. Setup starts from this number. |
| `speeds.source` | Where the speeds came from: manual and section, or the plate. |
| `speeds.checked_at_machine` | `true` only if someone compared them with the machine itself. |
| `speeds.selector` | What the manual calls the control that picks a range. |
| `speeds.start_target_rpm` | The target a new unit starts with. A multiple of 5, inside a range. |
| `speeds.ranges` | Slowest first. Each has a `name` in capitals (12 characters at most), `min_rpm`, `max_rpm`, and an optional `mark`. |
| `chart` | Leave the whole section out if the machine has no chart. |
| `chart.controls` | The levers in the manual's order, each with its `name` and `positions`. The **last** one runs across the top of the chart. |
| `chart.rows` | One per row of the plate, coarsest first. `at` is where every lever except the last is set; `tpi` and `feed` hold one value per position of the last lever. |
| `chart.start_at` | The setting the chart screen opens on. |
| `chart.cross_feed` | Optional: the ratio as two whole numbers (`[1, 2]` is half) and the words to show before the value. |
| `chart.note`, `chart.thread_note` | Optional: one instruction each, in the manual's words. |

[`machines/machine.schema.json`](../machines/machine.schema.json) is the exact
definition, with a description of every field. Editors that understand JSON
Schema (VS Code does) will check the file and explain each field as you type.

### Rules that keep the numbers honest

- **Copy chart values exactly as the plate prints them**, in quotes: `".0130"`,
  not `0.013`. The screen then shows what the machine's own chart shows.
- **A blank cell is `null`** in both `tpi` and `feed`.
- **Do not fill gaps with calculated values.** If a cell is unreadable, find
  out what it says, and say in `source` how it was confirmed.
- **`source` is required**, and `checked_at_machine` stays `false` until
  someone has checked.

### Range marks

If the range selector is marked with symbols instead of words, a `mark` draws
the symbol beside the range name. It is up to four rectangles on a 42 by 42
grid, with `x` and `y` measured from the top left. `line` is the outline
thickness; `0` fills the rectangle solid. The Clausing's Low range is marked
with two small squares:

```json
"mark": [
  { "x": 16, "y": 7,  "w": 10, "h": 10, "line": 2 },
  { "x": 16, "y": 23, "w": 10, "h": 10, "line": 2 }
]
```

## Checking it

```sh
tools/machines.py check      # says what is wrong, and where
tools/machines.py build      # writes core/src/dc_machines_data.c
tools/machines.py list       # what machines there are, and what was checked
```

`check` looks for mistakes a typed-in chart tends to have: a row with a value
missing, a position that is not one of the lever's, a name too long for its
place on the screen, ranges out of order, a starting target no range reaches.
It needs only Python 3.8 or later.

Then build and run the tests. They go over every machine in the table:

```sh
cmake -S . -B build-test -G Ninja -DDC_BUILD_SIM=OFF -DDC_SANITIZE=ON
cmake --build build-test && ctest --test-dir build-test --output-on-failure
```

## Seeing it on screen

The simulator can run as any machine, and can save every screen as a picture:

```sh
cmake -S . -B build -G Ninja && cmake --build build
./build/sim/dead-center-sim --machines                     # the list
./build/sim/dead-center-sim --machine my-lathe --fresh     # in a window
./build/sim/dead-center-sim --machine my-lathe --shots out # pictures, no window
```

Look at every picture. `check` limits how long names can be, but only your eye
can tell whether an instruction reads well for your machine.

To build for your machine by default, configure with `-DDC_MACHINE=my-lathe`.

## Sending it in

Open a pull request with:

- `machines/your-machine.json`
- `core/src/dc_machines_data.c`, as rewritten by `tools/machines.py build`
- In the description: where the numbers came from, photos of the plates if you
  can, and whether you have run it at the machine.

CI checks every profile, checks that the built table matches the profiles,
runs the tests over every machine, and draws every screen for it.

## How it fits together

```
machines/*.json  --tools/machines.py build-->  core/src/dc_machines_data.c
                                                        |
   dc_machine_find("clausing-1301")  <------------------+
        |
   dc_app_init(&app, machine, ...)      one machine per unit
        |
   core/ and ui/ read ranges, chart, names and words from app->machine
```

- The table is plain constant data: no parsing on the device, nothing read
  from storage, nothing that can be malformed at run time.
- Stored settings carry the machine's key, so settings kept for one machine
  are never applied to another.
- The built file is committed, so building the firmware or the simulator does
  not need Python. A test fails if it falls out of step with the profiles.
- Choosing the machine during first-time setup is planned for when there is a
  second real machine to choose. Until then a unit is built for one machine.
