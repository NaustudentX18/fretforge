# FretForge — Design (2026-12-15)

Companion design to `RESEARCH.md`. This is the approved-shape proposal for Forest
to review; implementation starts only after approval. Working title **FretForge**.

---

## 1. Product goal

One Cardputer Zero app that takes a Polybar / DIY rhythm-game guitar from a blank
Raspberry Pi Pico 2 to a Clone-Hero-ready controller, without a PC:

1. **Guide** — knows the Polybar build (Micro / Mini / Max; frets, strum, Start/Select,
   joystick, Hall whammy, ADXL345 / tilt switch, SK9822 LEDs, battery) and tells
   you what to plug in and press.
2. **Flash** — detects a Pico 2 in BOOTSEL (`RPI-RP2` + PICOBOOT), flashes bundled
   open-source YAGCC firmware over CPZ USB host mode, verifies, reboots into the
   controller.
3. **Configure every input** — guided press-twice pin discovery for frets, strum,
   Start/Select (mapped to star/plus), joystick/dpad; whammy sweep calibration;
   accelerometer/tilt capture; LED setup + live preview + palette; output mode.
4. **Verify** — live 2D guitar dashboard showing every control as you press it,
   input-completeness checklist, stuck-button warnings, raw diagnostics panel.
5. **Save** — writes settings to controller flash, reboots into game mode, shows a
   one-page cheat sheet (modes/combos) and the final "Plug into Clone Hero / YARG" card.

**Primary firmware track: YAGCC (GPL-3.0, supports Pico 2/RP2350).**
Rationale: official 3DPCS firmware/tool is RP2040-only and proprietary, and the
user asked for Pi Pico 2. YAGCC is open, Pico-2-native, has an inspectable WebUSB
config protocol, and supports every Polybar-relevant input class (digital buttons,
analog whammy, tilt switch, I2C accelerometer, APA102/SK9822 LEDs, XInput/HID/PS3/
Switch/keyboard/Auto modes, Bluetooth on Pico 2 W). If Forest's board is an
RP2040 Pico/Pico W running official 3DPCS firmware, FretForge will detect it
(VID 2e8a:1178 / 1209:0001) and show an honest "official 3DPCS firmware detected —
this app configures YAGCC firmware" screen with the option to reflash YAGCC (with
confirmation) — official 3DPCS protocol support stays out of v1.

Non-goals (v1): 3D print studio, `.3dpack` mods, console authentication
passthrough, Bluetooth provisioning/pairing (Pico 2 has no radio), 3DPCS proprietary
protocol, 3D rendered guitar (use crisp 2D LVGL vector shapes), audio playback,
network access.

---

## 2. Visual language

Cardputer Zero panel: **320 × 170**, 1.9" IPS. DIN/rhythm-game "stage dark" look:

- Background `#0B0E14` (near-black blue), surface cards `#141A24`, border `#263041`,
  muted text `#8A94A6`, primary text `#F2F5FA`, accent `#3DDC97` (success/active)
  or `#7C5CFF` (brand violet); warning `#FFB020`; error `#FF5C5C`.
- Fret colours (from 3DPCS palette): Green `#2FB84D`, Red `#E5484D`, Yellow `#E8B100`,
  Blue `#3D7BF0`, Orange `#F0821E`. Used on fret glyphs, LEDs, and progress accents.
- Typography (built-in Montserrat): 10 px body/hints, 12 px values/buttons, 14 px
  screen titles only. 1-px borders, 4–6 px radius cards, generous 4 px padding.
- Chrome (every screen, 320×170):
  - top bar 20 px: back glyph + title left; right: USB badge (`USB`/`HOST`/`BOOT`),
    device state dot, step counter (`2/6`).
  - content 130 px.
  - bottom hint bar 20 px: key caps + actions (`F/X move`, `ENTER select`, `ESC back`),
    and keys `4–8` mapped to the screen's primary buttons where applicable
    (same convention as CPZ built-in apps).
- Motion: only progress bars/spinners and a soft pulse on the active fret; 320×170
  LVGL canvas, ~15–20 fps telemetry refresh, no heavy sweeps.
- Icon/graphical motif: stylised five-fret guitar head/neck + USB-Pico chip mark,
  neon fret dots; square 256×256 PNG for APPLaunch.

