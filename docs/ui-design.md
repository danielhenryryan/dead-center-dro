# Dead Center — UI Design Reference

> This is the interface design reference the code follows. It was written alongside a browser prototype that is not part of this repository, so the prototype and asset files it mentions are not here. Where the firmware has moved on from it, [REQUIREMENTS](REQUIREMENTS.md) is the current word.

**Project:** Dead Center digital readout (DRO) for a Clausing 1301 lathe  
**Revision:** 0.3 — legibility pass, Wi-Fi setup, soft-key footer, idle dimming  
**Date:** December 27, 2026  
**Status:** Interactive interface prototype; not production firmware or verified machining data.

## 1. Design goals

Dead Center is a machine-shop instrument, not a general-purpose touchscreen dashboard. Its primary goals are:

- Easily readable numerical measurements from several feet away, including for operators with reduced visual acuity.
- High contrast, stable digit positions, and an uncluttered information hierarchy.
- All functionality accessible using the physical encoder and four buttons, including setup and firmware-update decisions.
- Touch is never required, but every option the knob can select can also be selected by touching it.
- Subtle, purposeful animation that does not disguise or delay live machine measurements.
- A consistent visual identity matching the blue-gray enclosure, dark control panel, and copper-orange encoder.

## 2. Hardware and display

| Item | Specification |
|---|---|
| Host machine | Clausing 1301 lathe |
| Processor/display board | Waveshare ESP32-P4-WIFI6-Touch-LCD-7B |
| Display | 7-inch landscape IPS touchscreen, 1024 × 600 pixels |
| Physical input | One rotary encoder with push switch; MODE, MATL, SET, and MUTE buttons |
| Spindle operating range in brief | 45–2,000 RPM, plus stopped |
| Future scales | Carriage, cross slide, and compound rest |

The display is approximately 170 pixels per inch. A 1.5-inch-tall visible RPM numeral therefore requires approximately 254 pixels of actual glyph height, not simply a 254-pixel font size. With the prototype's system font, four digits that never touch or clip top out at about 215 pixels (1.25 in). A condensed production font should recover most of the difference.

Board reference: https://www.waveshare.com/wiki/ESP32-P4-WIFI6-Touch-LCD-7B

## 3. Visual system

### Color

| Token | Hex | Purpose |
|---|---|---|
| Display background | `#0D1418` | Primary screen surface |
| Secondary surface | `#1A252C` | Fields and readout grouping |
| Primary numerals | `#F2F7F9` | Measurements and essential text |
| Secondary text | `#A7BAC3` | Units, labels, context |
| Divider | `#34444E` | Quiet structural separation |
| Copper-orange | `#FFAD60` | Encoder selection, off-target correction |
| On-target green | `#86E0AA` | Target band and positive status |
| Alarm red | `#FF7975` | Abnormal or unsafe data states |

Use color alongside text and symbols. A warning or status must never depend on color perception alone. Keep the main measurements white and use restrained colored status surfaces rather than decorating the entire interface.

### Typography

- Bold, conventional numerals, preferably tabular-width digits; avoid simulated seven-segment fonts.
- Primary RPM: four fixed digit slots, right-aligned, so the number never shifts sideways when it crosses 999 and 1,000. Digits must not touch each other or clip against the header. The prototype uses 300 px with 0.6 em slots.
- Combined-view axis positions: approximately 76 px with open tracking. Show a sign only when the value is negative, in a reserved slot so digits stay put.
- Combined-view spindle RPM: approximately 130 px, in the same four fixed slots.
- Secondary readings: approximately 32–54 px depending on the screen.
- Labels and units read while cutting: 28 px minimum on the standalone spindle screen. The denser combined view drops to 18–23 px and needs checking on the real panel. Setup-only text may be smaller.
- Candidate production fonts: Barlow Semi Condensed or Roboto Condensed. The prototype currently uses system sans-serif fonts; production fonts and their LVGL glyph coverage still need testing.

