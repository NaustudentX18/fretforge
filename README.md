# FretForge — Polybar guitar workshop for Cardputer Zero

Native LVGL 9.5 app for the M5Stack Cardputer Zero (320×170, 46-key) that takes a
DIY / Polybar-style Clone Hero guitar from a blank Raspberry Pi Pico 2 to ready:

- flash open-source **YAGCC 0.58** firmware from the CPZ USB-A host port (PICOBOOT),
  Pico 2 or Pico 2 W, with the image's size and SHA-256 shown before you write,
- map every control with guided press-and-release discovery,
- calibrate a GY-291 **ADXL345** tilt sensor on I2C0 (GP0 SDA / GP1 SCL),
- set LED colors/effects when a strip is fitted (skipped cleanly when not),
- pick a **target preset** (Clone Hero / YARG / Stage Tour, Fortnite Festival, HID,
  PS3 GH, Xbox 360, Auto), a **light preset** (Polybar Classic, Guitar Hero
  Classic, Rock Band, Neon, Stealth, Mono White) or a **wiring preset** in one tap,
- test every input live and tune debounce, tilt, whammy and LED settings,
- save local backups, restore them, view diagnostics and re-flash.

**Landing page:** https://naustudentx18.github.io/fretforge/
**Source:** https://github.com/NaustudentX18/fretforge

Status: **v0.2.1** — host tests pass, desktop + aarch64 builds and the Debian
package are produced, 25 320×170 screens are rendered from the real LVGL app, and
the PICOBOOT flasher is audited byte-for-byte against upstream `picotool`.
Bundled firmware is the verified official YAGCC v0.58 site build (see `NOTICE`).
v0.2.1 fixes controller detection live on a Cardputer Zero: a YAGCC 0.58 Pico 2
guitar enumerated over USB and the app showed it READY (see
[`docs/DEVICE-NOTES.md`](docs/DEVICE-NOTES.md)). Physical PICOBOOT flashing,
press-twice GPIO mapping and ADXL345 capture have **not** yet been exercised —
see `docs/DEVICE-NOTES.md`.

## Install on Cardputer Zero

```bash
# from the workspace
scp dist/FretForge_0.2.1_rev1_arm64.deb fogo@fogoputer:/tmp/
ssh fogo@fogoputer 'sudo dpkg -i /tmp/FretForge_0.2.1_rev1_arm64.deb'
```

The package installs:

- `/usr/bin/fretforge`
- `/usr/share/APPLaunch/applications/fretforge.desktop` (APPLaunch entry)
- `/usr/share/APPLaunch/share/images/fretforge.png`
- `/usr/share/fretforge/firmware/{yagcc-pico2.uf2,yagcc-pico2_w.uf2,YAGCC-LICENSE-GPL-3.0.txt}` and licenses
- `/usr/lib/udev/rules.d/70-fretforge.rules` (usb/hidraw access for YAGCC,
  RP2040/RP2350 BOOTSEL, Xbox 360 and 3DPCS device IDs)

After install, restart APPLaunch if the entry is not shown:

```bash
systemctl --user restart APPLaunch.service
```

For manual framebuffer tests, stop `APPLaunch.service` first (it holds `/dev/fb0`):

```bash
systemctl --user stop APPLaunch.service
FRETFORGE_DEMO=ready FRETFORGE_VIEW=home \
  FRETFORGE_SCREENSHOT=/tmp/ff_home.png /usr/bin/fretforge
systemctl --user start APPLaunch.service
```

## First setup walkthrough (6 steps)

Put the Pico 2 in **BOOTSEL** and plug it into the CPZ USB-A port with the
right-side USB switch set to **HOST**.

1. **Flash** — detects `2e8a:000f` (RP2350 BOOTSEL), validates the bundled
   RP2350 YAGCC UF2, asks for confirmation, writes via PICOBOOT
   (EXIT_XIP / FLASH_ERASE / FLASH_WRITE / REBOOT) and waits for the YAGCC
   controller. A Pico already running YAGCC can continue or re-flash after
   entering BOOTSEL. `3DPCS` firmware (`2e8a:1178`) is rejected with an
   explanation and a mock-device option. Z/C switches between the Pico 2 and
   Pico 2 W images; the board family is auto-selected once the controller is
   seen.
2. **Inputs** — press and release each of the 9 controls once. Each captured
   pin is saved immediately. GP0/GP1 are reserved for the ADXL345 I2C bus;
   duplicate pins show a conflict and wait for release before retrying.
   ENTER skips, Backspace clears the current pin, ESC returns.
3. **Tilt** — with the ADXL345 on GP0/GP1, keeps the guitar level for ~1 s and
   then tilted neck-up for ~1 s. FretForge picks the axis with the largest
   delta, sets min/max, invert and a 35% trigger acting as Star Power. Too
   little movement or a missing sensor shows an error with retry/skip.
4. **Lights** — with no addressable strip configured (`rgb_enabled` off or
   no data pin) the step explains and skips. With LEDs fitted: preset fret
   colors and idle/press effects/brightness.
