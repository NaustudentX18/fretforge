# FretForge — Implementation Plan (2026-12-15)

Execution plan for `DESIGN.md`, `SETTINGS-BLUEPRINT.md`, `UX-BLUEPRINT.md`.
Build may start on the confirmed decisions in `docs/DECISIONS.md` and
`docs/HARDWARE-PROFILE.md`. Confirmed target: DIY handwired Pico 2 (non-W), 5
frets, 2 strum, 2 Start/Select, GY-291 ADXL345 on GP0/GP1, no whammy, no LEDs,
no joystick/click; YAGCC v0.58; FretForge GPL-3.0; personal/private. See
`docs/BUILD-HANDOVER.md` for the build-ready handover. Working directory: `~/Work/projects/fretforge` (git repo initialized,
nothing committed yet).

Rules of engagement: never commit/push/publish without being asked; do not
redistribute 3DPCS firmware; keep GPL-3.0 compliance for YAGCC-derived code and
firmware; verify every phase on FogoPuter before moving on.

---

## Phase 0 — Decisions and hardware/protocol spike (gate)

**Goal:** remove every unknown that could invalidate the architecture.

1. **Hardware & scope confirmed (2026-12-15)** — see `docs/HARDWARE-PROFILE.md`:
   DIY handwired build, Pico 2 (RP2350 non-W), 5 frets + 2 strum + 2 Start/Select
   micro switches (Select→Star, Start→Plus), red USB-C breakout to Pico 2 USB,
   GY-291 ADXL345 on I2C0 SDA=GP0/SCL=GP1 (3V3+GND), no whammy/LEDs/joystick.
   Firmware: YAGCC v0.58 on Pico 2 (open, GPL-3.0); 3DPCS only unsupported
   notice. App `FretForge` GPL-3.0, personal/private. No decisions blocking.
2. **Host probe on the sleeper first (no CPZ changes yet)**
   - Connect a Pico 2 in BOOTSEL to the sleeper over USB; `lsusb` shows `2e8a:...`
     PICOBOOT + `RPI-RP2`; write a throwaway Python/pyusb probe (reuse `picotool`
     if installed, or document PICOBOOT command sequence from `picotool` source)
     to flash `YAGCC/web/downloads/yagcc-pico2.uf2`, verify controller enumerates
     as `1209:0001`/… and `INFO`(0x30)/`STATUS`(0x31)/`GETCFG`(0x32) return data.
   - If no Pico 2 is at hand yet: use `PCS_MOCK`? No — YAGCC has no mock; write a
     minimal Python responder test using the protocol structs, and mark hardware
     gate explicitly pending.
3. **CPZ host-mode test (read-only + one flash test, then restore)**
   - With USB switch in HOST mode, plug the Pico 2 (BOOTSEL) into USB-A; verify
     `lsusb` sees bootrom, `/dev/bus/usb/001` permissions, USB power.
   - Test libusb open + PICOBOOT flash from a small probe (run via SSH with
     `APPLaunch` running? stop APPLaunch only if using framebuffer; USB test doesn't
     need display). Install a temporary udev rule only if needed; record exact
     steps and permissions for the real deb postinst.
4. **Capture protocol fixtures**
   - On Forest's DIY build (Pico 2 + 5 frets + 2 strum + 2 Start/Select + GY-291
     ADXL345 on GP0/GP1), capture INFO, STATUS, GETCFG, GETEXT, and responses to
     SETCFG/SAVE/SETMODE; LED PREVIEW/whammy fixtures can come from a breadboard
     later if needed. Save under `tests/fixtures/` with sha256.
   - Verify `yagcc-pico2.uf2` sha256 and record the upstream YAGCC commit/tag
     (v0.58 / current `main` commit), copy firmware sources or record exact source
     archive URL for GPL compliance.
   - Measure real input behaviour on Forest's build: button press counters on
     `STATUS` for the 9 wired controls; GY-291 ADXL345 detection at GP0/GP1,
     axis/sign for level vs neck-up tilt capture; no whammy/LED/joystick paths.
5. **Check `cpz-doctor`** and confirm toolchain readiness (`cpz-cmake`, sysroot,
   ccache, LVGL 9.5, fmt).
6. **Pin YAGCC source + UF2s**: record exact commit/tag, copy `yagcc-pico2.uf2`,
   `yagcc-pico2_w.uf2`, `yagcc-pico.uf2`, `yagcc-pico_w.uf2`, nuke UF2s, YAGCC
   source archive + notices/sha256 into `assets/firmware/`; verify `protocol.js`
   structs against `config.h`/`ext_config.h` (note STATUS extended to 96 bytes).

**Exit gate:** written decision record (`docs/DECISIONS.md`) answering open
questions 1–7 in `RESEARCH.md`; at least one Pico 2 flashed from CPZ (or a clearly
documented blocker with a testable mock fallback); fixtures + YAGCC source pin
recorded. Do not continue to Phase 2 without this gate.

