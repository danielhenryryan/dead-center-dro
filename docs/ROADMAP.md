# Roadmap

## 0.1: foundation (this version)

Core logic with tests, the simulator, the spindle screen, first-time setup,
and the security checks.

## 0.2: on the board

- ESP-IDF project in `firmware/`: display, touch, buttons, knob, pickup input.
- Settings in flash.
- Built by GitHub Actions on every push.
- Check the footer against the assembled housing, and font sizes at arm's length.

## 0.3: Wi-Fi and updates

- Phone setup network and on-device network list with on-screen keyboard.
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