## 4. Navigation and physical controls

| Control | Behavior |
|---|---|
| MODE | Cycle operating screens. When editing, cancel; when a settings dialog is open, return to the prior screen. In Wi-Fi setup, back. |
| MATL | Open material selection directly in the speeds-and-feeds screen. In Wi-Fi password entry, switch to the next set of keys. |
| SET | Open contextual actions for the current screen or focused readout. In Wi-Fi password entry, connect. Held for 3 s in the update dialog with no sensor, authorize a bench install. |
| MUTE | Toggle audible notifications independently of visual warnings. In Wi-Fi password entry, delete; held, keep deleting. |
| Encoder turn | Navigate between fields/readouts or adjust a value when explicitly in editing mode. |
| Encoder push | Select, edit, confirm, or save. |

**Soft-key footer.** The bottom strip of every screen is five cells laid out directly above the four buttons and the encoder. Each cell names what that control does right now (for example Next screen, Material, Target · Dia, Mute, and the encoder's turn and push actions), so the operator never has to read a button legend. A control with no function in the current context shows a dash. This depends on the enclosure placing the buttons and encoder under the screen in the same order and spacing.

Navigation focus is a thin orange outline. Editing uses an orange-tinted background and directional cues. Accidental encoder turns on the standalone spindle screen must not modify target RPM or the diameter.

### Launch firmware

The initial firmware opens to the dedicated spindle-speed screen. The combined and axes screens are planned for the future once the scales are installed; the existing browser prototype includes them for design exploration.

### Future firmware

The combined machine readout is the preferred normal operating screen once scales are available. The dedicated large-RPM screen remains available.

Prototype MODE sequence: standalone spindle → combined machine readout → speeds and feeds → dedicated axes → system.

## 5. Screen designs

### A. Standalone spindle speed (initial release)

A dominant full-width RPM measurement, with an operating-state strip beneath it and three secondary readouts:

1. Target RPM and tolerance band.
2. Current surface speed and entered workpiece diameter.
3. Recommended speed range with its RPM span. The machine's three ranges overlap (45–255, 180–1,000 and 360–2,000 RPM, read from the dial and still to be verified). The prototype prefers the lower range, for torque, until the target is within 10% of that range's top. The names LOW, MID and HIGH are placeholders until matched to the machine's own markings.

Surface speed in imperial units:

`surface speed (ft/min) = π × diameter (in) × actual RPM / 12`

The target comparison uses a ±5% band. A connected sensor reporting a confirmed stopped spindle is distinct from unavailable sensor data.

| State | Display behavior |
|---|---|
| Stopped | Show 0 RPM and STOPPED. |
| Below target | Show actual RPM, upward arrow, INCREASE SPEED, and deviation. |
| On target | Show actual RPM, check mark, ON TARGET, and green tolerance state. |
| Above target | Show actual RPM, downward arrow, DECREASE SPEED, and deviation. |
| Alarm | Show valid measurement if available, explicit ALARM text, and red status. |
| Sensor unplugged/invalid | Show dashes rather than zero; identify missing signal and do not claim the spindle has stopped. |

The header's LIVE indicator reports sensor health only: live, stopped, no signal or alarm. Target state belongs to the cue strip and never recolors the indicator.

SET opens target speed and workpiece diameter settings.

### B. Combined machine readout (future release)

A simultaneous display of carriage (Z), cross slide (X), compound (C), and spindle RPM:

- Approximately 60% of the screen width for three stacked axis-position rows.
- Approximately 40% for the spindle panel, including dominant RPM, target correction state, target RPM, surface speed, diameter, and speed range.
- Bottom strip for live feed per minute, feed per revolution, and distance to go for the selected axis.
- Each axis row shows axis identifier/name, position, measurement mode (ABS/INC), units, and diameter/radius mode where applicable.

Turn the encoder to focus one of the three axes or the spindle. SET opens actions associated with the focused readout. All four live measurements remain visible during ordinary machine operation.

### C. Dedicated axes screen (future release)

Three large position rows, plus feed and distance-to-go information. The encoder selects an axis; SET opens contextual actions:

- Zero position.
- Preset position.
- Absolute or incremental mode.
- Cross-slide radius/diameter mode.
- Set or clear a distance-to-go target.
- Inch/mm units.

Displayed decimals follow the Axis resolution setting (0.001, 0.0005, 0.0002 or 0.0001 in, with metric equivalents), chosen to match the installed scales. The display never shows more precision than the scales deliver.

Arrival at a configured position should produce a visible indication and a short audible notification if sound is enabled. The current browser prototype illustrates the visual state and does not implement actual scale acquisition or arrival audio.

### D. Speeds and feeds

Two-column setup-and-result layout:

- Input: material, HSS/carbide tool, operation, workpiece diameter, and thread pitch when applicable.
- Output: target surface speed, calculated target RPM, the speed range to use, feed per revolution, feed gearbox levers, and threading gearbox levers.
- The range must be shifted with the spindle stopped, and the screen says so beside the recommendation.
- Individual lever positions are displayed as clearly separated characters (for example, B–E–6).
- Use Target applies the recommendation and returns to the prior spindle or combined readout.
- A calculated RPM outside the machine range is identified and must not silently become an operational target.

**Important:** Current material speeds, feed values, gearbox codes, and speed-range thresholds are illustrative placeholders. Verified Clausing 1301 tables and appropriate cutting references must replace them before operational use.

### E. System and firmware updates

System screen shows units, axis resolution, idle dimming, Wi-Fi network, machine profile, firmware version, and available update.

Updates are delivered from a public GitHub repository over Wi-Fi. Show current and available versions, install now/later, installation progress, and result.

Installation must be prevented unless spindle stop is positively established using valid sensor data and the appropriate sustained-stop check. A disconnected or invalid sensor must not authorize installation. Use a signed/verified update mechanism appropriate to the firmware and preserve safe recovery from interrupted updates.

**Bench install.** With no spindle sensor connected (as on a workbench before installation), holding SET for 3 seconds in the update dialog authorizes the install. A sensor that reports a running spindle can never be overridden, and an install in progress is cancelled if the sensor appears and shows motion.

**Idle dimming.** After the spindle has been stopped for the chosen time (off, 2, 5 or 10 minutes) with no input, the backlight dims. Spindle motion or any control wakes it, and the waking press does nothing else.

The browser prototype simulates updates; it does not access GitHub or change real firmware.

### F. Wi-Fi setup

Wi-Fi is needed only for firmware updates; every measurement works without it, so a missing connection is shown dimmed, not as a fault. It is part of first-time setup, and opens from the Wi-Fi row of the System screen. There are two paths; only the first is built:

1. **On the device.** Choose a network lists the networks in reach, strongest first, with signal strength in words and whether each needs a password. A secured network opens password entry: an on-screen keyboard in three key sets (abc, ABC, symbols), with the digits in all three. TURN moves the highlight, PUSH types, MATL switches key set, MUTE deletes (held, it keeps deleting, slowly at first and then up to 10 a second), MODE goes back, SET connects. Keys can also be tapped. The password is shown in clear with a character count, and anything under 8 characters is rejected before connecting.
2. **From a phone (later).** The device starts its own network, DeadCenter-Setup, and shows three steps: join that network, open 192.168.4.1, then pick the shop network and enter its password there.

The menu also offers Forget this network. Results are stated in words: joining, connected, or why it failed. The prototype simulates scanning and joining; any password of 8 or more characters succeeds.

## 6. Animation and measurement behavior

| Interaction | Proposed timing |
|---|---|
| Screen transition | ~150 ms, subtle slide/crossfade |
| Focus transition | ~100–120 ms |
| Editing transition | ~150 ms |
| On/off-target status color | ~180–200 ms |
| Target proximity indicator | ~150–220 ms |
| Modal entry | ~150 ms |
| Sensor fault/alarm | Immediate |
| Live measurement digits | Update directly; do not roll or animate numeric values |

Filter legitimate sensor noise at the data-processing layer and use hysteresis or appropriate state handling to avoid flicker at a boundary. Never conceal a fault by smoothing missing or invalid measurements. Sensor processing, input polling, display refresh, and network activity should remain independent.

## 7. Dead Center identity

The name refers both to a lathe center and to the precision the DRO helps the operator obtain.

The logo comprises two opposing lathe-center profiles converging on a shared datum, represented by a copper-orange diamond. Custom angular wordmark letterforms evoke machined geometry and retain a restrained industrial appearance.

- Dark-background logo: light numerals/mark plus orange datum.
- Light-background logo: charcoal mark and darkened orange datum.
- Symbol-only variant: useful for enclosure identification, engraving, embossing, or small icons.
- The SVGs use editable paths so no installed font is required.

## 8. Startup animation — “Finding Center”

Total intended duration: **2.0 seconds**.

| Time | Action |
|---|---|
| 0–350 ms | A centerline appears while both opposing lathe centers move inward. |
| 350–700 ms | The two centers align, and the orange datum point resolves. |
| 550–875 ms | The custom Dead Center wordmark is revealed. |
| 800–1,120 ms | A dedication line appears under the wordmark. The prototype's "BUILT FOR DAD" is a placeholder. |
| 1,120–1,780 ms | Hold on the resolved logo, long enough to read the dedication. |
| 1,780–2,000 ms | Logo fades into the operating readout. |

No startup sound is planned. Initialization and sensor acquisition should occur concurrently with this visual sequence. The boot animation should not delay necessary operational warnings or availability of live data. The prototype allows replay and dismissal through physical-control interaction.

## 9. Prototype and assets

The self-contained HTML prototype renders the 1024 × 600 device display within a mock enclosure. It opens with the startup animation and shows the combined mode for design preview (not the default planned for the spindle-only firmware). Hardware buttons and rotary encoder are click-operable; simulator controls outside the enclosure allow spindle-condition testing and simulated scale movement.

| File | Description |
|---|---|
| `lathe-dro-prototype.html` | Interactive screen and physical-control prototype, including boot animation |
| `dead-center-logo-dark-background.svg` | Full vector logo for dark surfaces |
| `dead-center-logo-light-background.svg` | Full vector logo for light surfaces |
| `dead-center-mark.svg` | Standalone vector symbol |
| `Dead-Center-UI-Design.md` | This living design reference |

## 10. Open items for implementation

- Verify the target RPM, surface-speed recommendations, machine ranges, feed gearbox mappings, and threading lever tables against the actual lathe and cutting references.
- Confirm sensor hardware, data-validity behavior, low-speed measurement handling, and positive stop verification.
- Confirm the installed axes, scale calibration, compensation, resolution, and cross-slide radius/diameter convention.
- Tune visual sizing, font glyph height, contrast, and brightness on the physical Waveshare module at the operator's real viewing distance.
- Translate the interface and animations into LVGL with a shared state model and encoder focus groups.
- Test all physical-button flows, failure cases, audible notification behavior, and the signed firmware-update/recovery process.
- Confirm the three speed-range spans and their names on the machine, and tune the rule that picks between overlapping ranges.
- Choose the displayed axis resolution once the scales are selected.
- Implement the phone setup network for Wi-Fi. On-device entry is done.
- Confirm that the enclosure's buttons and encoder line up under the soft-key footer.
- Set the dedication text, the idle-dimming level and the default idle time.

## 11. Working source

This folder is intended to be the working design source. When the interface is refined, update the prototype and this Markdown reference together, and revise the vector logo files only when the branding changes. Preserve all existing assets unless intentionally replaced.

