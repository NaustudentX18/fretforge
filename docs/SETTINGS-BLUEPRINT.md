# FretForge — Settings & Feature Blueprint (2026-12-15)

Research addendum for the build. Goal: expose **everything useful** from YAGCC
firmware v0.58 in a 320×170 keyboard UI without turning the app into a wall of
toggles. Evidence source: YAGCC `firmware/src/config.h` (main config, 256-byte
`yacc_config_t`, magic `YACC`, version 7), `firmware/src/ext_config.h` (512-byte
`ext_config_t`, magic `YEXT`, version 1), `web/js/protocol.js`, `web/i18n/en.json`,
`README.md`, and host tests in `firmware/tests/host_map/` + `tests/detect.test.mjs`.

**Confirmed target build (2026-12-15):** DIY handwired Pico 2 (non-W), 5 frets,
2 strum, 2 Start/Select, GY-291 ADXL345 on GP0/GP1, **no whammy, no LEDs, no
joystick/click** — see `HARDWARE-PROFILE.md`. For this build the v1 verified
surface is: Flash, Inputs (9 controls), Tilt (ADXL345 capture/axis/threshold/
acts-as), Feel (debounce/strum; whammy rows hidden), Modes, Guitar (name/info/
save/backups/reset), Live Test, Diagnostics. Whammy/LED/joystick settings stay
implemented capability-aware (disabled "Not fitted" rows, "Add later" note); full
LED/whammy editors are v1.1 for hardware verification.

## 1. Settings strategy: three layers

1. **Wizard (must-have, linear)** — Flash → Inputs → Whammy & Tilt → Lights →
   Mode → Finish. Everything a blank Pico 2 needs to become a working Polybar
   guitar. Smart defaults, live feedback, auto-advance.
2. **Settings hub (everyday, grouped)** — revisit any part of the setup in 5
   groups: **Guitar** (name/info/save/backups), **Inputs** (mapping + extra
   controls), **Feel** (debounce/strum/whammy/tilt), **Lights** (themes/colours/
   effects/hardware), **Modes** (output + boot-fret shortcuts). One job per
   detail screen; current value shown in the row.
3. **Advanced (expert, opt-in in App settings)** — raw pins, accelerometer filters,
   per-mode input map (v2), console ports, PS2/Wii, extra LED zones/chains,
   keyboard bindings, rumble, overdrive LED brightness, raw status, logs.

Rules:
- Read config with `GETCFG` (256 B) + `GETEXT` (512 B); **always write back the full
  structs preserving unknown/reserved bytes**, recompute CRC (zlib crc32: main bytes
  0..251 at offset 252; ext bytes 0..507 at offset 508).
- Edit live with `SETCFG`/`SETEXT` for preview, then `SAVE` (0x34) at step/row
  commit. Dirty indicator when changed-but-not-saved; discard reverts to last read.
- Feature-gate by `INFO` version/board and `GETCFG` version byte (4..7); never send
  bytes the firmware doesn't know. Current bundle is v0.58 (config v7, ext v1).
- Every edit has one-line help text and a safe default; destructive actions
  (Defaults, Erase/flash, Reboot to BOOTSEL, Restore) always confirm.

## 2. Firmware-backed settings inventory

Priority: **v1** = in the first shipped build; **v1.1** = follow-up polish if time;
**v2** = documented, deferred (UI-heavy or needs extra hardware).

### 2.1 Guitar / device

| Setting | Firmware backing | UI | Priority |
|---|---|---|---|
| Controller name (up to 25 printable ASCII) | `ext.dev_name[328..353]` | Text field (CPZ keyboard), live "Shows up as: …", validation in-place | **v1** |
| Board, firmware, USB mode, build info | `INFO 0x30` / `STATUS 0x31` | Info cards on Guitar/About | **v1** |
| Save to flash / saved state | `SAVE 0x34`, `SETCFG/SETEXT` | Persistent top-right dot (`Saved` / `Unsaved •`), Save action | **v1** |
| Reset to defaults | `DEFAULTS 0x35` | Confirm dialog, then re-read | **v1** |
| Reboot / Reboot to BOOTSEL | `REBOOT 0x36` (0 / 1) | Advanced actions | **v1** |
| Backup / restore (all sections) | local JSON of config+ext+version/board/time | Backup list in `~/.local/share/fretforge/backups/`, restore picker with section ticks (Wiring, Tuning, Lights, Modes, Controls, Mapping, Name, Tilt switch, Strum guard, Bluetooth sleep) | **v1** (core sections), **v1.1** (section ticks) |
| Erase + reflash firmware / nuke | PICOBOOT + bundled UF2 | Maintenance; confirm; settings-wipe warning | **v1** |