---

## Phase 1 — Scaffold, theme, shell, mock transport

**Goal:** a runnable LVGL app skeleton with navigation and tests, no USB yet.

1. Create project from CardputerZero Template/absorb-zero structure:
   - `CMakeLists.txt`, `CMakePresets.json` (`linux-x86-64`, `cp0-cross`,
     `cp0-cross-deb`), use `cpz-cmake` (ccache + shared LVGL/fmt), BSP sysroot,
     no NEON asm flags.
   - `src/config/lv_conf.h` matching absorb-zero (320×170, Montserrat 10/12/14,
     CJK fonts optional later).
   - `app-builder.json`, `LICENSE` (GPL-3.0), `PUBLISH.md` (from skill template),
     `cmake/cm0-package.cmake`, desktop entry template.
   - Host test runner (`tests/`, `scripts/run-tests.sh`), headless screenshot
     helper (`scripts/make-screenshots.sh`) modeled on absorb-zero.
2. Implement `view/theme`, `app/router`, `view/shell`:
   - Title bar (back indicator, title, USB/device badge, step counter), hint bar
     with keycaps, long-Esc exit with clean shutdown, F/X/Z/C + Enter navigation,
     number keys `4–8` action bar convention.
   - FocusList widget (only adds new rows to LVGL group — remember threatmatrix
     lesson), Card, MeterBar, ConfirmationDialog.
3. Build Home + static wizard shell screens with placeholder data and a
   `MockTransport` that simulates DISCONNECTED/BOOTROM/CONTROLLER states.
4. Verify: host build + tests green; SDL/headless render at 320×170 with no
   clipping (screenshot review); run under Xvfb/direct simulator; cross-build
   AArch64 binary with `cpz-cmake`; `file`/`readelf` check ARM64.

**Exit gate:** all screens reachable via keyboard from Home and back; tests pass;
cross-build produces arm64 binary; screenshots at 320×170 exist.

---

## Phase 2 — UF2 + PICOBOOT flashing + USB permissions

**Goal:** FretForge can flash a blank Pico 2 from CPZ to a YAGCC controller.

1. `protocol/uf2`: parse/validate 512-byte blocks (magic family check RP2040 0xE48BFF56 /
   RP2350 0xE48BFF59, target addr range, chunk payload size, count); expose
   metadata (chip family, size, addresses). Unit tests: valid pico2 UF2, nuke UF2,
   wrong family, truncated, empty, out-of-range.
2. `platform/usb_libusb`: device enumeration, open/claim interface, control/bulk
   transfers, hotplug poll; permission error mapping (`EACCES` → actionable text).
3. `protocol/picoboot`: implement PICOBOOT sequence (port/borrow from
   `picotool` BSD-3: command IDs, `EXIT_XIP`, `FLASH_ERASE` 4 KiB sectors,
   `FLASH_WRITE` 256 B pages, `REBOOT`/reset, optional verify). Timeouts and error
   mapping (`progress` events per stage/percent; cancel before erase only).
4. `platform/device_service`: worker thread; bootrom detection (VID 2e8a PICOBOOT
   interface), auto-select `pico2`/`pico2_w`/`pico`/`pico_w` UF2 by chip/board;
   flash → wait for controller enumeration (`1209:0001..4`).
5. Bundle firmware under `assets/firmware/` with checksums + GPL source pointer;
   optional MSD fallback: instructions screen + `udisksctl`/mount guidance (if
   PICOBOOT flame fails on a hub, show fallback).
6. Udev rule in packaging (`70-fretforge.rules`: VID 1209 PIDs 0001–0004, 2e8a,
   1430, 1bad, hidraw equivalents), `postinst`/`prerm` reload; also document dev
   manual rule.
7. Flash screen UI: board/image card, progress overlay (`Erasing / Writing /
   Verifying / Rebooting`), success/error cards, "nuke first" toggle.
8. Hardware verification: nuke + flash Pico 2 from CPZ USB-A; unplug mid-write
   recovery; re-run flash over existing YAGCC; permissions from APPLaunch user.

**Exit gate:** Pico 2 in BOOTSEL flashed end-to-end from Cardputer Zero with
progress; controller enumerates after reboot; error paths tested; host tests green.

---

## Phase 3 — YAGCC protocol, device state machine, Live Test

**Goal:** connect to a configured guitar, show real live inputs, save/read configs.

1. `protocol/yagcc_protocol`: port byte layouts from `YAGCC/web/js/protocol.js` +
   `firmware/src/config.h`:
   - constants (VID/PIDs/modes/boards/functions), `INFO`, `STATUS` (buttons/counts/
     ADC/tilt/accel/raw), `CFG` struct + `EXT` 512-byte page (encode/decode,
     read-modify-write preserving unknown fields), `parse/serialize` helpers.
   - Add golden tests from Phase 0 fixtures and cross-check vectors generated from
     the JS (`node` one-off script in `tools/` or captured JSON).
