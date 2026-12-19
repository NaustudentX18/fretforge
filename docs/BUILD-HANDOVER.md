# FretForge — Build-Ready Handover (2026-12-15)

This session produced research + design + plan only. **No code written yet.**
This handover records working defaults so the next session can start building
immediately, plus the small list of things only Forest can answer/hardware-test.

Project: `~/Work/projects/fretforge` (git repo initialized, docs uncommitted).
Working title **FretForge**, GPL-3.0, package slug `fretforge`.

---

## 1. Confirmed decisions (locked 2026-12-15) — nothing blocking build

Forest answered all Phase 0 questions; full hardware detail is in
`docs/HARDWARE-PROFILE.md` and `docs/DECISIONS.md`.

- **Hardware:** custom **DIY handwired** build — 5× Kailh/Cali fret switches,
  2× Cherry MX strum switches, 2× Start/Select micro switches (Select → Star
  Power, Start → Plus / Start), red USB-C breakout wired to Pico 2 USB lines;
  **Pico 2 (RP2350, non-W)**; **no whammy**; **GY-291 ADXL345** on **I2C0:
  SDA=GP0, SCL=GP1, 3V3+GND**; **no SK9822 LEDs**; **no joystick + click**.
- **Firmware:** YAGCC v0.58 on Pico 2 (`yagcc-pico2.uf2`, GPL-3.0). Official
  3DPCS firmware = unsupported notice only.
- **App:** `FretForge`, slug `fretforge`, GPL-3.0.
- **Distribution:** personal/private on FogoPuter; never publish without ask.

Only remaining physical prerequisite: plug this Pico 2 into CPZ USB-A for the
Phase 0 hardware verification (flash, map 9 buttons, ADXL345 detection/capture).
All non-hardware work (scaffold, protocol codecs, UI shell, tests) can start now.

**v1 hardware-verified scope for this build:** flash → 9 digital input map →
ADXL345 tilt capture/acts-as/threshold → modes (XInput/Auto/HID/PS3/Switch/
Keyboard presets, XInput subtype, star D-pad left, boot-fret shortcuts) → Feel
(debounce, shared strum, strum guard; whammy rows hidden when absent) → Guitar
(name, info, save, backups, reset/reboot) → Live Test (guitar + tilt + checklist)
→ Diagnostics. Whammy/LED/stick sections are capability-aware "Not fitted —
Skip / Add later"; full support stays in code behind detection and is v1.1 for
hardware verification. Tilt → Star Power is the default mapping; no tilt switch.

---

## 2. Read order for the next session

1. `README.md` (this project)
2. `docs/RESEARCH.md` — evidence & constraints (esp. §2 Pico 2 finding, §4 CPZ host mode, §5 licenses)
3. `docs/DESIGN.md` — architecture, state machine, protocol port scope
4. `docs/SETTINGS-BLUEPRINT.md` — every YAGCC setting mapped to UI & priority
5. `docs/UX-BLUEPRINT.md` — visual system, keyboard map, screen specs, QA checklist
6. `docs/PLAN.md` — phases 0–6 gates and risk register
7. `~/.agents/cpz/HANDOVER.md` top section + `skill://cardputer-zero-application` + `skill://cardputer-zero`

---

## 3. Build defaults & technical decisions

- **Firmware:** YAGCC v0.58 (pin exact commit in Phase 0; repo clone currently
  at `/tmp/polybar-research/YAGCC`, prebuilt UF2s in `web/downloads/`:
  `yagcc-pico2.uf2` 214 KB, `yagcc-pico2_w.uf2`, `yagcc-pico.uf2`,
  `yagcc-pico_w.uf2`, `yagcc-nuke-rp2350.uf2`, `yagcc-nuke-rp2040.uf2`).
  Bundle UF2s + GPL source archive/notices in `assets/firmware/` (Phase 0).
- **App stack:** C++17, LVGL 9.5, CMake + CPack, built with `cpz-cmake` (shared
  sysroot `~/.local/share/cpz/sdk`, ccache, LVGL/fmt pins, **no NEON asm**).
  Structure copied/adapted from `~/Work/projects/absorb-zero` (presets, package,
  tests, screenshots) and `~/Work/projects/cardputerzero-template` (MVVM).
- **USB:** libusb-1.0 (already on FogoPuter: 1.0.28, `-dev` too). Udev rule
  `70-fretforge.rules` installed by deb postinst: `1209` PIDs `0001–0004`, `2e8a`,
  `1430`, `1bad`, plus hidraw equivalents; `TAG+="uaccess", MODE="0666"`.