### 2.2 Inputs & wiring

| Setting | Firmware backing | UI | Priority |
|---|---|---|---|
| 9 digital functions: Green, Red, Yellow, Blue, Orange, Strum Up, Strum Down, Star (Start/Select), Plus | `pins[5..13]` | Setup step + Inputs hub: tiles with pin + "Remap" (press-twice detect); clear; live press dots | **v1** |
| Whammy channel, invert, rest/full | `whammy_ch[14]`, `whammy_invert[15]`, `whammy_min/max[16..19]` | Whammy wizard: sweep capture; Invert toggle; Recalibrate rest/full; live raw meter | **v1** |
| Tilt switch pin, enable, polarity (normally open / normally closed) | `tilt_pin[20]`, flag bit1, `tilt_invert[130]` | Tilt step: detect via tilting twice or keep first; "Switch closed = tilted" vs "open = tilted" | **v1** |
| Tilt switch type (mercury/generic vs SW-520D) and settle time | `ext.tilt_sw_type[354]`, `tilt_sw_filter_ms[355]` | Feel → Tilt → Switch type / Settle time (Auto or ms) | **v1** |
| Tilt switch "acts as" | `tilt_func[0][242]`: star, fret, strum, plus, etc. | Feel → Tilt → Acts as (choice list) | **v1** |
| Analog tilt sensors ×2: source (ADC/accel axis), target (whammy or press), invert, threshold, min/max | `atilt[2][92..107]`, `tilt_func[1..2][243..244]` | Tilt step guided capture (level/tilted) + Feel → Tilt sensor cards | **v1** |
| Accelerometer pins (SDA/SCL) + auto-detect ADXL345/LIS3DH/SC7A20/LIS3DSH/MPU-6050 | `accel_sda[108]`, `accel_scl[109]` | Tilt step detects chip, shows ✓ name and live axes | **v1** |
| Accelerometer filters: gravity gate, median, low-pass | `accel_gate[110]`, `accel_median[111]`, `accel_lowpass[112]` | Advanced → Tilt sensors (defaults 20 Hz / median 3) | **v1.1** |
| Extra controls: D-pad up/down/left/right, Select, Home, stick click (7 pins) | `ext.pin_ext[8..14]` | Inputs → More controls; press-twice detect each | **v1** (detect/list), **v1.1** (full editing) |
| Analog stick: X/Y ADC channels, deadzone, invert X/Y, swap, calibration min/mid/max | `ext.stick_x_ch[16]`, `stick_y_ch[17]`, `stick_flags[18]`, `stick_deadzone[19]`, calib [20..31] | Inputs → Stick: guided centre + circle-edge calibration, deadzone %, flip/swap toggles | **v1** (if present), else skip |
| USB host port pins (console auth) | `host_dp_pin[73]` | Advanced (v2) | **v2** |
| PS2 controller port pins / Wii extension pins | `ps2_pins[117..121]`, `wii_sda/scl[122..123]` | Advanced / Console ports (v2) | **v2** |
| Per-mode input map (22 sources × 31 outputs × 12 modes) | `ext.map[32..319]`, curves [320..322], ranges [323..326] | Advanced → Mapping (v2; preset-level in v1.1: "Copy defaults", a few named remaps) | **v2** |

### 2.3 Feel / tuning

