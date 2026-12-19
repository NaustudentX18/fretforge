# FretForge — Research Report (2026-12-15)

Research-only phase. No application code written yet. This document records what was
verified, what was inferred, and what is still open. Every claim below names its
source (official docs, an inspected binary, the live Cardputer Zero, or a repo).

Working title: **FretForge** — Polybar guitar workshop for Cardputer Zero
(`fretforge`, GPL-3.0 planned; name is open for Forest).

---

## 1. What "Polybar" is

**The Polybar System** (Three Pieces Controllers / roadsidebomb) is a 3D-printable,
modular guitar controller system for Clone Hero, YARG, Fortnite Festival and Rock
Band / Guitar Hero games.

### 1.1 Hardware variants and inputs

From the official Polybar build guide PDF (MakerWorld, 2025-07-26, 41 pages) and
threepieces.net:

| Part | Details |
|---|---|
| Variants | Polybar **Micro** (no frame), **Mini**, **Max** (with frame, headstock, optional whammy). Extensions and frames: Airbourne, Diablo, Maverick, Nomad, Offset, Pioneer, Renegade, Vampire, Wizard. |
| Main board | One Raspberry Pi Pico per guitar (official guide: Pico, **Pico W optional for wireless**). Guide warning: use genuine Pi Pico W only; clone wireless chips are incompatible with the official config tool and Santroller. |
| Fret board | 5 frets (Kailh Choc or MX Cherry hot-swap), optional **SK9822 LEDs** per fret. PCB or hand-wire. Micro uses a 9-pin fret-to-strum header. |
| Strum board | Strum bar (two switches: up/down), Start + Select tactile buttons, joystick (Kailh Box Navy joystick switch or MX switch; click/4-way), optional SK9822 LEDs, ball **tilt switch**, optional **ADXL345 accelerometer**, optional **OH49E linear Hall sensor + 5× 20×5×2 magnets** (whammy), TP4056 charger + 1000 mAh LiPo + slide switch (wireless builds), piezo/battery? No fuel gauge in parts list. |
| Fret/shape | PCB Gerbers published (Fret boards: MicroChocFret, MicroMXFret, Mini-MaxChocFret, Mini-MaxMXFret; Strum boards: MicroPicoStrum, Mini-MaxPicoStrum, MicroKBStrum, Mini-MaxKBStrum). Guide notes KB2040 also works, Pico is optimal. |
| Assembly guide sections | Parts list, strum/fret PCB, frame/headstock/whammy assembly, **Programming & Configuring** (p.41). |

### 1.2 Firmware / configurator history (important)

- The 2025 official build guide's Programming page tells builders to download
  official presets from the Polybar Discord and use **Sanjay900's Santroller
  firmware tool** ("the easiest way to customize your controller": import setups,
  LED colors, button mapping, shortcuts, save your own).