### Screen wireframe (320 × 170)

```
┌────────────────────────────────────────────┐ 20 px title bar
│ ‹ FretForge            USB●  Guitar 2/6    │
├────────────────────────────────────────────┤
│                                            │
│   content (cards / wizard step / live)     │  130 px
│                                            │
├────────────────────────────────────────────┤
│ F/X move  ENTER select  ESC back   [4][5]  │ 20 px hint bar
└────────────────────────────────────────────┘
```

---

## 3. Information architecture

Navigation stack (short Esc = back one level, long Esc = exit app; Esc on Home
shows confirm-exit? long Esc exits cleanly per CPZ contract).

```
Home (dashboard + step checklist)
├── Setup wizard (linear 6 steps, sticky step rail)
│   ├── 1 Flash firmware
│   ├── 2 Inputs (map every control)
│   ├── 3 Whammy & Tilt (calibrate)
│   ├── 4 Lights (LEDs, colours, effects)
│   ├── 5 Output mode
│   └── 6 Finish & test
├── Live Test (full-screen 2D guitar + checklist + raw diagnostics toggle)
├── Advanced
│   ├── Save to flash / Reset defaults / Reboot / Reboot to BOOTSEL
│   ├── Backup & restore (JSON in ~/.local/share/fretforge/)
│   ├── Raw status & diagnostics
│   └── About / licenses / firmware version
└── Guide (short original build + wiring checklist, links/attribution)
```

### 3.1 Home

- Status card shows state machine result:
  - `No controller — plug Pico 2 in with BOOTSEL held (or plug in an existing guitar)`
  - `Pico 2 in BOOTSEL — ready to flash YAGCC 0.58`
  - `Polybar Controller — YAGCC 0.58 · Pico 2 · USB`
  - `Unknown device (2e8a:1178)` / `Official 3DPCS firmware detected`.
- 6-item checklist with live ticks (`Flash`, `Inputs`, `Whammy/Tilt`, `Lights`,
  `Mode`, `Test`), progress `3/6`.
- Actions: `ENTER Start / Continue setup`, `L Live test`, `A Advanced`, `G Guide`.
- Keyboard shortcuts mirror the bottom bar; F/X selects list rows; Enter activates.

### 3.2 Setup wizard steps

Each step is its own screen with a compact step header (`Step 2/6 · Inputs`), a
body, and action bar. All edits are **applied live** with `SETCFG` (device reacts
immediately) and committed with `SAVE` (0x34) after each step; a dirty indicator
warns before leaving a step if save fails.

**Step 1 — Flash**
- Detect bootrom: VID `2e8a`, RP2040/RP2350 PICOBOOT interface + `RPI-RP2` presence.
  Show detected chip (`RP2350 / Pico 2`) and picked image (`YAGCC 0.58 · pico2`,
  bundled; `pico2_w`, `pico`, `pico_w` selectable; auto-select from chip).
- `ENTER Flash` → progress bar (`Erasing… Writing 42%… Verifying… Rebooting…`) with
  cancel (cancel only safe before erase starts; afterwards block input and finish).
- On failure: exact recovery card (`Hold BOOTSEL while plugging USB`, `Unplug and
  retry`, `Switch is in C2 mode? flip USB switch to HOST`).
- If a YAGCC controller is already attached: show `Update / reinstall` option;
  settings are preserved by YAGCC when flashing normally.
- Optional "Erase / nuke first" toggle using `yagcc-nuke-rp2350.uf2`.

**Step 2 — Inputs**
- Top: miniature 2D guitar showing 5 frets, strum bar, Start/Select, stick, whammy
  and tilt; highlighted control pulses in its fret colour.
- List tiles: Green, Red, Yellow, Blue, Orange, Strum Up, Strum Down, Star Power
  (Start/Select), Plus (second button), Joystick Up/Down/Left/Right + Click (if
  wired). Completed tiles show check + pin number (`GP6` etc).
- Guided mapping: pick tile or `ENTER Map all` → prompt `Press GREEN twice` with
  live press counter; firmware's button press counters (`0x31` STATUS) feed the
  ported `PinDetector` (two presses in a 1 s window on one free GPIO). On success
  write pin into config and advance automatically; `S` skip, `ESC` stop.