| Setting | Firmware backing | UI | Priority |
|---|---|---|---|
| Debounce time (0–25 ms; presets Off/Safe/Balanced/Fast) + mode (Hold release / Delay press / Classic) | `debounce_100us[24..25]`, `debounce_mode[23]` | Feel → Button debounce: 4 chips + Custom stepper; mode choice with descriptions | **v1** |
| Shared strum lockout | flag bit2 `combinedStrum[21]` | Feel → Strum: toggle | **v1** |
| Strum release guard (default 15 ms, 1–40, off) | `ext.strum_guard[356]` | Feel → Strum release guard: stepper/Off | **v1** |
| Whammy dead zone (0–100% of range) | `whammy_deadzone[27]` | Feel → Whammy: stepper + live meter | **v1** |
| Whammy smoothing (0–6) | `whammy_smooth[26]` | Feel → Whammy: stepper (Off → Heavy) | **v1** |
| Whammy / tilt response curve (−100..+100) | `ext.curve[320..322]` | Feel → Whammy/Tilt: mode chips Linear / Expo+ / Expo− + mini curve graph | **v1.1** |
| Whammy/Tilt stick range (0 centre→full, 1 full sweep) | `ext.range[323..326]` | Advanced → Mapping | **v2** |
| Rumble: motor pin, strength, game/star/miss flags, test | `rumble_pin[114]`, `rumble_strength[116]`, `rumble_flags[115]`, `RUMBLE 0x3B` | Advanced → Rumble (if wired); Test buzz button | **v1.1** |
| Bluetooth enable/sleep/debug (wireless boards only) | flag bit0, `ext.bt_sleep[327]`, flag bit7 | Modes/Wireless section only when board has radio; Pico 2 non-W hides it | **v2** |

### 2.4 Modes & output

| Setting | Firmware backing | UI | Priority |
|---|---|---|---|
| Default USB mode: Auto, XInput, Xbox 360, HID, PS3 GH, PS3 RB, Switch, Wii RB, OG Xbox, Keyboard (Fortnite), PS4/PS5/Xbox One (experimental) | `usb_mode[22]`, `SETMODE 0x37`, `REBOOT 0x36` | Modes: big cards with plain-language "Use for Clone Hero/YARG/…"; Auto recommended; reboot confirm | **v1** |
| XInput guitar type: Guitar Hero / Rock Band | `xinput_type[58]` | Modes → XInput options | **v1** |
| Star Power also presses D-pad left (Fortnite Festival overdrive) | flag bit5 `starDpadLeft[21]` | Modes → XInput options toggle | **v1** |
| Auto mode / hold-a-fret mode shortcuts (5 frets → mode) | `boot_modes[28..32]` | Modes → "Hold at plug-in": per-fret mode selector (5 rows) + cheat sheet | **v1** |
| Keyboard bindings (11 keys; Fortnite Pro/Lead presets) | `keys[62..72]` | Modes → Keyboard: preset chips; custom keys v1.1 | **v1** (presets), **v1.1** (edit) |
| XInput Steam receiver mode (Windows) | `xinput_opts[113]` bit2 | Advanced → Modes; default off warning | **v2** |
| LED mode flash at plug-in | flag bit4 `rgbBootFlash[21]` | Lights → More options toggle | **v1.1** |
| Star-power glow from game | flag bit6 `rgbStarPower[21]` | Lights → Star power toggle | **v1** |

### 2.5 Lights (YAGCC LED engine v2, config v7)