- **Flashing:** parse UF2 locally + libusb PICOBOOT (`EXIT_XIP`, `FLASH_ERASE`,
  `FLASH_WRITE`, `REBOOT`; reference `raspberrypi/picotool` BSD-3); mount/copy
  to `RPI-RP2` as fallback/manual instruction. Bundle `yagcc-nuke-rp2350.uf2`
  for optional erase-first.
- **ADXL345 I2C pins:** `accelSda = 0` (GP0), `accelScl = 1` (GP1); buttons must not use GP0/GP1. YAGCC auto-detects ADXL345 at 0x53/0x1D; capture level/tilted picks the axis; `tilt_pin = PIN_NONE`, `whammy_ch = PIN_NONE`, no LEDs/strum LEDs, all `pin_ext`/stick `PIN_NONE`.
- **Protocol:** port YAGCC `web/js/protocol.js` + `firmware/src/{config.h,
  ext_config.h}` byte-exact:
  - VID `0x1209`, PIDs `0x0001..0x0004` + Xbox 360 mode ids `1430:4748`,
    `1bad:0002`; vendor config interface **1**; control transfers `wIndex=1`.
  - Requests: `0x30` INFO (16 B), `0x31` STATUS (**96 B** if asking for ext
    support; bytes 55..95 map row/generic buttons/axes/stick/flags; 64/42 B
    fallback for older), `0x32` GETCFG, `0x33` SETCFG, `0x34` SAVE, `0x35`
    DEFAULTS, `0x36` REBOOT (wValue 0 / 1 BOOTSEL), `0x37` SETMODE, `0x38`
    LEDTEST, `0x3B` RUMBLE, `0x3C` LEDPREVIEW, `0x3D/0x3E` GETEXT/SETEXT.
  - Main config: 256 B `YACC` magic `0x43434159`, version 7, CRC32 over
    bytes 0..251 at 252. Ext config: 512 B `YEXT` magic `0x54584559`, version 1,
    CRC32 over 0..507 at 508. Always read-modify-write preserving unknown bytes.
  - Detect official 3DPCS firmware (`2e8a:1178` vendor bulk / older HID
    `1209:0001`) and show unsupported-firmware card with optional reflash prompt.
- **Tests:** port `tests/detect.test.mjs` concepts (PinDetector, WhammyCalibrator)
  and capture golden INFO/STATUS/GETCFG/GETEXT fixtures from a real/breadboard
  Pico 2 in Phase 0; use `firmware/tests/host_map/` as protocol behaviour reference.
- **UI:** Dark OLED "Stage Dark" tokens, Montserrat 10/12/14, title 20 px + content
  130 px + hint bar 20 px; 6-step wizard + Home dashboard + Live Test + Settings
  hub (Guitar/Inputs/Feel/Lights/Modes/App) + Guide + Advanced; full keyboard
  model F/X/Z/C, Enter, short/long Esc, keys 4–8 actions, H help, Tab sections.
  All details in `docs/UX-BLUEPRINT.md`; settings mapping in
  `docs/SETTINGS-BLUEPRINT.md`.
- **v1 scope from settings blueprint (capability-aware; primary verified target is the DIY build in `HARDWARE-PROFILE.md`):** wizard core + settings hub with:
  device name, save/dirty state, reset defaults, backups (whole), inputs remap,
  more controls/stick (if present), debounce/strum/whammy deadzone+smoothing,
  tilt switch type/settle/acts-as, tilt calibration, LED hardware/layout/order
  wizard, brightness, curated themes/animations/press/starc glow, mode cards +
  XInput subtype/star-dpad + boot-fret shortcuts + keyboard presets. v1.1:
  curve graph, full animation lists, star/whammy effects, filters, rumble,
  overdrive LEDs, sleep timer, section restore, local named profiles, screen
  brightness, ZH/JA i18n. v2: full per-mode map editor, extra LED zones/chains,
  console ports, Bluetooth pairing, console auth.
- **Device verification:** FogoPuter `ssh fogo@FogoPuter` (resolve by MAC
  `f0:40:af:90:71:42`, never remembered IP). Only framebuffer `/dev/fb0`
  (`panel-mipi-dbid`). Stop `APPLaunch.service` before manual launch; restart
  after. `cpz-doctor` (no `--device` unless live probe asked). Device is already
  in USB HOST mode (Genesys hub + USB LAN + ALFA seen). Udev rule needed for
  `/dev/bus/usb` access. Never run `cpz-publish` unless Forest asks.