- By late 2026 the official ecosystem moved to **3DPCS Controller Tool** ("3DPCS
  Controller Tool and its firmware are written by 3D Printed Controller Systems and
  aren't based on any other configurator", README v0.7.4, 2026-12-11), with its own
  firmware, mod/pack system and a separate Windows-only **Polybar Studio** app for
  3D-print artwork/color design.
- The original `roadsidebomb/Polybar-System` GitHub repo now returns 404
  (gitdiagram.com has a cached file tree with Gerber links, but the repo is not
  fetchable). The build guide and project files remain available through
  threepieces.net downloads (Printables / MakerWorld links + OneDrive PDFs).

### 1.3 Licensing of the hardware project

- Polybar build guide PDF: **CC BY-NC-SA 4.0** ("source-available", not open source;
  commercial reproduction/replication strictly prohibited; remixes allowed under
  the same terms; attribution to Three Pieces Controllers).
- 3DPCS Controller Tool + installed firmware: **proprietary, all rights reserved**
  ("personal, non-commercial use with our controllers and projects, or with
  controllers you built yourself from our published designs"; "not meant to be a
  sold app"; provided as-is). No permission to redistribute the tool or firmware.
- 3DPCS Console-Compatibility mod: LGPL-2.1-or-later (mod), BSD-3-Clause (ExCrypt),
  MIT (mod build tools) — open source, with a public mod API (`pcs_mod.h`,
  `mod-dev/`, `linkbus.py`).
- Santroller firmware and Santroller Configurator 2: **GPL-3.0**.
- YAGCC firmware + web configurator: **GPL-3.0**.

---

## 2. Official 3DPCS Controller Tool — inspected artifact evidence

Downloaded and inspected for interoperability research (not run with hardware):

- AppImage `3DPCS-Controller-Tool-Linux.AppImage` v0.7.4, 88 MB, sha256
  `caa546deca1409dada06f667f964e300ad1278f234e4e4eb3987f65c842ef099`
  (extracted to `/data/research/polybar-3dpcs/`).
- Windows build `3DPCS-Controller-Tool-Windows.exe` v0.7.4 (16 MB) inspected for
  comparison.
- Rust binary `usr/bin/pcs-tool`: Tauri 2.12.3 + Svelte 5 + three.js/replicad/
  Clipper; Rust backend with `nusb 0.2.7`; `ed25519-dalek`; 167 embedded frontend
  assets extracted with brotli (14 MB, `assets/index-MpFY5ELF.js` etc); source
  paths in panic strings: `src-tauri/src/{modules.rs,packs.rs,studio.rs,updater.rs,
  btpair.rs,tray.rs,...}`, `crates/pcs-device/src/picoboot.rs`.

### 2.1 Feature inventory (from extracted UI/JS and Rust strings)

- Controller discovery over USB (and Bluetooth for wireless Polylink/BT models).
- **Firmware install / update / erase**: `flash_module`, `flash_file`,
  `flash_foreign_file`, `erase_controller`, `uf2_info`, `flash-progress` events;
  UF2 validation ("not a UF2 file", "UF2 is for a different chip (family …),
  not RP2040"; "UF2 writes outside flash at …"; "UF2 is empty"); PICOBOOT flash
  flow ("boot ROM rejected command", "verify failed", "flash contents differ
  from the image") and a stalling/timeout recovery ("The board didn't come back in
  update mode. Unplug it, hold its BOOT button and plug it back in").
- **Live controller view**: `input_state` polled every 25 ms (4 ms over BLE) and
  rendered as buttons, axes, whammy, tilt, joystick, LEDs; a snapshot includes
  buttons, flags, 16-bit axis values and LED frame.
- **Calibration**: whammy (rest/full capture, fitted/calibrated flags), tilt
  (rest/up/flat vectors for accelerometer; `tilt_calibrated`), joystick range,
  pedal; explicit capture steps in UI strings ("Hold it like you play", "About
  halfway between playing and straight up", "Tilt the guitar").
- **Config schema**: device/or module supplies a JSON-like schema (groups →
  fields with id/label/type/offset/size/min/max/step/options/visible_if/help/
  signed; ranges/toggles/selects/colors) and a byte blob; app reads `config_get`,
  writes `config_set`, live previews `config_preview`; saves with timeout/retry
  and revert-on-failure.
- **LED palettes & effects**: per-input idle/pressed colors, zones, effects 0–4
  (None/Wave/Shift/Breathe/Sparkle), speed 1–10, brightness idle/pressed 0–100,
  whammy motion, palette library categories (Classics/Cool/Warm/Neon/Soft),
  5 palette slots, palette packs, live LED preview on hardware.
- **Profiles**: add / switch / delete / rename / move / change (ops 1–6), per-profile
  settings and mods, profile picker via holding Start 3 s + strum on controller.
- **Output mode & region**: automatic console detection, XInput/gamepad/HID/keyboard/
  PS3/PS4/PS5/Xbox/etc (strings), region selection (board-specific models).
- **Mods & packs**: `.3dpack` packs (manifest schema seen in Console-Compatibility
  repo; mods `.pcsmod` with relocation table, API 0.5, flash mod area 636 KiB,
  44 KiB RAM, max 8 mods, developer installs toggle, catalog from GitHub branch
  `packs/catalog.json`), signed/verified handling.
- **Wireless/Bluetooth**: pairing, forget pairings, wireless debug log, RSSI stats,
  console auth passthrough (Polylink).
- **Polybar design studio built into the same app**: print setup, 3MF/ZIP export,
  paint/remix pages; not relevant to a 320×170 controller-setup app.
- **Mock devices**: `PCS_MOCK` env var exists.

### 2.2 USB identity, protocol clues, and the Pico 2 finding

From Rust strings and embedded udev rule:

```
# 3DPCS controllers (config interface) and the RP2040 boot ROM: let the logged-in user talk to them without root.
# Our ID is 2e8a:1178 (Raspberry Pi's vendor ID, covered whole below with the boot ROM); 1209:0001 is older firmware.
SUBSYSTEM=="usb", ATTRS{idVendor}=="1209", ATTRS{idProduct}=="0001", TAG+="uaccess", MODE="0666"
SUBSYSTEM=="usb", ATTRS{idVendor}=="2e8a", TAG+="uaccess", MODE="0666"
SUBSYSTEM=="hidraw", ATTRS{idVendor}=="1209", ATTRS{idProduct}=="0001", TAG+="uaccess", MODE="0666"
SUBSYSTEM=="hidraw", ATTRS{idVendor}=="2e8a", ATTRS{idProduct}=="1178", TAG+="uaccess", MODE="0666"
```

- New firmware exposes a **vendor config interface** (bulk endpoints; errors
  "config interface has no bulk endpoints", "Read/write failed", "request too
  large for the device", "device does not know this command (firmware too old?)",
  "bad length", "bad argument", "device busy", "settings are for a different
  firmware version", "device sent a truncated settings reply", "short config
  reply", "mod settings too big"). Older firmware was HID (1209:0001, hidraw).
- Boot ROM flashing uses **PICOBOOT** (`crates/pcs-device/src/picoboot.rs`;
  strings "boot ROM has PICOBOOT disabled", "PICOBOOT interface has no bulk
  endpoints", "RPI-RP2", "INFO_UF2.TXT", "PCS.UF2", "PCS Erase"). It waits for
  the RPI-RP2 drive / update mode, erases, writes, verifies, restarts.
- **Pico 2 is not supported by 3DPCS v0.7.4**: the Linux and Windows binaries
  contain zero occurrences of `RP2350` / `2350`; the UF2 validator's error text is
  `UF2 is for a different chip (family <id>), not RP2040`. Only RP2040 Pico /
  Pico W (plus official wireless notice for Pico W / Pico 2 W in third-party
  BTstack license text, which is just a license file). Treat Pico 2 support as
  **absent** in the official tool/firmware, to be re-checked only if 3DPCS ships a
  newer build.

### 2.3 Firmware availability (open issue)

- The downloaded Linux AppImage and Windows exe contain the generated module
  registry JSON (`modules: hammeron/monoboard/phunkwii/polybar/polylink/
  polypedal/riffstick`, cores `guitar/adapter/dongle`, reserved names) but **no
  firmware images or full module definitions were found in the payload**
  (strings `PCS_MODULES_DIR`, "module not installed in this tool", "This copy of
  the tool has no firmware packed in"). Module metadata is compressed/embedded
  inside the binary or delivered by the official release build; firmware for the
  official controller tool is not published as a downloadable UF2 in the GitHub
  release assets (assets are app binaries + installer script only).
- Because the tool/firmware are all-rights-reserved, **do not redistribute 3DPCS
  firmware**. If support for official 3DPCS controllers is required, the legal path
  is to drive firmware the user already installed, ask 3DPCS for permission, or
  import a user-provided UF2. The official config protocol would also need
  reverse-engineering from `pcs-tool` and/or USB capture.

---

## 3. Pre-existing open projects worth reusing or learning from

| Project | License | What it gives us | Relevance / use |
|---|---|---|---|
| **YAGCC** (Cr4zySh4rk/YAGCC, v0.58, updated 2026-11-25) | GPL-3.0 | Firmware for Pico, Pico W, **Pico 2**, Pico 2 W and RP2040 clones; prebuilt UF2s in repo (`web/downloads/yagcc-pico2.uf2` 214 KB, nuke UF2s); browser configurator using **WebUSB vendor control requests**; any-pin press-twice mapping; whammy sweep calibrator; tilt switch + analog + I2C accelerometer (ADXL345, LIS3DH, SC7A20, LIS3DSH, MPU-6050); WS2812/SK6812/APA102/SK9822 LED layouts/effects; modes (XInput, Xbox 360, PS3, Switch, HID, keyboard, Auto); Bluetooth LE; idle sleep; backup/restore JSON; host-side JS tests. | **Primary firmware + protocol foundation for FretForge v1 on Pico 2.** Its protocol (VID 0x1209 PIDs 0x0001–0x0004 + X360 ids; config interface 1; vendor requests `0x30` INFO, `0x31` STATUS, `0x32` GETCFG, `0x33` SETCFG, `0x34` SAVE, `0x35` DEFAULTS, `0x36` REBOOT(BOOTSEL), `0x37` SETMODE, `0x38` LEDTEST, `0x3B` RUMBLE, `0x3C` LEDPREVIEW, `0x3D/0x3E` GETEXT/SETEXT) is fully readable in `web/js/protocol.js`, `usb.js`, `firmware/src/config.h`, `vreq_ids.h`. Its guided setup flow is almost exactly Forest's requested flow. No Polybar-specific preset and no battery gauge (README: "No Battery service: the guitar can't measure its battery"). GPL-3.0 means a CPZ configurator porting its protocol/code must be GPL-3.0 with source + notices. |
| **Santroller** (Santroller/Santroller + SantrollerConfigurator2) | GPL-3.0 | Mature guitar-platform firmware for Pico 1/2; working wiring guides; huge console-mode matrix; Configurator 2 web/Tauri app; profile/shortcut/LED features; Pico SDK build. | Fallback / v2 firmware backend; official Polybar 2025 guide pointed to Santroller. Heavier codebase and protocol than YAGCC; same GPL-3.0 constraints. |
| **3DPCS Controller Tool** | Proprietary | UX benchmark + feature inventory above; shows exact user expectations (flash, live view, calibration, palettes, profiles). | Design reference only. Do not copy code/assets/firmware; PC-only Tauri app cannot run on CPZ (no WebView/large RAM). |
| **3DPCS Console-Compatibility** | LGPL/MIT | Public mod API (`pcs_mod.h`), `.3dpack` manifest schema, linkbus I2C protocol, mod relocation format, host simulator (`modsim.py`). | Not needed for v1; useful if mods ever become a goal; shows 3DPCS pack conventions. |
| **GP2040-CE** | Open source (MIT/GPL mix) | Pico gamepad firmware + WebUSB/HID web configurator patterns; flash nuke; settings/preview UI conventions. | Reference for configurator UX and UF2 flashing patterns; not guitar-specific. |
| **OpenDeck** | Open source | Web configurator for Pico/Pico 2 MIDI controllers; config schema-driven UI. | Schema-driven settings UI pattern; not guitar-specific. |
| **picotool** (raspberrypi/picotool) | BSD-3-Clause | PICOBOOT implementation + UF2 parser for RP2040/RP2350. | Reference / possible bundled CLI for PICOBOOT flashing (`picotool load -f ...`), or port its PICOBOOT command sequences to libusb. |
| **libusb / nusb** | LGPL-2.1 / Apache-2.0-MIT | Userspace USB access on Linux via `/dev/bus/usb`. CPZ already has `libusb-1.0-0` and `-dev` 1.0.28 installed (`dpkg -l`, pid `libusb`); device has `/dev/bus/usb/001`. | Preferred transport for both PICOBOOT and config interface. udev rule required for non-root access (same rule style as 3DPCS). |
| **CardputerZero Template** | MIT | MVVM LVGL 9.5 / CMake / cpack / desktop entry / simulator baseline. | Start FretForge from Template/absorb-zero structure. |
| **absorb-zero (ShelfCast)** | GPL-3.0 | Production CPZ LVGL app: CMake presets (`linux-x86-64`, `cp0-cross`), host tests, headless 320×170 screenshot generator, `app-builder.json`, `cmake/cm0-package.cmake`, `PUBLISH.md`, 29-group settings UI, theme tokens, async worker patterns. | Primary layout/build/packaging reference. |
| **threatmatrix** | local | Complex CPZ app patterns: FocusList bug lessons, ProcessRunner/root helpers, titlebar/capabilities, device verification with uinput helper, soak tests. | Reference for focus/input handling and device verification workflow. |
| **riff-zero** | local | CPZ guitar/rhythm app design language and keyboard control model (`4 5 6 7 8` frets, F/X/Z/C arrows, pixel rhythm aesthetic). | Visual/keyboard ergonomics reference for a guitar-themed app. |
| **Polybar Studio** (3DPCS) | Proprietary | Windows-only 3D print/color design (Paint build → Bambu Studio project). | Out of scope; confirms name collision — avoid naming our app "Polybar Studio". |

---

## 4. Cardputer Zero feasibility (live evidence)

Probed FogoPuter read-only over SSH on 2026-12-15
(`ssh fogo@FogoPuter`, host `Linux FogoPuter 6.18.39+rpt-rpi-v8 aarch64`, Debian 13):

- **USB host mode is already active**: `lsusb` shows
  `1d6b:0002 root hub` → `05e3:0610 Genesys Logic hub` with `0fe6:9900 USB LAN`
  and `0bda:0811 Realtek 8812AU` attached. This matches M5Stack docs: the physical
  C2/HUB switch in **Host mode** routes the CM0 USB port to the internal hub, giving
  **USB-A, USB-C1 and HAT-P0/P1** plus USB Ethernet.
- **Kernel support present**: `/lib/modules/$(uname -r)/kernel/drivers/usb/storage`
  exists (usb-storage/ums modules present); `/dev/bus/usb/001` exists;
  `libusb-1.0-0:arm64 2:1.0.28-1`, `libusb-1.0-0-dev`, `python3-usb` installed.
- **Power**: CPZ docs say the 5 V output on Grove/EXT is off by default
  (`Settings > ExtPort`), but the internal hub's USB-A port is how existing USB
  devices (Wi-Fi adapter, USB Ethernet) are already powered in host mode. Still
  verify a Pico 2 in BOOTSEL draws/enumerates reliably on the USB-A port.
- **Display/UI**: 320×170 panel, only `/dev/fb0` = `panel-mipi-dbid` on FogoPuter
  (AGENTS.md overrides older skill text); APPLaunch is a user service holding
  `/dev/fb0`; stop it for direct visual tests. LVGL 9.5 C++17 CMake via `cpz-cmake`,
  BSP sysroot `~/.local/share/cpz/sdk`, host cross `aarch64-linux-gnu-gcc` 16, **no
  NEON draw asm**. 512 MB RAM, 1 GHz quad A53 → USB polling and file work must run
  off the UI thread; 2D LVGL geometry only (no WebView, no three.js).
- **Keyboard**: 46-key evdev matrix; F/X/Z/C arrows without Fn, Enter/OK, short Esc
  back, long Esc exit; number keys `4–8` map to on-screen action bar buttons in
  CPZ app convention (can also be used as fret-test inputs in Live Test? be careful
  they drive both UI actions and test; better use dedicated keys for test).
- **Permissions**: `/dev/bus/usb` access needs a udev rule installed by the `.deb`
  postinst, modeled on 3DPCS's `70-pcs.rules` (VID 1209, 2e8a, plus 1430/1bad for
  Xbox 360 mode if needed; hidraw as well). `MODE=0666`/`uaccess` works without
  root; APPLaunch runs as the session user (`fogo`).
- **Music/audio**: ALSA ES8389 exists but there is no audio requirement for this
  app; no need to touch audio.

### 4.1 Flashing options on CPZ

1. **PICOBOOT over libusb** (recommended): Pico 2 in BOOTSEL exposes the RP2350
   boot ROM vendor interface (VID 2e8a) alongside the RPI-RP2 mass-storage drive.
   Send PICOBOOT commands (`EXIT_XIP`, `FLASH_ERASE`, `FLASH_WRITE`, `REBOOT`/reset)
   and parse UF2 locally. Fast, verifiable, no mount, matches what `picotool` and
   the official 3DPCS tool do. Udev rule grants access; no root at runtime.
2. **UF2 drag-drop fallback**: mount the `RPI-RP2` FAT volume with `udisksctl` or
   `mount` and copy the `.uf2` file. Simpler code, but needs automount permissions
   and waiting for block device + sync + unmount; still worth keeping as fallback /
   manual instructions.
3. PICOBOOT is required for the "erase controller / blank board" flow (mass storage
   cannot erase flash). Pico 2's boot ROM also supports the `PCS Erase` style
   nuke UF2; YAGCC ships `yagcc-nuke-rp2350.uf2` (11 KB) for that.

---

## 5. Legal / ethical constraints

- Do **not** redistribute 3DPCS firmware or binaries, or copy its assets/UI code.
- Porting YAGCC firmware/protocol/calibration logic means the CPZ app is a derivative
  work: ship **GPL-3.0** source, license notices, and offer corresponding source;
  bundling YAGCC UF2s requires including YAGCC's source/notice and GPL compliance.
  YAGCC's third-party licenses include Pico SDK (BSD-3), BTstack (Raspberry Pi
  license) and Pico-PIO-USB (MIT) notices — collect from repo `NOTICE`/licenses.
- Polybar hardware guides are CC BY-NC-SA 4.0: any in-app build checklist must be
  original wording/illustrations with attribution and share-alike for the guide
  content; safe path for v1 is a short original setup checklist that links to the
  official guide, not a reproduction of its diagrams.
- "Polybar" is the Three Pieces project name; for personal use fine, for Application
  Store publication consider a neutral app name and clear "for Polybar / DIY
  Santroller-compatible guitars" wording. Do not call the app "Polybar Studio"
  (existing 3DPCS product).

---

## 6. Open questions / unknowns (resolve in Phase 0)

1. **Forest's actual hardware**: which Polybar variant, which Pico board(s) —
   Pico 2 (RP2350) vs Pico W/Pico 1 (RP2040), wired vs wireless, whammy (Hall) yes/no,
   ADXL345 vs ball tilt switch, SK9822 LED chain populated?, joystick + click present,
   board revision (USK v2 / DIY PCB / handwire)?
2. **Firmware track**: YAGCC on Pico 2 (open, recommended) vs official 3DPCS firmware
   on RP2040 (proprietary, RP2040 only) vs Santroller. Decide whether v1 is YAGCC-only.
3. **Physical pinout of Polybar PCB vs YAGCC auto-detect**: YAGCC's any-pin mapping
   wizard can discover pins by pressing each control twice; verify it detects the
   Hall whammy on the right ADC pin and SK9822 LEDs (APA102 clock+data pins) on a real
   Polybar. Optional: ship a Polybar pin preset once measured.
4. **USB host power/enumeration**: confirm Pico 2 BOOTSEL enumerates through CPZ's
   internal Genesys hub on USB-A, and test PICOBOOT flashing end-to-end. Also check
   `/dev/bus/usb` permission behavior when launched from APPLaunch vs SSH.
5. **3DPCS firmware extraction/permission**: if official 3DPCS controllers must be
   supported, need permission or user-supplied firmware + a protocol RE/capture
   phase; not required for the Pico 2 path.
6. **YAGCC firmware details worth confirming on hardware**: status struct size,
   config struct sizes for firmware v0.58, LED preview behavior with SK9822, hall
   sensor ADC range, whether the joystick is analog (ADC) or 4 digital pins, and
   how Polybar's start/select map to YAGCC star/plus functions.
7. **App name and publish intent**: FretForge vs other name; personal use vs
   Application Store (affects trademark wording, license notices, screenshots).