| Setting | Firmware backing | UI | Priority |
|---|---|---|---|
| LED type: WS2812/NeoPixel, SK6812 RGBW, APA102/SK9822 | `led_type[59]`, `led_order[60]`, `led_clk_pin[61]` | Lights setup wizard: 3 cards by wire count; colour order if wrong colours; clock pin for APA102 | **v1** |
| Data pin, enable | `rgb_pin[33]`, flag bit3 | Lights setup; pin picker shows free pins | **v1** |
| Layout: fret LEDs on/off, 1 or 2 per fret, strum LEDs 0–8, strum roles, chain order | `no_fret_leds[74]`, `fret_leds[124]`, `led_map[37..41]`, `led_map2[125..129]`, `strum_leds[75]`, `strum_map[76..79+84..87]`, `strum_roles[83,88]` | Lights setup: quick layout chips (Frets only / Frets + strum / Strum only / Custom) + chain-order teach wizard (light LED → press target fret/strum) | **v1** |
| Brightness (firmware capped by layout; show cap note) | `rgb_brightness[34]` | Lights: slider 0..cap with % value | **v1** |
| Overdrive LEDs (bypass cap to 255; warning) | `ext.led_flags[357]` | Lights → Advanced (requires v0.54) | **v1.1** |
| Themes / palettes (one-tap looks) | writes zones+colors+press | Lights → Look: 6–8 curated themes (Guitar Hero Classic, Rock Band, Polybar Classic, Neon, Synthwave, Stealth, Mono White, Aurora) | **v1** |
| Per-fret idle & pressed colours; strum colour; star colour; whammy colour | `colors[42..56]`, `fret_press[172..186]`, `strum_color[80..82]`, `star_color[232..234]` | Lights → Colours: fret tiles + swatch grid; "Pressed = same/own" toggle | **v1** |
| Idle animation (11: off/solid/breathe/heartbeat/rainbow/rainbow wave/colour wave/sparkle/chase/fire/hue drift) + idle level + speed | `zone_frets.idle[156]`, `zone_strum.idle[164]`, `idle_level`, `speed` | Lights → Effect: animation list + speed/level steppers; live hardware preview | **v1** (curated: off/solid/breathe/rainbow/colour wave/sparkle/chase), **v1.1** (all 11) |
| Press reaction (10: none/light up/flash-fade/dim/go dark/strobe/ripple/random/white spark/sweep) + fade speed | `zone_*.press`, `fade` | Lights → Effect: press list + fade | **v1** (curated 5), **v1.1** (all 10) |
| Star power animation (pulse/solid/rainbow/strobe/chase/fire/sparkle), zones, white flash | `star_anim[235]`, `star_zones[236]`, `led_flags[239]`, `star_speed[241]` | Lights → Star power: choose animation + which zones | **v1.1** |
| Whammy LED effect (none/bright/pulse/hue/wave) + zones | `whammy_fx[237]`, `whammy_zones[238]` | Lights → Whammy effect | **v1.1** |
| LED sleep timer (0 / 1–30 min) | `sleep_min[240]` | Lights → More options | **v1.1** |
| Per-LED strum colours, second fret LED own colour | `strum_led_color[202..225]`, `fret2_color[187..201]` | Lights → Advanced | **v2** |
| Extra LED zones/chains (neck, star, plus, body; up to 3 extra chains) | `ext.xled_*[358..410]`, `xzone[361..400]` | Lights → Advanced → Extra LEDs | **v2** |

### 2.6 App-only settings (stored locally on CPZ, not on the controller)

| Setting | Store | UI | Priority |
|---|---|---|---|
| Screen brightness | `/sys/class/backlight/...` (detect on CPZ; fallback hidden) | App settings → Display: brightness stepper; maybe quick `[` / `]`? | **v1.1** (verify driver on FogoPuter first) |
| Reduce motion | local JSON | App settings → Display: toggle (stops pulses/transitions except progress) | **v1** |
| Colour-blind friendly fret labels | local JSON | App settings → Display: show `G R Y B O` letters on fret glyphs (default on small? default off; glyphs always have distinct positions + labels in input screens) | **v1** |
| UI sounds (confirm/error) | local JSON | App settings → Audio (off by default; ALSA beep only if trivial; otherwise skip) | **v2/optional** |
| Show advanced settings | local JSON | App settings → Advanced master toggle | **v1** |
| Language | local JSON + i18n | English first, framework + CJK font plan for ZH/JA (CPZ guideline) | **v1** (framework + EN), **v1.1** (ZH/JA if font budget allows) |
| Onboarding tour replay | local JSON flag | App settings → Help → "Show welcome tour again" | **v1** |
| Firmware version/channel + bundled UF2 list | app assets | About / Flash | **v1** |
| Log level / export log | local file | Advanced → Diagnostics (view + clear; write in app data dir) | **v1** |
| Local named presets (save current controller config as "Clone Hero", "PS3", etc.) | local JSON | Guitar → Profiles (local backups with friendly names) | **v1.1** |