2. Device service states: CONTROLLER_DETECTED → READY; INFO/STATUS polling at
   20 ms while visible; unplug/replug; firmware-version compatibility check;
   detect and surface official 3DPCS devices (`2e8a:1178`, HID `1209:0001`) as
   `UNSUPPORTED_FIRMWARE` with clear explanation + optional reflash prompt.
3. Live Test screen: 2D guitar glyph (frets, strum, whammy, tilt, stick, Start/
   Select), checklist auto-tick, value labels, diagnostics toggle (`D`) showing raw
   bytes/fields, stuck-input warning; UI updates from worker snapshots via LVGL
   timer; CPU/RAM check.
4. Advanced screen skeleton: Save, Defaults, Reboot, Reboot to BOOTSEL; backup JSON
   export/import (stored in app data dir, no network).
5. Hardware verification on FogoPuter + Pico 2: all controls reflect live state;
   hotplug at 20×; APPLaunch launch/exit; no UI freeze while polling.

**Exit gate:** live dashboard verified on real hardware (screenshots); disconnect
and reconnect reliable; host tests + UI headless checks green.

---

## Phase 4 — Guided input mapping and calibration

**Goal:** the "configure all inputs" wizard works from a fresh/blank config.

1. `protocol/pin_detector`: port YAGCC `PinDetector` (press-twice within window,
   exclude used pins, ambiguous/used result) + tests from YAGCC semantics.
2. `protocol/whammy_calibrator`: port ADC sweep calibrator (largest swing channel,
   min/max, rest/full, direction/invert, progress zones) + tests.
3. `protocol/tilt_calibrator`: port capture logic for tilt switch polarity, analog
   tilt sensor, I2C accelerometer (level/tilted vectors, axis with largest delta,
   threshold, sanity "positions too close"); auto-detect ADXL345 (and other
   supported chips if easy) via I2C pair config; write corresponding config/EXT
   bytes.
4. Inputs screen: control tiles + 2D guitar highlight, guided "Map all" flow,
   skip/clear, pin display; live press counter from STATUS; write pins via SETCFG;
   save on step completion.
5. Calibration screen: whammy meter + sweep prompt; tilt wizard (switch / accel /
   analog / skip); joystick/dpad mapping if present; validation errors with retry.
6. Config save/undo semantics: on step cancel revert to last saved config; `SAVE`
   to flash; verify persistence across unplug/power cycle.
7. Hardware verification on Forest's DIY build: map all 5 frets + 2 strum +
   Start/Select (Select→Star, Start→Plus); whammy flow auto-skips (no Hall
   sensor); ADXL345 on GP0/GP1 level/tilted capture saves and triggers Star
   Power; re-run from defaults; tests green. Joystick/stick/whammy/LED flows are
   code-path-tested only until those parts exist.

**Exit gate:** from blank config, FretForge maps and calibrates every input on a
Pico 2 and the guitar reports correctly to the host after save + replug.

---

## Phase 5 — Lights, output mode, finish flow

**Goal:** complete the 6-step wizard with LEDs, mode, and handoff to game.

1. Lights screen + hub (capability-aware: on Forest's build show `No LEDs fitted — Skip` in wizard and `Not fitted` rows in hub; full editor code path remains for wired LEDs): LED hardware setup (type/sk9822, data/clock pins, layout
   frets/strum, chain-order teaching using `LEDTEST`/`LEDPREVIEW`), curated v1
   themes/animations/press reactions/star glow, per-input colors, effects/speed/
   brightness, live preview on hardware while browsing, sleep timer (v1.1), skip/
   no-LED path.
2. Modes screen: mode cards + descriptions (Auto, XInput, HID, PS3, Switch,
   keyboard, Xbox 360 if present), `SETMODE` + `REBOOT`; explain config channel
   availability and re-entry combos; confirm dialog.
3. Finish screen: summary of all sections, save state, done card with Clone Hero /
   YARG quick notes, default mapping and mode-at-plug-in combos; "Go to Live test".
4. Home dashboard completion checklist wired to actual config state (not just
   wizard progress) so returning users can revisit any step.
5. Backup/restore UI polish; reset-to-defaults confirmation.
6. Hardware verification: SK9822 chain test + colors + effects on real guitar;
   mode switch XInput/HID enumerated in Clone Hero/YARG on a Linux host/Steam Deck;
   save survives power cycle.

**Exit gate:** full wizard from blank Pico 2 to game-ready guitar verified on
hardware; all 6 steps in screenshots; no known blocking bugs.

---