5. **Modes** — choose the default USB output (XInput, PS3 GH/RB, HID, Switch,
   keyboard, Xbox variants, Auto, PS4/PS5). Saved to flash; reconnect/reboot
   applies it.
6. **Finish** — summary card with Inputs x/9, tilt source and LED status, then
   Live test, Reboot or Home.

`Wizard 2/6` inputs overview, every settings row and every list auto-save to
the controller (`SETCFG + SETEXT + SAVE`).

## One-tap presets

Settings → **Target presets** / **Light presets** / **Wiring presets**:

| Target preset | USB mode | XInput type |
|---|---|---|
| Clone Hero / YARG / Stage Tour (PC) | XInput | Guitar Hero |
| Fortnite Festival (Keyboard) | Keyboard | — |
| Generic HID gamepad (PC) | HID | — |
| PS3 Guitar Hero | PS3 GH | — |
| Xbox 360 guitar (RedOctane / Harmonix) | Xbox 360 | — |
| Auto detect | Auto | — |

Light presets: **Polybar Classic**, **Guitar Hero Classic**, **Rock Band**,
**Neon**, **Stealth**, **Mono White** — each writes firmware-native v7 fret
colors, Star Power colour/effect and fret/strum idle + press zones.

Wiring presets: **DIY handwired Pico 2** (frets GP6–GP10, strum GP11/GP12,
Star GP13, Plus GP14, ADXL345 GP0/GP1, no whammy/LEDs) and **Polybar USK
(Whammy + LEDs)** (same buttons + whammy ADC0 + WS2812 on GP22). Wiring presets
ask for confirmation because they overwrite all pins.

## Controls

| Key | Action |
|---|---|
| `F` / `X`, arrow up/down | Move / choose |
| `Z` / `C`, arrow left/right | Adjust stepper/cycle/toggle or page |
| `Enter` / Space | Open, save, confirm, activate |
| `Esc` short | Back / cancel / close help or dialog |
| `Esc` held (0.7 s) | Quit app |
| `H` | Help overlay for the current screen |
| `Tab` | Switch Colors/Effects in Wizard Lights |
| `1`-`6` | Jump to a Settings group |
| `Fn+J` (PrintScreen/SysRq) | Save 320×170 PNG to `~/Pictures/Screenshots/` |

In dialogs: Left/Right or `Z/C` toggles Cancel/Confirm, Enter activates, Esc
cancels.

## Screens

- **Welcome tour** (3 cards, skippable) and **Home** dashboard: connection state,
  controller name/firmware/board/mode, setup progress bar, Live test, continue
  setup, Settings, Guide, Advanced.
- **Live test**: original fret/strum/Star/Plus/tilt glyph plus USB mode, held
  controls, tilt percentage/STAR and live ADXL345 X/Y/Z readings.
- **Settings** (six groups, every change saved and refreshes the controller):
  - **Guitar**: device name text editor (25 ASCII chars), USB mode, board,
    firmware, Target presets, Backups, Save now, Restore defaults.
  - **Inputs**: Map inputs shortcut, Wiring presets, 9 pin cycles (GP0/1
    reserved), whammy channel/invert, Star=D-pad-left, tilt switch pin.
  - **Feel**: debounce mode/time, strum guard, combined strum, whammy
    smoothing/deadzone, tilt sensor source/acts as/threshold/invert, tilt
    switch acts as; with Show advanced options: accel gravity gate, median,
    low-pass, idle sleep.
  - **Lights**: Light presets, enable, data pin, LED type, color order, APA102
    clock pin, fret LED count, strum LEDs, brightness, five fret colors, star
    color/effect, star press flash.
  - **Modes**: Target presets, USB mode, XInput subtype, five boot-fret mode
    shortcuts.
  - **App**: color-blind G/R/Y/B/O labels, advanced options toggle, replay
    welcome tour, Guide, About, reset app settings.
- **Guide** (4 pages): DIY wiring pinout, BOOTSEL flash steps, USB mode cheat
  sheet, troubleshooting.
- **Advanced**: Diagnostics, Reflash firmware, Reboot to BOOTSEL, Restore
  defaults, Reconnect/rescan, advanced options toggle, About.
- **Diagnostics** (3 pages): device/USB state, live status/mask/save flags/
  accel/tilt, config/ext summary.
- **Backups**: save local JSON snapshots and restore them with confirmation.
- **About**: version, GPL-3.0, YAGCC and hardware reference credits.
- **Dialogs, toasts and help overlay** are drawn above every screen and are
  included in screenshots.

The DIY target (`docs/HARDWARE-PROFILE.md`) is 5 frets GP6–GP10, strum
GP11/GP12, Select/Star GP13, Start/Plus GP14, ADXL345 on GP0/GP1, no whammy, no
LEDs, no joystick. Those defaults come from the mock/demo config and the wiring
preset; real maps are discovered in the Inputs wizard.

## Screenshots

25 rendered 320×170 views of the real LVGL screens live in `screenshots/`
(regenerate with `scripts/screenshot-views.sh`). The landing page uses the best
of them in `site/img/`.