## 3. Quick presets (one tap, safe defaults)

- **Mode presets** (writes `usb_mode`, `xinput_type`, `xinput_opts`, boot modes):
  - *Clone Hero / YARG (PC)* → XInput, Guitar Hero type, star D-pad left off.
  - *Steam Deck / Linux HID* → HID Gamepad (or XInput; app explains both work).
  - *Fortnite Festival (PC/console)* → Keyboard · Fortnite Festival (Pro preset)
    + note about mode select at plug-in; Star D-pad left on for XInput optional.
  - *PS3 (Guitar Hero / Rock Band)* → respective PS3 mode (no config channel;
    app warns it will disconnect and how to re-enter setup: hold Plus).
  - *Automatic* → Auto.
- **Light presets**: *Polybar Classic* (green/red/yellow/blue/orange frets, white
  strum, star cyan, solid/brighten-on-press), *Guitar Hero Classic* (soft glow,
  full while held), *Rock Band* (flash & fade, gold strum sweep), *Neon*
  (breathing, ripples), *Synthwave*, *Stealth* (dark until pressed), *Mono White*.
  All write firmware-supported v7 zones/colours — no fake preview-only presets.
- **Hardware preset**: once Forest's Polybar board pinout is measured in Phase 0,
  ship a **"Polybar USK/DIY wiring"** one-tap fill for the 9 main pins + whammy/
  tilt/LED pins (still editable and still verifiable with the wizard). Until then
  the press-twice wizard is the preset-free path.

## 4. Features beyond raw settings worth adding (UX differentiators)

1. **Guided "What should I press?" onboarding** — 3-card intro: prepare (Pico 2 +
   Polybar + cable), flip CPZ USB switch to HOST, flash. Shows an inline diagram.
2. **Live Test checklist** — auto-ticks each control as first seen; "All inputs
   working!" celebration; stuck-input detection; per-mode gamepad preview (show
   what the console would receive) as v1.1.
3. **Health & diagnostics page** — board/firmware, raw status bytes, ADC/accel
   readings, pin table, USB mode, log viewer; copyable error code summary.
4. **Smart error recovery** — every USB error maps to a plain next step (flip
   switch, hold BOOTSEL, replug, reseat LED clock pin, free pin conflict). No
   dead ends; always a Back and Retry.
5. **Device naming** — personalizes what appears on the PC ("Polybar Green" etc.)
   via YAGCC `dev_name`; live example string.
6. **Backups as local profiles** — save before experimenting; restore whole or
   sections (v1.1); protects a working guitar setup.
7. **Polybar build guide / wiring reference** — original short checklists for
   Micro/Mini/Max, Hall whammy, ADXL345, SK9822 wiring, BOOTSEL & mode cheatsheet,
   with attribution + links (CC BY-NC-SA 4.0, no copied diagrams).
8. **Contextual help everywhere** — one-line help text under each setting; `H`
   opens a help sheet for the current screen; bottom hint bar always shows keys.
9. **Firmware feature gating** — if user flashes an older YAGCC, newer rows are
   disabled with "Needs firmware 0.34+" hint (matches YAGCC behaviour).
10. **Delight details** — fret-coloured progress accents, soft check animations,
    "Guitar ready" finish card with a printable-ready summary and mode combo
    cheat sheet.

## 5. Explicitly deferred (v2 / never)

- Full per-mode 22×12 input mapping editor (kept behind Existing defaults / YAGCC
  parity later).
- Extra LED zones & extra chains editor, per-LED strum colours.
- Console authentication / USB host port, PS2 controller port, Wii extension,
  Wii Remote Bluetooth, Bluetooth pairing UI (Pico 2 non-W has no radio; Pico 2 W
  support is wiring-only in v1).
- Official 3DPCS proprietary firmware protocol (RP2040-only, licensed all rights
  reserved) — unsupported-firmware notice only.
- 3D print/design studio, mod packs (`.3dpack`), 3D rendered guitar preview.
- Audio testing / music playback / rhythm game features.
