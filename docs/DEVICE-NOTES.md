# FretForge device notes — FogoPuter (Cardputer Zero)

Date: 2026-12-15 (build session)
Device: `fogo@fogoputer` (Tailscale; LAN MAC `f0:40:af:90:71:42` = 192.168.4.11)
Framebuffer: `/dev/fb0` driver `panel-mipi-dbid`, 320x170
OS: Linux FogoPuter 6.18.39+rpt-rpi-v8 aarch64 (Debian)
Binary: `build-cpz-deb/fretforge` — ELF 64-bit ARM aarch64 PIE, dynamically linked
to `libusb-1.0.so.0`, `libpng16.so.16`, `libfreetype.so.6`, `libz.so.1`,
`libstdc++.so.6`, `libm.so.6`, `libgcc_s.so.1`, `libc.so.6`.

## Package

- Artifact: `dist/FretForge_0.1.0_rev1_arm64.deb` (1.3 MB)
- sha256: `83f16d214445673fa86fe0decfb748919da5d1975007586d815918c0b75eb94f`
- Metadata: Package `fretforge`, Version `0.1.0-rev1`, Architecture `arm64`,
  Maintainer `Forest <forest@fretforge.local>`, Depends `libc6, libstdc++6,
  libgcc-s1, libfreetype6, libpng16-16, zlib1g, libusb-1.0-0`.
- Contents verified with `dpkg-deb -c`: `/usr/bin/fretforge`,
  `/usr/lib/udev/rules.d/70-fretforge.rules`,
  `/usr/share/APPLaunch/applications/fretforge.desktop`,
  `/usr/share/APPLaunch/share/images/fretforge.png`,
  `/usr/share/doc/fretforge/{LICENSE,NOTICE,README.md}`,
  `/usr/share/fretforge/firmware/{yagcc-pico2.uf2,yagcc-pico2_w.uf2,YAGCC-LICENSE-GPL-3.0.txt}`,
  `/usr/share/fretforge/images/fretforge.png`. No LVGL headers/libs included
  (excluded from install via `EXCLUDE_FROM_ALL`).
- Installed on device with `sudo dpkg -i /tmp/FretForge_0.1.0_rev1_arm64.deb`
  (exit 0, `dpkg -l fretforge` = `ii 0.1.0-rev1 arm64`). Postinst reloaded udev
  rules.
- Device runtime has `libfreetype.so.6`, `libpng16.so.16`, `libusb-1.0.so.0`
  (+ `libusb-1.0.so`), `libz.so.1` under `/usr/lib/aarch64-linux-gnu/`.
- APPLaunch was stopped for manual framebuffer runs and restarted afterwards:
  `systemctl --user is-active APPLaunch.service` -> `active`.

## Framebuffer runs on FogoPuter (mock/demo device)

All views were rendered with the installed `/usr/bin/fretforge` under the
device's LVGL fbdev backend (APPLaunch stopped), screenshot mode writing PNG
via LVGL snapshot:

```bash
FRETFORGE_DEMO=ready FRETFORGE_VIEW=<view> \
  FRETFORGE_SCREENSHOT=/tmp/ffdev_<view>.png /usr/bin/fretforge
```

Exit 0, ~0.38 s per view. Captured and checked: `home`, `live`, `settings`,
`settings_feel`, `inputs`, `calibrate`, `modes`, `finish`, `guide`,
`diagnostics`.

Renderer parity: device PNGs for `home` and `settings` are byte-identical to
the desktop Xvfb renders:

- `/tmp/ffdev/home.png` sha256 `548e476a5c13d12e67a159a0f1b01a768dcdc9b935bc0471fc1aa6b7092e633c`
  = desktop `home.png`
- `/tmp/ffdev/settings.png` sha256 `e1109c777ca65b64e446d90b767ccd7c74f3f18d40e4212ba88fe7f6429b0b40`
  = desktop `settings.png`

The live view on device rendered the mock pressed state (Green + Strum Up +
Star, tilt 100% STAR) and accelerometer readout correctly using the device
font stack.

## Desktop/interactive smoke coverage (Xvfb + xdotool)

- Full mock flash flow: BOOTSEL screen -> dialog Cancel/Confirm -> PICOBOOT
  progress -> demo reboot with config -> Wizard Ready screen -> Continue.