- Multi-pin/ambiguous errors: `Two pins moved together — check for a short` /
  `That pin is already used by GREEN`. Click sound? none (no audio).
- Bottom: `ENTER map`, `S skip`, `C clear`.

**Step 3 — Whammy & Tilt**
- Whammy: live ADC bar (`raw 0..4095`, mapped 0..100%), prompt `Sweep the whammy from
  rest to full and back twice`; ported `WhammyCalibrator` picks ADC channel with
  largest swing, min/max, direction; `rest` / `full` manual capture buttons.
  Show `Whammy ready: GP27 · 212..3890 · normal` (or invert toggle). If no whammy:
  `Skip`.
- Tilt: choose source (none / tilt switch / ADXL345 or other I2C accel / analog).
  - Switch: `Tilt the neck up` → detect active polarity; map to Star Power/Whammy/button.
  - Accelerometer: auto-detect chip at I2C pair (`ADXL345 found ✓`), `Capture level`
    (guitar flat) then `Capture tilted` (neck up); compute rest/up/flat vectors like
    3DPCS (`tilt_rest_*`, `tilt_up_*`, `tilt_flat_*`), derive trigger axis + threshold;
    show angle meter and threshold slider.
  - Analog tilt sensor: pick ADC pin not used by whammy, capture rest/tilt.
- Each capture validates `positions too close together` and offers retry.

**Step 4 — Lights**
- Hardware: `LEDs: SK9822 (APA102) · data GPx · clock GPy`; auto-detect from wiring
  config or guided pin selection; layout: LEDs per fret 1/2, strum LEDs 0–8, chain
  order teaching (light one LED, ask which fret/strum position), test button
  (`LEDTEST`/`LEDPREVIEW`).
- Colours: five fret colours + strum + star power + whammy; presets
  `Polybar Classic` (green/red/yellow/blue/orange, white strum? see firmware default),
  `Midnight`, `Neon`, `Monochrome`; custom picker via compact HSV sliders/grid
  (no infinite color wheel; 10–12 swatches + hue slider) writing config bytes.
- Effects: None/Wave/Shift/Breathe/Sparkle (firmware-supported), speed, brightness
  idle/pressed; `T` tests on real guitar with live preview while navigating.
- If no LEDs wired: `Skip` sets `noFretLeds`/0 strum LEDs.

**Step 5 — Output mode**
- Big cards: `Auto (recommended)` — detects PC/console; `XInput` (Clone Hero /
  YARG on Windows/Linux/macOS); `HID Gamepad` (Steam Deck / macOS); `PS3` (GH/RB);
  `Switch`; `Fortnite Festival keyboard`; `Xbox 360`, etc scrollable.
- Explains which modes keep the config channel open; for modes without it, the app
  sets the mode and reboots, then shows how to re-enter setup (hold Plus at plug-in).
- `ENTER Set & reboot`. Confirm dialog if mode change will disconnect config.

**Step 6 — Finish**
- Summary list of configured items; `Save to guitar` if dirty; `Unplug and play`
  card with Clone Hero/YARG quick notes, default Clone Hero mapping, mode switch
  combos (`hold fret at plug-in`), and `ENTER Live test`.

### 3.3 Live Test

- Large 2D guitar upper half: five fret bars light in their colours when pressed
  (using configured LED colors), strum rocker tilts up/down, whammy bar rotates by
  live value, tilt icon leans, stick dot moves, Start/Select buttons light.
