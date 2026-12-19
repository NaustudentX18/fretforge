# FretForge — Confirmed Hardware Profile (Forest's build, 2026-12-15)

Answers locked from Forest's Phase 0 response. This is the primary target build for
FretForge v1; the app still preserves full YAGCC config/ext fields so other
Polybar hardware works later.

## 1. Controller

| Part | Confirmed |
|---|---|
| Variant | Custom **DIY handwired** build (no Polybar frame/PCB) |
| Controller | **Raspberry Pi Pico 2** (RP2350, non-W, no radio) |
| USB | Red USB-C breakout wired to Pico 2 USB lines (VBUS/5 V, D+, D−, GND) |
| Frets | 5× Kailh/Cali (Choc) fret switches |
| Strum | 2× Cherry MX switches (Strum Up, Strum Down) |
| Start/Select | 2× micro switches (map **Select → Star Power**, **Start → Plus / Start**) |
| Whammy | **None** (no Hall sensor) |
| Tilt | **GY-291 ADXL345** I²C accelerometer on **I²C0: SDA = GP0, SCL = GP1**, powered 3V3 + GND |
| LEDs | **None** (no SK9822) |
| Joystick | **None** (no stick, no click) |
| Firmware | **YAGCC v0.58** (`yagcc-pico2.uf2`, GPL-3.0) |
| App/distribution | **FretForge** (`fretforge`), GPL-3.0, personal/private on FogoPuter, no store publish without explicit ask |

## 2. Wiring rules to verify in Phase 0

- YAGCC buttons are **switched to GND** (internal pull-ups enabled). All 5 frets,
  2 strum switches and 2 micro switches must each connect their GPIO to GND when
  closed; common GND shared with Pico 2.
- **Do not assign GP0/GP1 to buttons** — they are the ADXL345 I²C0 bus
  (SDA GP0 / SCL GP1). Button GPIOs can be any of GP2–GP22 (YAGCC scans
  GP0–GP22; GP26–28 are ADC; GP23–25/29 reserved on Pico).
- ADXL345 GY-291: VCC → 3V3(OUT), GND → GND, SDA → GP0, SCL → GP1; module must
  be in I²C mode (CS held high via module pull-up; SDO selects 0x53 or 0x1D —
  YAGCC auto-detects either address).
- USB-C breakout: verify D+/D− orientation against Pico 2 USB test pads/connector
  and that VBUS supplies 5 V to VSYS/USB VBUS correctly; keep the Pico 2 BOOTSEL
  button reachable for flashing, or add an external BOOTSEL switch.
- No whammy, no LEDs, no joystick → no ADC/5 V LED/extra-pin wiring needed.

## 3. Expected YAGCC configuration on this guitar

| Area | Value |
|---|---|
| `pins[9]` | 5 frets + strum up + strum down + star (Select) + plus (Start) mapped by press-twice wizard (or known GPIOs) |
| `whammy_ch` | `PIN_NONE` (skip) |
| `tilt_pin` | `PIN_NONE` (no tilt switch) |
| `accel_sda` / `accel_scl` | `0` / `1` (GP0/GP1) |
| `atilt[0]` | Source = ADXL345 axis chosen by capture (X/Y/Z depending on mounting), target = press Star Power (or Whammy if wired later), threshold from capture, invert from calibration |
| `atilt[1]` | Not fitted |
| `rgb_pin` / LEDs | none; `no_fret_leds` / strum count 0; Lights step one-tap Skip |
| `ext.pin_ext[7]` / stick | all `PIN_NONE`; no stick |
| `usb_mode` | Default **XInput** for Clone Hero/YARG (or Auto); keyboard preset available |
| `boot_modes[5]` | default hold-a-fret mode shortcuts (editable in Modes) |
| `ext.dev_name` | user-set (e.g. "Polybar Green"), optional |
| Tilt filters | defaults (low-pass 20 Hz, median 3, gate off) — available in Advanced/v1.1 |
| Tuning | firmware defaults; debounce/strum guard editable in Feel |

## 4. Scope impact for v1 (verified-hardware-first)

Because this build has **no whammy, no LEDs, no joystick** (and no test hardware
for them), v1 implementation and device verification focus on:

1. **Flash** `yagcc-pico2.uf2` via PICOBOOT on CPZ USB-A (plus nuke/recovery).
2. **Inputs** — map/remap the 9 digital controls via press-twice wizard.
3. **Tilt** — detect ADXL345 on GP0/GP1, capture level/tilted, choose axis +
   threshold, acts-as Star Power (option for any button function).
4. **Modes** — Auto / XInput / HID / PS3 / Switch / Keyboard presets, XInput
   subtype, Star→D-pad-left, hold-fret shortcuts.
5. **Feel** — debounce time/mode, shared strum lockout, strum release guard;
   whammy controls hidden when `whammy_ch == PIN_NONE`.
6. **Guitar** — name, board/firmware, save state, backups, reset/reboot.
7. **Live Test** — 2D guitar (5 frets, strum, Start/Select) + tilt indicator,
   checklist, diagnostics.
8. **Settings hub** — capability-aware: Whammy/LED/Stick sections show "Not
   fitted — Skip / Add later" instead of broken controls.

Full whammy/LED/joystick/stick config UI remains implemented behind capability
detection for future hardware, but hardware-verified v1 acceptance uses this
DIY build. README build checklist / Guide reflects the handwired setup.