- Inputs wizard: overview -> mapping screen (skip 9) -> "All 9 controls
  mapped" -> Continue.
- Tilt wizard failure path (no movement): sampling phase A + B -> "Calibration
  failed / Positions too close" with Try Again/Skip.
- Tilt wizard success path with timed mock tilt at 1900 ms: capture level and
  tilted, axis Y chosen, range min..max, invert false, threshold 35%, saved ->
  "Tilt configured" with live 100% STAR POWER -> Lights (no LEDs) -> Modes ->
  Finish summary (`Inputs 9/9 - Tilt ADXL345 axis Y`).
- Settings: grid navigation -> detail -> device-name text editor (typing,
  backspace, Enter save -> "Riff Rig", toast overlay visible in screenshot).
- Help overlay on settings detail; long Esc (0.9 s hold) exits the process
  cleanly.
- Backups: save -> JSON row listed -> Restore dialog -> confirm -> "Backup
  restored" toast, device name restored.
- Mock switch from `FRETFORGE_DEMO=disconnected` on Flash and Live screens:
  MOCK DEVICE action brings up Ready/Live mock state.
- Guide paging and Settings group navigation verified after fixing state
  resets.

Automated logic tests: `scripts/run-tests.sh` -> `test_protocol: all tests
passed` (CRC32, main/ext config offsets and CRC, new settings accessors, INFO/
STATUS parsing, UF2 validation for RP2350 Pico 2, PinDetector edge cases).

## Navigation / keyboard input (fixed and verified on FogoPuter)

- `EvdevInput` resolves the real `tca8418c` keypad from
  `/proc/bus/input/devices`; device log after install:
  `input: opened /dev/input/event3`.
- Key translation (`src/platform/keymap.cpp`) was rebuilt against the device's
  `/usr/share/keymaps/tca8418_keypad_m5stack_keymap.map` (32-symbol codes 26,
  27, 39, ... plus standard Linux navigation/letter codes). Bare `F/X/Z/C`
  act as arrows outside text fields, while `Fn+F/X/Z/C` (`KEY_UP/DOWN/LEFT/RIGHT`),
  Enter, Esc, Tab, Backspace, Delete, SysRq and Space are also mapped.
- On-device end-to-end check used a uinput keyboard exposed via
  `FRETFORGE_INPUT_DEVICE` (same evdev code path as the built-in keypad):
  bare X/F/Z/C, Enter, Esc, SysRq screenshots; navigated Home -> Wizard
  Modes (5/6), Home -> Settings, right to Inputs, Enter -> Settings - Inputs,
  adjusted Green pin with C, and long-Esc exited cleanly. Captured PNGs proved
  focus changes and the real ARM binary handling every key. This validates the
  software path; physical key presses were not available during the session.
- Guide/mode UX: console USB modes that hide the YAGCC config interface now
  warn how to return (unplug, hold Plus/Start while plugging USB back in for a
  one-boot XInput setup session). Guide wiring is labelled suggested/example
  (any free GP2-GP22; map real pins in Inputs), not confirmed wiring.

## Flashing audit against picotool

- Audited against the upstream picotool `picoboot_connection.c` and
  `picoboot.h` sources: RP2350 BOOTSEL interface selection (`iface 1` when
  composite, 2 bulk endpoints), 32-byte command layout, 1-byte/ZLP ACK
  behaviour, `PC_EXIT_XIP`/`PC_FLASH_ERASE` 4 KiB sectors/`PC_WRITE` 256-byte
  UF2 blocks/`PC_READ` verify, `PC_REBOOT2` `{flags=0 normal, delay=500,
  param0=0, param1=0}` and `PC_EXCLUSIVE_ACCESS(1)` all match.
- Fixed a post-flash race: the wait-for-controller deadline was computed
  before the multi-second flash started; it now starts after flashing and
  forces an immediate rescan. YAGCC config interface selection now matches
  VID/PID class `FF/00/00` first (XInput pad interfaces are `FF/5D` or `FF/47`).
- Not hardware-tested: no Pico 2 was attached to FogoPuter (`lsusb` showed only
  hub, LAN, Wi-Fi). Real PICOBOOT flashing and real GPIO/ADXL345 captures remain
  to be run with the guitar plugged in.

