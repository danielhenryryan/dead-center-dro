# Roadmap

## 0.1: foundation (this version)

Core logic with tests, the simulator, the spindle screen, first-time setup,
and the security checks. Machine profiles: the Clausing 1301 is a data file,
and other machines can be added the same way.

## 0.2: on the board

- ESP-IDF project in `firmware/`: display, touch, buttons, knob, pickup input.
  Started: the project boots on the board. The steps, and how far they have
  got, are in [firmware/README](../firmware/README.md#order-of-work-for-02).
- Settings in flash. Done.
- Built by GitHub Actions on every push. Done.
- Check the footer against the assembled housing, and font sizes at arm's length.

## Second version of the hardware (planned)

- Carrier circuit boards with plug-in modules and connectors: a base board
  (power, protection, an ESP32-C6 that reads the three sockets) and a control
  board for the keys and knob.
- Firmware for the ESP32-C6: spindle time-stamps and, later, scale counts,
  sent to the display over CAN. The display can update it.
- A second housing around those boards. The first housing stays as the
  prototype.

## 0.3: Wi-Fi and updates

- On-device network list with on-screen keyboard (done, and tested on the
  prototype with a real network).
- Phone setup network, later.
- Updates from GitHub releases with signature check and roll-back.
- System screen: units, idle dimming, Wi-Fi, update.

## 0.4: speeds and feeds

- Library of materials and operations on top of the gearbox chart (done in 0.1),
  with "use as target".
- Editing on the unit and from the page the unit serves.
- Verified numbers for the Clausing 1301.

## Later

- Sound: arrival and fault tones, honoring MUTE.
- Idle dimming.
- The full start-up animation.
- Axis scales: combined and axes screens, per-socket setup.

## More machines

Profiles today cover variable-speed machines with one to four ranges and an
optional inch feed and thread chart. Next, in the order they are likely to be
needed:

- **Fixed speed steps** (belt positions, geared heads): name the nearest
  speed the machine has and the lever or belt position for it.
- **Mill feeds:** table feed in inches per minute and chip load per tooth.
- **Metric** charts and readouts.
- **More letters in the large type**, for levers lettered past E.
- **Choosing the machine in first-time setup**, so one firmware serves every
  machine.