- **Licensing:** app GPL-3.0 (YAGCC-derived); bundle YAGCC source/notices +
  third-party notices (Pico SDK BSD-3, TinyUSB MIT, BTstack license, Pico-PIO-USB
  MIT, LVGL/fmt). No 3DPCS binaries/firmware/assets. Guide copy original with
  CC BY-NC-SA 4.0 attribution to Three Pieces Controllers.
- **Reference materials:** extracted 3DPCS AppImage/assets in
  `/data/research/polybar-3dpcs/` (research only); YAGCC clone at
  `/tmp/polybar-research/YAGCC`; Console-Compatibility at
  `/tmp/polybar-research/Console-Compatibility`; CPZ hub `~/.agents/cpz`.

---

## 4. First build session — exact starting tasks

1. `cpz-doctor`; re-read docs above. Create `docs/DECISIONS.md` recording the
   defaults above plus any Forest answers.
2. Clone/record YAGCC at pinned commit into `third_party/yagcc` or fetch source
   archive; copy UF2s + `NOTICE`/licenses into `assets/firmware/`; record sha256s.
3. Scaffold `~/Work/projects/fretforge` from `absorb-zero` + template:
   - `CMakeLists.txt`, `CMakePresets.json` (`linux-x86-64`, `linux-x86-64-rel`,
     `cp0-cross`, `cp0-cross-rel`, `cp0-cross-deb`), `src/config/lv_conf.h`,
     `app-builder.json`, `PUBLISH.md`, `LICENSE` (GPL-3.0), `NOTICE`,
     `cmake/cm0-package.cmake`, desktop entry template, `tests/` + runner,
     screenshot script.
   - `view/theme`, `app/router`, `view/shell` (TitleBar, HintBar, StepDots),
     `FocusList`, `Card`, `ConfirmDialog`, `Toast`.
   - Home + Settings hub + wizard shell screens with MockTransport; keyboard
     navigation + long-Esc exit + SIGINT handler.
4. Protocol/transport Phase 2/3 in parallel where host-testable:
   - `protocol/uf2`, `protocol/picoboot` (unit tests),
   - `protocol/yagcc_protocol` structs + tests (capture fixtures if hardware),
   - `platform/usb_libusb` + `device_service` worker thread state machine.
5. Build host: `cmake --preset linux-x86-64 && cmake --build --preset linux-x86-64-rel -j$(nproc)`;
   run tests; cross-build `cpz-cmake`; file/readelf arm64 check.
6. Hardware Phase 0 gate on Forest's DIY build: plug Pico 2 into CPZ USB-A,
   flash `yagcc-pico2.uf2`, capture INFO/STATUS/GETCFG/GETEXT fixtures, map the 9
   wired controls via press-twice, verify `accelSda=0/accelScl=1` finds the
   GY-291 ADXL345 and run level/tilted capture for Star Power, set XInput and
   verify on a host; skip whammy/LED/joystick flows; write evidence +
   `docs/DEVICE-NOTES.md`.
7. Never commit/push/publish without Forest asking (uncommitted docs already in
   the repo).

---

## 5. Phase exit gates (from PLAN.md, expanded)

- **Phase 0:** defaults/decision record written; YAGCC source+UF2 pinned; Pico 2
  flashed from CPZ USB-A (or clearly documented blocker + mock fixtures);
  protocol fixtures captured.
- **Phase 1:** Home + Settings + wizard shell navigate keyboard-only; host build +
  tests green; arm64 cross-build succeeds; 320×170 screenshots rendered.
- **Phase 2:** blank Pico 2 flashed end-to-end on CPZ with progress & recovery.
- **Phase 3:** YAGCC controller connects; Live Test shows real inputs; diagnostics;
  unplug/replug stable; CPU/RAM budget met.
- **Phase 4:** blank config → maps all inputs + calibrates whammy/tilt; settings
  hub core rows edit/save/persist across power cycle.
- **Phase 5:** LED setup/preview/theme/effects, mode switch, finish flow, backups;
  full wizard verified on real hardware; settings hub feature-complete for v1.
- **Phase 6:** UX/QA checklist passes every screen; `.deb` installed on FogoPuter
  via APPLaunch; 4 clean 320×170 store screenshots + icon + PUBLISH.md; all
  evidence in `docs/DEVICE-NOTES.md`; package ready for Forest review.