## Not yet verified (blocked on hardware connection)

- No Pico 2 or guitar was connected to FogoPuter during this session; real
  YAGCC enumeration, real PICOBOOT flashing, pin capture on real GPIOs and
  ADXL345 I2C capture must be exercised with the hardware attached. The app is
  installed with APPLaunch active and ready for that test.
- APPLaunch entry is installed at the standard path with icon; it was not
  navigated to via the APPLaunch UI (only service restart verified).
- Physical key presses on the keypad were not available; a uinput keyboard
  on the same evdev code path was used as noted above.

## Pico 2 bring-up on the sleeper (2026-12-16, pre-soldering)

First hardware contact: bare Pico 2 (RP2350 non-W) with red USB-C breakout
wired VBUS pin 40 / GND pin 38 / D- TP2 / D+ TP3; breakout has onboard CC
pull-downs, CC1/CC2 left open.

- Initial enumeration: `2e8a:000f` "RP2350 Boot" (BOOTSEL), mass-storage
  volume `RP2350` auto-mounted at `/run/media/forest/RP2350`, serial
  `79DD3A252F20EDAC`.
- Flashed by copying the official YAGCC v0.58 site build
  (`https://cr4zysh4rk.github.io/YAGCC/downloads/yagcc-pico2.uf2`,
  224,768 B, sha256
  `c625e874aafe75417ac07c4fd4918656c902fdec249e0a9516a19f7d98607d39`)
  to the mounted volume and syncing. No nuke was needed on the blank board.
- Post-flash enumeration (YAGCC default, Auto mode on Linux):
  - USB `1209:0004`, product "YAGCC Guitar", manufacturer "YAGCC", serial
    `79DD3A252F20EDAC`
  - interface 0 HID gamepad (`hidraw0`), interface 1 vendor-specific
    "YAGCC Configuration" (no endpoints), interface 2 XSM3 security
  - `INFO` (0x30, 14 B): `YACC`, version **0.58**, board=2 (Pico 2),
    flags=0x02 (RGB supported), 23 digital pins, 3 ADC channels, 9 functions,
    mode=10 (Auto), setupSession=0
  - `STATUS` (0x31): 96 B, mask `0x007fffff`, flags=0x04, accelType=0 (none)
  - `GETCFG` (0x32): 256 B, magic `YACC`, config version 7, CRC ok; default
    state with all 9 function pins `0xFF`, whammy `0xFF`, tilt pin `0xFF`
  - `GETEXT` (0x3D): 512 B, magic `YEXT`, ext version 1, CRC ok
- Host-side: `/etc/udev/rules.d/70-fretforge.rules` installed on the sleeper;
  libusb can claim config interface 1 as user `forest`.
- Firmware asset discrepancy found: `assets/firmware/yagcc-pico2.uf2`
  (214,016 B, sha256 `595e7c20…e26950bf`) matches upstream
  `main/web/downloads` last touched at v0.52, **not** the v0.58 site build.
  Do not use the bundled copy for flashing until it is replaced/repinned.
- Next: after switches and GY-291 ADXL345 are soldered, map the 9 inputs
  (GP2-GP22, not GP0/GP1), configure I2C0 SDA=GP0/SCL=GP1, capture tilt,
  save, and verify in XInput/HID on a host.

## v0.2.0 prep (2026-12-20, host-only)

- Bundled firmware repinned from the official YAGCC v0.58 **site builds**
  (`https://cr4zysh4rk.github.io/YAGCC/downloads/`, `firmware.json` says 0.58):
  - `assets/firmware/yagcc-pico2.uf2` — 224,768 B, sha256
    `c625e874aafe75417ac07c4fd4918656c902fdec249e0a9516a19f7d98607d39`
    (439 UF2 blocks: 1 absolute marker + 438 RP2350 Arm-S payload blocks)
  - `assets/firmware/yagcc-pico2_w.uf2` — 931,328 B, sha256
    `c8caa24e08ef50c3ace3eb285024d4627bfa74e7a873b22288af39c405d687dd`
  - `tests/test_protocol.cpp` now asserts that sha256 and the 438-block count,
    so a stale UF2 dropped into `assets/firmware/` fails the host tests.
  - Note the repo's `web/downloads/yagcc-pico2.uf2` is still the old 214,016 B
    file even at commit 3f1800bf; only the deployed site build is current.