## Phase 6 — Polish, help, packaging, store assets

**Goal:** ship-quality app, package, and documentation.

1. Visual polish against `docs/UX-BLUEPRINT.md` §2–§4 and QA checklist §6:
   consistent cards/typography, 2 px focus ring, 120–180 ms transitions, reduced-
   motion support, loading/empty/error states, no clipped text at 320×170 (check
   every screen), original SVG → 256 PNG icon, APPLaunch desktop entry; onboarding
   tour (3 cards) + contextual H help sheets.
2. Help/Guide screen (original wording; Polybar attribution + CC BY-NC-SA link;
   YAGCC GPL notice/links), About screen (versions, licenses, device info).
3. Error/edge audit: USB switch in C2 (no device), cable power-only, permission
   denied, wrong firmware, stale 3DPCS device, unplug during save/flash, app exit
   during flash (cancel safely), long device names (30 char limit per YAGCC),
   rapid focus/Enter.
4. Logging + in-app diagnostics; no secrets; log rotation.
5. Packaging: `.deb` build via `cpack`, inspect `dpkg-deb -info/-contents`, verify
   `ldd`, install on FogoPuter with `sudo apt install --reinstall`, APPLaunch
   registration, launch/exit, return-to-launcher.
6. Store assets: four 320×170 clean screenshots (Home, Inputs, Live Test, Lights),
   `app-builder.json` metadata, `PUBLISH.md` updated with package path/version;
   do not run `cpz-publish` unless Forest asks.
7. Full verification pass:
   - Host: unit tests + UI headless; `cpz-doctor`.
   - Device: full test matrix (Pico 2, Pico 2 W wired, Pico/Pico W; with/without
     whammy/tilt/LEDs), soak 10 min live screen, unplug/replug 20×, flash failure
     recovery, persistence across power cycle; screenshots in `docs/evidence/`.

**Exit gate:** `.deb` installed and working from APPLaunch on FogoPuter; all
tests/evidence recorded in `docs/DEVICE-NOTES.md`; package ready for Forest's
review; publish only on explicit instruction.

---

## Risk register

| Risk | Impact | Mitigation |
|---|---|---|
| PICOBOOT via CPZ's internal USB hub unreliable / power issues | Blocks flashing | Phase 0 test; fallback to RPI-RP2 MSD copy; if hub issue, document USB-C1 port / powered hub / external path and keep manual drag-drop option. |
| YAGCC protocol/config layout mismatch with firmware v0.58 | Broken config/LEDs | Read exact `protocol.js` + `config.h` at pinned commit; capture real fixtures; preserve unknown bytes; version gate + clear error on mismatch. |
| Polybar hardware differs from assumptions (Hall whammy ADC scaling, joystick analog vs digital, Start/Select mapping, LED pins) | Setup fails on real guitar | Phase 0 hardware verification; YAGCC any-pin wizard avoids pinout dependency; test with breadboard fallback; document pin discoveries. |
| Licensing: GPL-3.0 obligations, 3DPCS/Polybar names | Legal/ store rejection | Ship GPL-3.0 source + notices; include YAGCC source/version; neutral branding for store; no 3DPCS firmware redistribution; original guide wording. |
| udev permissions break under APPLaunch/user context | Device not found in app | Install udev rule in deb, test via APPLaunch; fallback in-app instruction with one-line command; handle EACCES message. |
| LVGL UI clutter/readability at 320×170 | Poor UX | Screen-by-screen headless screenshot review; keep ≤ 5 visible rows; Montserrat 10/12/14; hint bar shortcuts. |
| APPLaunch/long-running thread exit hangs | Launcher kill / stuck fb | Clean shutdown on long Esc/SIGINT; join worker with timeout; close libusb; test forced quit and re-entry. |
| Firmware update later changes protocol | Regression | Pin YAGCC commit; include version compatibility check in INFO; bundle known firmware; document how to bump. |
| Scope creep (3DPCS protocol, mods, wireless, 3D design) | Never ships | Explicit non-goals in DESIGN §1; phases gate; Forest approval needed to change scope. |

---

## Immediate next session checklist

1. Read `README.md`, `docs/RESEARCH.md`, `docs/DESIGN.md`, `docs/PLAN.md`; answer
   Phase 0 questions 1–5 (hardware inventory, Pico 2 vs 3DPCS choice, name).
2. On approval, execute Phase 0: download/verify YAGCC v0.58 UF2s + source archive,
   test PICOBOOT on CPZ with a Pico 2, capture protocol fixtures, write
   `docs/DECISIONS.md`.
3. Then Phase 1 scaffold in `~/Work/projects/fretforge` (copy template/absorb-zero
   patterns; `cpz-cmake`).
4. Keep all code/docs uncommitted until Forest says commit; never run
   `cpz-publish` unless asked.