## Build

Requirements: CMake ≥ 3.24, GCC/G++, SDL2 (desktop), libpng, FreeType, zlib,
libusb-1.0, and for host screenshots `xvfb-run` (optional `xdotool` for smoke
tests). The cross build uses `cpz-cmake` and the shared BSP sysroot
`~/.local/share/cpz/sdk`; the cached LVGL source
`~/.local/share/cpz/lvgl` avoids network fetches.

```bash
# Desktop window / screenshots (Debug)
cmake --preset linux-x86-64
cmake --build --preset linux-x86-64

# Desktop Release
cmake --preset linux-x86-64-rel
cmake --build --preset linux-x86-64-rel

# CPZ aarch64 Release + Debian package
cpz-cmake --preset cp0-cross && cpz-cmake --build --preset cp0-cross-rel
cpack --preset cp0-cross-deb
# -> dist/FretForge_0.2.1_rev1_arm64.deb

# Host logic tests (protocol, UF2 pin, keymap, presets, sha256)
scripts/run-tests.sh

# 25 screenshots into screenshots/ (320x170)
scripts/screenshot-views.sh
```

Test hooks used for mock screenshots/smoke tests (not user-facing):
`FRETFORGE_DEMO=ready|bootrom|disconnected|unsupported`,
`FRETFORGE_DEMO_STATE`, `FRETFORGE_VIEW` (`presets_target`, `presets_lights`,
`presets_wiring` included), `FRETFORGE_SCREENSHOT`,
`FRETFORGE_DEMO_PRESS=green,red,...`, `FRETFORGE_DEMO_TILT=1`,
`FRETFORGE_DEMO_TILT_AFTER_MS=1900`.

## Firmware pin

Bundled images in `assets/firmware/` are the official YAGCC v0.58 **site
builds** (`cr4zysh4rk.github.io/YAGCC/downloads/`), pinned by sha256 in `NOTICE`
and asserted by `tests/test_protocol.cpp` — if someone drops a stale UF2 back
in, the test fails. The repo's `web/downloads/` folder can lag the deployed
site (it was 214,016 B at v0.52 while the site build was 224,768 B), so always
fetch from the site and check `firmware.json` for the current version.

To bump YAGCC: download `yagcc-pico2.uf2` and `yagcc-pico2_w.uf2` from the site,
replace `assets/firmware/`, update the sha256 lines in `NOTICE` and the
assertion in `tests/test_protocol.cpp`, then rebuild.

## Tree

```
src/
  app/       app shell, router/state, overlay dialogs/help/toast, device service
  core/      YAGCC protocol codecs, CRC32, UF2 parser, presets, SHA-256, pin/tilt helpers
  platform/  evdev input, PNG screenshot, PICOBOOT flasher, libusb wrapper,
             firmware catalogue, local settings/JSON backups
  ui/        theme, MenuList, GuitarView, all screens
assets/firmware/  bundled YAGCC v0.58 Pico 2 / Pico 2 W UF2s + GPL-3.0 text
cmake/       CMake presets support: package rules, desktop entry, CPZ toolchain
scripts/     run-tests.sh, screenshot-views.sh
screenshots/ rendered 320x170 views from scripts/screenshot-views.sh
site/        landing page (GitHub Pages source)
tests/       host protocol, keymap and preset tests
udev/        70-fretforge.rules
docs/        research/design/plan, hardware profile, device notes
```

## Known limitations / not done

- Physical Pico 2 BOOTSEL flashing, real button mapping and ADXL345 captures
  remain to be verified with the guitar plugged into Cardputer Zero (needs the
  hardware); the compiled device binary runs, renders and navigates on a CPZ
  framebuffer, and the desktop/mock path is covered by tests and screenshots.
- Console modes (PS3/Switch/PS4/PS5/Xbox One/Wii/OG Xbox) hide YAGCC's USB
  config interface by design: to return to FretForge setup, unplug the USB and
  hold Plus (the Start switch) while plugging back in for a one-boot XInput
  setup session.
- Whammy calibration sweep, joystick/extra-control mapping, Bluetooth
  controls, keyboard key-by-key binding editor and LED chain-order teaching
  are not in v0.2; core whammy/tilt/LED parameters are editable in Settings.
- Only the dark "Stage Dark" theme and English UI are implemented; built-in
  LVGL fonts are ASCII-only; the UI uses ASCII separators.
- No Application Store metadata (`app-builder.json`/PUBLISH workflow) yet —
  see `PUBLISH.md` for the prepared record.

## Licensing / credits

FretForge is GPL-3.0 (see `LICENSE`, `NOTICE`). YAGCC 0.58 UF2s are bundled
unmodified under GPL-3.0 (c) Cr4zySh4rk. Hardware references: Polybar System
by Three Pieces Controllers (guide links/reference only, CC BY-NC-SA 4.0).
Not affiliated with M5Stack, Three Pieces or the YAGCC author. See `NOTICE`
and `docs/RESEARCH.md` for the full research trail and earlier planning docs.