- App changes: firmware catalogue (`src/platform/firmware.*`) resolves Pico 2
  and Pico 2 W images and shows file/size/sha prefix on the Flash screen;
  Z/C switches image; the board family auto-selects Pico 2 W once INFO reports
  board 3. One-tap presets added (`src/core/presets.*`, `PresetsScreen`): six
  target/USB presets, six light presets, two wiring presets (DIY handwired
  GP6-GP14 + ADXL345 GP0/GP1; Polybar USK with whammy ADC0 and WS2812 GP22).
- Host tests: test_protocol (with the pinned UF2 sha256), test_keymap and
  test_presets all pass. 25 screenshots re-rendered.
- Package rebuilt: `dist/FretForge_0.2.0_rev1_arm64.deb` (1,339,092 B, sha256
  `cc5256448a10239838ab6c455fef76786464cf6d5043732dd3dce58e0a72246b`), aarch64,
  contains the v0.58 UF2s.
- Still hardware-untested: real PICOBOOT flash, press-twice GPIO mapping,
  ADXL345 capture, physical CPZ keypad. FogoPuter was offline on the tailnet
  (last seen 11h) and no Pico 2 was attached on omarchy at the time of writing,
  so the new .deb was NOT installed on the device in this session.


## v0.2.1 — controller detection fix + first live hardware run (2026-12-20)

- **Bug fixed (Muse diff, committed here):** `UsbHandle::controlIn` rejected any
  control-IN transfer shorter than the requested length as "short USB reply".
  Real YAGCC hardware returns short replies: `INFO` (0x30) returns 14 of 16
  bytes and `STATUS` (0x31) returns 64 of 96, so the controller was never
  picked up. Short replies are now accepted; callers validate with the `got`
  length (`parseInfo` >= 12 B, `parseStatus` >= 55 B, and the full 96 B ext
  block gated on `len >= kStatusLen`). `device_service` defaults-restore path
  now parses with the received lengths (`gotCfg`/`gotExt`), `picoboot`
  `queryStatus` rejects a truly short status (got != sizeof(st)), and the
  wizard mapping mask is now polarity-correct and edge-based
  (`pressed = (~mask) & pinMask`, `mapPrevMask_ = pressed`).
- **Clean rebuild from scratch:** `cpz-cmake --preset cp0-cross-deb` +
  `--build --preset cp0-cross-deb` after removing `build-cpz*`,
  `build-desktop`, `build-tests` and old `dist/*.deb`. Host tests all pass
  (`test_protocol`, `test_keymap`, `test_presets`). 25 screenshots re-rendered.
- **Package:** `dist/FretForge_0.2.1_rev1_arm64.deb` (1,339,092 B, sha256
  `60a8982e0e376fe18dd0b784262e39fdf8d80e5168a762556164018eb3913db6`), aarch64, contains the fix and the v0.2.1 about label.
- **Installed on FogoPuter** (`sudo dpkg -i`, `dpkg -l` = `ii 0.2.1-rev1`),
  `/usr/bin/fretforge` 2,040,152 B, binary has the new string
  "PICOBOOT status short reply".
- **First live hardware detection:** with the YAGCC guitar attached
  (`lsusb` `1209:0004`, `YAGCC Guitar`, Pico 2, firmware 0.58), the running
  app held `/dev/bus/usb/001/006` and the framebuffer showed
  "Polybar Guitar / YAGCC 0.58 - Pico 2 - Auto / Setup 3/5 / READY".
  Live framebuffer capture: `/tmp/fb_live.png` (320x170, non-blank).
  Note: APPLaunch also holds `/dev/fb0`; stop `APPLaunch.service` (user unit)
  before manual framebuffer runs, or the screen reads all-zero.
- **Still untested on real hardware:** PICOBOOT flash from the CPZ to a Pico 2,
  press-twice GPIO mapping, ADXL345 tilt capture, physical CPZ keypad,
  full XInput/HID verification in a game.
- **Store:** PR CardputerZero/packages#1810 still carries 0.2.0-rev1; re-submit
  0.2.1 via `czdev publish --deb dist/FretForge_0.2.1_rev1_arm64.deb` after the
  maintainer responds (or close/replace it).