- Right column: 6 checklist items auto-tick as each is pressed; big value labels
  (`Whammy 78%`, `Tilt 12°`, `Joy 0,0`), battery not shown (YAGCC has no fuel gauge —
  don't invent one).
- `D`/Advanced toggles raw diagnostics (board, firmware, pins, ADC counts, accel
  x/y/z, raw control status hex); `R` reset checklist; stuck-input warning if a
  control is held >3 s at idle.
- Polling: status requests at ~10–15 Hz on UI thread? No — worker thread at ~25 ms
  while visible, dispatches snapshot to LVGL timer.

### 3.4 Guide screen

Short, original, scrollable checklist (paged 20 lines): Micro/Mini/Max parts,
soldering/wire checks (no cold joints, common ground, 3V3 not 5V on ADC), BOOTSEL
instructions, USB switch to HOST, attribution to Three Pieces Controllers + link to
official build guide (CC BY-NC-SA 4.0), no copied diagrams or long text.

---

## 4. Architecture

C++17, LVGL 9.5, CMake/CPack (CardputerZero Template lineage; layout adapted from
absorb-zero). No third-party UI framework. Dependencies: LVGL, fmt (already in CPZ
shared deps), libusb-1.0, POSIX threads/files. Optional zlib not needed.

```
fretforge/
├── CMakeLists.txt / CMakePresets.json / cmake/cm0-package.cmake
├── app-builder.json / PUBLISH.md / LICENSE (GPL-3.0) / NOTICE (YAGCC + deps)
├── assets/
│   ├── firmware/           (yagcc-pico2.uf2, yagcc-pico2_w.uf2, yagcc-pico.uf2,
│   │                        yagcc-pico_w.uf2, nuke-rp2350/2040.uf2 + checksums +
│   │                        UPSTREAM-YAGCC-SOURCE.txt / source archive)
│   ├── fonts/ (Montserrat sizes from template), images/ (icon, glyphs)
│   └── scripts/ (screenshot/headless helpers)
├── src/
│   ├── model/              DeviceState, BoardInfo, InputSnapshot, GuitarConfig,
│   │                       CalibrationState, LedLayout, WizardProgress, Gear
│   ├── protocol/
│   │   ├── uf2.{h,cpp}            UF2 block parser/validator (family, addresses)
│   │   ├── picoboot.{h,cpp}       PICOBOOT command encoder/executor (transport-agnostic)
│   │   ├── yagcc_protocol.{h,cpp} request/response codecs, config/status/ext structs
│   │   ├── pin_detector.{h,cpp}   port of YAGCC PinDetector
│   │   ├── whammy_calibrator.{h,cpp}
│   │   └── tilt_calibrator.{h,cpp}
│   ├── platform/
│   │   ├── usb_transport.h        interface: list(), open(), control_in/out, bulk_*,
│   │   ├── usb_libusb.{h,cpp}     libusb-1.0 implementation + hotplug polling
│   │   ├── device_service.{h,cpp} worker thread: state machine, flashes, polling
│   │   ├── storage.{h,cpp}        XDG data dir, backup JSON, settings
│   │   ├── logger.{h,cpp}         rotating log in ~/.local/share/fretforge/log
│   │   └── clock.{h,cpp}
│   ├── app/
│   │   ├── app.{h,cpp}            LVGL init, router, global state, tick timer
│   │   └── router.{h,cpp}         screen stack, back/exit handling, long-Esc
│   ├── view/
│   │   ├── theme.{h,cpp}          colours, fonts, metrics
│   │   ├── shell.{h,cpp}          TitleBar, HintBar, StatusBadge, StepRail
│   │   ├── widgets/               FocusList, Card, MeterBar, GuitarGlyph2D,
│   │   │                          ProgressOverlay, ConfirmationDialog, ColorPicker
│   │   └── screens/               home_screen, flash_screen, inputs_screen,
│   │                              calibrate_screen, lights_screen, mode_screen,
│   │                              finish_screen, live_screen, advanced_screen,
│   │                              guide_screen, about_screen
│   └── main.cpp
├── tests/                  host unit tests + protocol golden vectors
└── tools/                  mock device responder, host probe script, screenshot tool
```

### 4.1 Threading & data flow

- **UI thread**: LVGL timer tick + input; reads immutable `SharedState` snapshot
  (mutex-protected `AppState`: device state, live snapshot, config copy, progress).
- **DeviceService worker thread** (condition-variable loop, ~4–10 ms cadence):
  - hotplug poll every 300 ms (libusb device list; cheap; also `udevadm` not needed);
  - state machine transitions, PICOBOOT flash sequence, config transfers, status
    polling at 20 ms when connected, 200 ms when idle; emits events to UI via a
    thread-safe queue drained by an LVGL timer (never touch LVGL from worker).
- All USB framing/encoding/decoding in `protocol/` is pure (no libusb types) →
  unit-testable on x86 with the mock transport.
- Flash: read UF2 file fully into memory (≤ 1 MB), validate blocks; PICOBOOT
  sequence: open interface, `EXIT_XIP`, erase 4 KiB sectors covering addresses,
  write 256-byte pages, read-back verify (optional), `REBOOT` (reset), close, wait
  for controller enumeration. Progress events `{stage, done, total}` throttled to
  50 ms. Timeouts per command (2 s) and overall guard; never leave device half-
  erased silently — if write fails show "Flash failed — re-run with BOOTSEL".

### 4.2 Device state machine

```
DISCONNECTED
   │ hotplug: VID 2e8a bootrom (RP2040/RP2350)       │ hotplug: YAGCC controller (1209:0001-4 / x360)
   ▼                                                 ▼
BOOTROM_DETECTED ──flash──▶ FLASHING ──verify──▶ REBOOTING ──▶ CONTROLLER_DETECTED
   │ cancel/error                                    │ timeout/unplug
   ▼                                                 ▼
ERROR_RECOVERABLE (replug/BOOTSEL instructions)   ERROR_RECOVERABLE
CONTROLLER_DETECTED ──INFO+STATUS ok──▶ READY ──SAVE/SETCFG──▶ SAVING ──▶ READY
   │ official 3DPCS VID 2e8a:1178 or 1209:0001 (HID) → UNSUPPORTED_FIRMWARE card
   │ unknown VID/PID → IGNORED (listed in diagnostics)
   │ unplug → DISCONNECTED (cancel in-flight)
```

### 4.3 Protocol port scope (YAGCC v0.58)

Implement only what v1 needs, with byte-exact codecs matching
`YAGCC/web/js/protocol.js` + `firmware/src/config.h`:

- Enumeration: VID `0x1209`, PIDs `0x0001..0x0004` (modes), plus Xbox 360 mode ids
  `1430:4748`, `1bad:0002`; also detect official 3DPCS `2e8a:1178` / `1209:0001`
  to show the unsupported-firmware card. Bootrom `2e8a` PICOBOOT interface.
- Interface 1 (class 0xFF) vendor control transfers (`bmRequestType` vendor /
  recipient interface, `wIndex = 1`):
  `INFO 0x30` (16 B: version/board/…), `STATUS 0x31` (64 or 42 B: live buttons,
  press counters, ADC[3], tilt/accel, etc — port `parseStatus`), `GETCFG 0x32`
  (`CFG_SIZE` bytes) / `SETCFG 0x33`, `SAVE 0x34`, `DEFAULTS 0x35`,
  `REBOOT 0x36` (wValue 0 or 1 BOOTSEL), `SETMODE 0x37`, `LEDTEST 0x38`,
  `LEDPREVIEW 0x3C`, `GETEXT 0x3D` / `SETEXT 0x3E` (512 B extension page; LED
  layout/effects/light settings live partly here — port the subset used by the
  Lights screen; preserve unknown bytes round-trip).
- Config struct: serialize/parse all fields; preserve fields we don't edit
  (read-modify-write full struct) so flashing/configuring doesn't clobber values
  set elsewhere. Golden fixtures: capture real `GETCFG`/`GETEXT` dumps from a Pico 2
  in Phase 0 and store as test vectors; compare against YAGCC `protocol.js` output.
- Pin detection, whammy calibration, tilt logic: port from `YAGCC/web/js/detect.js`
  and `protocol.js` helpers, including their test expectations; add tests for
  press-twice window, shared pin conflicts, ADC channel selection, range validation
  (positions too close), LED chain order.

### 4.4 Persistence & errors

- App data `/home/<user>/.local/share/fretforge/`: backups (`backup-<date>.json`),
  logs, optional user UF2 imports; no secrets.
- Never auto-write config changes without `SAVE` at step completion; keep undo back
  to last-read config on step cancel.
- Error strings are plain user language with the next action (`Flip the C2/HUB
  switch to HOST and replug`, `Hold BOOTSEL while plugging the USB cable`, `This
  guitar is running official 3DPCS firmware — reflash YAGCC to use FretForge`).
- APPLaunch lifecycle: clean exit on long Esc, release libusb handles, join worker
  thread within 500 ms; handle SIGINT/SIGTERM to exit cleanly (APPLaunch sends
  SIGINT on long Home).
- USB hot-unplug anywhere: cancel operations, keep UI on Home with reconnect prompt.

---

## 5. Packaging, permissions, and shipping

- Debian package via absorb-zero's `cmake/cm0-package.cmake` pattern:
  `/usr/bin/fretforge`, assets under `/usr/share/fretforge/`, desktop entry in
  `/usr/share/APPLaunch/applications/fretforge.desktop` (`Name=FretForge`,
  `Exec=/usr/bin/fretforge`, `Terminal=false`, `Icon=/usr/share/fretforge/images/icon.png`
  or APPLaunch-relative rule confirmed during packaging), icon 256×256 PNG.
- **udev rule** installed by deb postinst (`/etc/udev/rules.d/70-fretforge.rules`):
  - `SUBSYSTEM=="usb", ATTRS{idVendor}=="1209", ATTRS{idProduct}=="0001", TAG+="uaccess", MODE="0666"` (repeat 0002–0004)
  - `ATTRS{idVendor}=="2e8a"`, `1430`, `1bad` equivalent rules; `SUBSYSTEM=="hidraw"` for 1209:0001..4 if needed.
  - `postinst`: `udevadm control --reload-rules && udevadm trigger`; document manual
    rule for dev installs. No root needed at runtime.
  - Must handle absence of `systemd-hwdb`/uaccess: `MODE="0666"` covers it.
- `app-builder.json`: title "FretForge", summary ≤ 80 chars, categories Utility/Tools,
  license GPL-3.0, maintainer, permissions flags, 4 clean 320×170 store screenshots
  generated headlessly (Home, Inputs wizard, Live Test, Lights/Finish).
- `PUBLISH.md` filled from template; store publish only on Forest's explicit ask.
- `NOTICE`/`LICENSES/`: GPL-3.0 full text (app + YAGCC firmware source pointer),
  BSD-3 Pico SDK, MIT Pico-PIO-USB, Raspberry Pi BTstack license, LVGL/fmt notices.

---

## 6. Testing & verification strategy

1. **Host unit tests (x86_64, CTest/plain runner like absorb-zero)**:
   - UF2 parser: valid RP2040/RP2350 families, truncated/empty/out-of-range/foreign chip.
   - PICOBOOT command encoding against documented command IDs; timeout/error paths.
   - YAGCC codecs: golden fixtures from Phase 0 hardware dumps + YAGCC JS outputs
     for INFO/STATUS/GETCFG/GETEXT; round-trip serialize; version/board mapping.
   - PinDetector, WhammyCalibrator, tilt calibration math: table-driven cases ported
     from YAGCC logic (press counts, ambiguous pins, sweep zones, too-close positions).
   - State machine transitions with a **MockTransport** (scripted device responses,
     simulated flash delay, unplug events).
2. **Headless UI tests / screenshots**: run LVGL screens via the project's
   headless/screenshot harness at 320×170; assert layout/state snapshots; no text
   clipping; keyboard navigation scripted (tab/focus order, Esc semantics).
3. **Real device verification on FogoPuter** (Phase 0 and each milestone):
   - `cpz-doctor`, stop `APPLaunch.service` for direct runs, launch with
     `HOME=/home/fogo`, screenshots to `docs/evidence/`.
   - Pico 2 hardware tests: BOOTSEL detect, nuke+flash, flash error recovery
     (unplug midway), controller detect, live inputs (press each control), whammy
     sweep calibration, tilt capture, LED preview + LED layout, mode switch +
     reboot, SAVE persists across power cycle, backup/restore.
   - APPLaunch launch/return/forced-quit test after installing `.deb`.
   - Soak: 10-minute live screen (CPU/RSS flat), unplug/replug 20× stability.
4. **Compatibility matrix** (documented results): Pico 2, Pico 2 W (wired; BT out of
   scope), Pico/Pico W (wired), Polybar Micro/Mini/Max wiring with/without whammy,
   tilt switch vs ADXL345, with/without LEDs, XInput vs HID on Clone Hero / YARG
   (game-side verification minimal: enumerate as gamepad on a Linux PC / Deck).
