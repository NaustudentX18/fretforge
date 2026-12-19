# FretForge — UI/UX Blueprint (2026-12-15)

Build-ready interaction, visual, and copy specification for the 320×170 Cardputer
Zero app. Companion to `DESIGN.md` (architecture) and `SETTINGS-BLUEPRINT.md`
(feature/settings inventory). UI/UX guidance checked against the `ui-ux-pro-max`
design-system search (Dark Mode / OLED style: low-light high contrast, visible
focus, reduced-motion, no emoji icons) and Cardputer Zero constraints (46-key
keyboard, no touch, Montserrat 10/12/14, 320×170 LVGL 9.5).

---

## 1. UX principles (non-negotiable)

1. **Never dead-end.** Every error/recovery screen states the problem, why, the
   exact next physical action, and offers Back / Retry.
2. **One job per screen.** Each wizard step has one prompt, one primary action,
   and one piece of evidence it worked.
3. **Progressive disclosure.** Wizard = essentials only. Settings hub = everyday
   options. Advanced = expert switches behind an opt-in toggle.
4. **Keyboard first, no hidden interactions.** Everything reachable with
   F/X/Z/C + Enter + Esc + number keys. Focus is always obvious; no hover/gesture
   assumptions.
5. **Show, don't tell.** Live 2D guitar, meters, press counters and real hardware
   preview replace paragraphs. Plain language, short lines (≤ 38 chars at 10 px
   where possible).
6. **Feedback at every action.** Immediate visual state + live hardware response
   (LED preview, config apply), explicit Saved / Unsaved indicator, progress
   stages with names.
7. **Reversible by default.** Live apply is preview; Save commits. Destructive
   actions confirm with the consequence spelled out. Backup before restore.
8. **Accessible.** Contrast ≥ 4.5:1 for text, never colour-only meaning (fret
   letters/positions + icons + text), visible 2 px focus ring, Reduce Motion
   setting, labels not icon-only.
9. **Calm performance.** ≤ 20 fps telemetry; transitions 120–180 ms; no busy
   background animation; worker thread keeps UI at ≥ 30 fps input response.
10. **Personality without noise.** Stage-dark neon fret palette, crisp 1 px
    cards, one playful moment (finish celebration), zero clutter.

---

## 2. Design system

### 2.1 Color tokens (dark-only; OLED-friendly)

| Token | Hex | Use |
|---|---|---|
| `bg` | `#0B0F17` | App background |
| `surface` | `#141C29` | Cards, list background |
| `surface2` | `#1D2839` | Focused row / elevated panel |
| `border` | `#2B3A52` | 1 px dividers/borders |
| `text` | `#F3F6FB` | Primary text (contrast ~16:1 on bg) |
| `textMuted` | `#9AA8BD` | Secondary/hints (contrast ~7:1 on surface) |
| `accent` | `#3DE0A5` | Primary action, success, focus ring, progress |
| `accentDim` | `#1E7A5C` | Accent background chips |
| `violet` | `#8B7CFF` | Selection highlight secondary / brand |
| `warning` | `#FFB224` | Caution, unsaved indicator |
| `danger` | `#FF5C5C` | Errors, destructive confirm |
| `fretGreen` | `#2FB84D` | Green fret |
| `fretRed` | `#E5484D` | Red fret |
| `fretYellow` | `#E8B100` | Yellow fret |
| `fretBlue` | `#3D7BF0` | Blue fret |
| `fretOrange` | `#F0821E` | Orange fret |

Fret colours are never the only identifier: fret tiles also show `G R Y B O`
(when Color-blind labels on, and in text prompts always), plus their fixed
left-to-right position.

### 2.2 Typography & spacing

- Fonts: built-in Montserrat **10** (body, hints, list secondary), **12** (values,
  buttons, row titles), **14** (screen title only; rare 16 splash).
- Line height tight (1.15–1.25). No text smaller than 10 px.
- Metrics: screen 320×170 = **title bar 20** + **content 130** + **hint bar 20**.
  Content padding 6 px horizontal; card gap 4–6 px; list row height 22–24 px
  (minimum 3 rows visible + focused row scroll); touch/keyboard target ≥ 22 px.
- Corner radius 5 px cards/buttons; 2 px focus ring (accent) inset 1 px.
- Icons: 12–16 px custom LVGL pixel/vector glyphs (guitar, fret, bolt/star, LED,
  USB, chip, folder, warning, check, slider, back). Never emoji. LVGL symbols
  font only where a crisp match exists; consistent stroke weight.

### 2.3 Motion

- Screen push/pop: 140 ms slide (6 px) + 100 ms fade. Dialog: 120 ms fade/scale.
- Row focus: 80 ms background transition; active control pulse 600 ms sine (can
  be disabled by Reduce Motion → static highlight).
- Progress bar updates smoothly; spinner only when indeterminate; completion
  check draws in 180 ms.
- No animation blocks input; all UI transitions run on LVGL timer, never worker.

### 2.4 Reusable components

| Component | Spec |
|---|---|
| `TitleBar` | 20 px: back chevron (if non-root) + 14 px title left; right 10 px badges: USB state pill (`HOST`/`C2?`/`BOOT`), device dot (green ready / yellow boot / red error / grey none), `step 2/6` in wizard. |
| `HintBar` | 20 px surface strip: keycap glyphs (`F/X`, `ENTER`, `ESC`, `4`–`8`) + 10 px action labels; keys 4–8 highlight the on-screen primary actions. |
| `StepDots` | 6 tiny 4 px dots/segments under title in wizard; current = accent, done = green check, future = border. |
| `FocusList` | Vertically scrollable rows; focused row uses `surface2` + 2 px accent left bar + 2 px ring; scroll hints (`▲/▼` chevrons) when more rows exist; **adds only new rows to the LVGL group** (threatmatrix lesson). |
| `Card` | 6 px radius, `surface`, 1 px border; title 12 px + optional right value/check. |
| `Toggle` | 24×12 pill switch + `On/Off` text; Space/Enter flips; animates 100 ms. |
| `Stepper` | `−  value  +` with Z/C adjust; hold repeats; value 12 px centered; unit muted 10 px. |
| `Segmented` | 2–4 chips (e.g. Linear / Expo+ / Expo−); focused chip accent fill + dark text. |
| `SliderBar` | Label + value + horizontal bar (meter/level); Z/C adjusts in steps; fill uses semantic colour (fret/whammy/level). |
| `ChoiceList` | List of cards with title + 2-line description + radio/check; used for modes, animations, presets. |
| `ConfirmDialog` | Modal card 260×110: title, 1–2 line consequence, Cancel / Confirm (Confirm danger-colored when destructive). |
| `Toast` | Bottom/over-title transient status 2 s: `Saved to guitar`, `Tap detected`, error summary; no modal. |
| `GuitarGlyph2D` | Shared 2D drawing: body silhouette + 5 horizontal fret bars (or neck view), strum rocker, star/plus buttons, whammy arc, tilt arrow, stick dot. Supports states per element: idle/pressed/pulse/target/ghost. Used 48–160 px wide depending on screen. |
| `Meter` | Raw/mapped bar with min/max markers and current value; used for whammy, accelerometer, response curve graph. |
| `ProgressOverlay` | Full-content card: stage title (`Erasing` / `Writing 42%` / `Verifying` / `Rebooting`), bar, percent, subtext; blocks navigation except safe cancel. |
| `EmptyState` | Plug icon + short line + primary CTA; never blank. |

---

## 3. Navigation model & keyboard map

```
Home (Dashboard)
 ├─ Welcome tour (first run only; replay from Settings)
 ├─ Setup wizard: Flash → Inputs → Calibrate → Lights → Modes → Finish
 ├─ Live Test
 ├─ Settings hub: Guitar · Inputs · Feel · Lights · Modes · App
 │    └─ detail screens (one job each; short Esc returns to hub)
 ├─ Guide (build/wiring checklist + cheat sheet)
 └─ Advanced (diagnostics, maintenance, logs)
```

Global keys:

| Key | Action |
|---|---|
| `F` / `X` | Move focus up/down (also arrow keys) |
| `Z` / `C` | Left/right adjust, switch tabs/step in segmented controls, move slider |
| `ENTER` / `OK` | Activate row, toggle, confirm, next |
| `ESC` short | Back one level / close dialog / cancel edit |
| `ESC` long (≥ 0.8 s) | Exit app cleanly to APPLaunch (confirm only if a flash/save is in progress; otherwise immediate) |
| `4`–`8` | On-screen primary actions shown in HintBar (matching CPZ layout convention) |
| `TAB` | Cycle section tabs in Settings hub / toggle diagnostics panel |
| `SPACE` | Toggle current checkbox/switch; start/stop test action |
| `H` | Contextual help sheet for current screen |
| `F1`/`fn+1`? | Not used; keep to CPZ-safe hardware keys (`fn+H` maps to PrintScreen-style key? verify keycode; use `H` plain on screens without text input, and `fn+H` inside text fields). |

Focus rules: focus never lost on screen change (first row/action focused);
modal traps focus; returning restores prior focused row; every control shows
focused state; no hidden action requires reading docs.

---

## 4. Screen-by-screen specifications (320×170)

Wireframes are schematic; exact pixel math belongs in LVGL implementation.

### 4.1 First-run Welcome (3 cards, `welcome_screen`)

```
┌──────────────────────────────────────────┐
│ FretForge                        1/3     │
├──────────────────────────────────────────┤
│  🎸  (original guitar glyph)             │
│  Set up your Polybar guitar              │
│  from a blank Pico 2 to Clone Hero-ready │
│                                          │
│  • Pico 2 + Polybar guitar + USB-C cable │
│  • CPZ USB switch → HOST                 │
├──────────────────────────────────────────┤
│  ENTER Next   ESC Skip            [4][5] │
└──────────────────────────────────────────┘
```
Card 2: "1 · Flip the USB switch to HOST / 2 · Hold BOOTSEL while plugging the
cable into USB-A"; mini diagram. Card 3: "What we'll do: Flash → Inputs →
Whammy & Tilt → Lights → Mode → Test." Buttons: `Skip`, `Get started`.
Never shown again once dismissed/completed (`firstRunDone` in local settings).

### 4.2 Home dashboard (`home_screen`)

```
┌──────────────────────────────────────────┐
│ FretForge            HOST●   Polybar     │
├──────────────────────────────────────────┤
│ ┌──────────────────────────────────────┐ │
│ │ ♪ Polybar Guitar — YAGCC 0.58        │ │
│ │ Pico 2 · USB · Connected             │ │
│ │ [██████████░░░░░░]  Setup 4/6        │ │
│ └──────────────────────────────────────┘ │
│  › Live Test          See every control  │
│  › Continue setup     Whammy & Tilt      │
│  › Settings           Inputs · Feel · …  │
│  › Guide & help       Wiring · modes     │
├──────────────────────────────────────────┤
│ F/X move  ENTER open  ESC exit    [4][5] │
└──────────────────────────────────────────┘
```

State variants of the hero card:
- **Nothing connected**: "Plug in your Pico 2 or guitar" + primary action
  `Start setup` (opens Flash guide) + secondary `Live Test` (disabled with hint
  "Connect a guitar first").
- **Pico 2 in BOOTSEL**: "Pico 2 detected — ready to flash YAGCC 0.58" + `ENTER
  Flash firmware`.
- **Official 3DPCS firmware detected**: warning card "Official 3DPCS firmware
  found (RP2040 only)" + `Reflash with YAGCC…` and `Details`.
- **YAGCC controller**: name/board/firmware/USB mode + progress bar checklist
  count from actual config state.
- **Connected but unsaved/error**: amber banner with Save/Retry.

Footer actions: 4 = Start/Continue setup, 5 = Live Test, 6 = Settings, 7 = Guide.
(Keep ≤ 4 action keycaps visible; scroll/menu for Settings/Guide if space.)

**Confirmed-build behaviour:** Wizard still has 6 step slots, but Step 3
(Whammy & Tilt) shows **Tilt only** when `whammy_ch == PIN_NONE`; Step 4 (Lights)
shows a single friendly card `No LEDs fitted — Skip` (ENTER advances, optional
"Add LEDs later" notes in Guide); Inputs lists the 9 digital controls only
(More controls shows "Skip — none fitted"); Modes keeps the full list; Settings
hub hides/skips Whammy, LED and Stick rows when not fitted (still reachable in
Advanced as "Not fitted — plan wired?"). Live Test draws 5 frets, strum rocker,
Star/Plus buttons and tilt indicator (no whammy bar / LEDs when absent).

### 4.3 Wizard template (steps 1–6)

```
┌──────────────────────────────────────────┐
│ ‹ Step 2/6 · Inputs              HOST●   │
├──────────────────────────────────────────┤
│ ● ● ○ ○ ○ ○   (step dots)                 │
│ [ screen-specific content ]               │
├──────────────────────────────────────────┤
│ ENTER map   S skip   ESC back      [4][5] │
└──────────────────────────────────────────┘
```

#### Step 1 — Flash (`flash_screen`)

```
┌──────────────────────────────────────────┐
│ ‹ Step 1/6 · Flash               BOOT●   │
├──────────────────────────────────────────┤
│ Pico 2 detected in BOOTSEL               │
│ Image: YAGCC 0.58 · pico2  (v0.58)       │
│ [ ] Erase first (clean nuke)             │
│                                          │
│ Hold BOOTSEL while plugging into USB-A.  │
│                                          │
│        [ ENTER Flash firmware ]          │
├──────────────────────────────────────────┤
│ ENTER flash  F/X options  ESC back       │
└──────────────────────────────────────────┘
```
Flash in progress → `ProgressOverlay`: `Erasing flash…` → `Writing 38%` →
`Verifying…` → `Rebooting…` → auto-advance to Step 2 with toast `Firmware
flashed · controller connected`. Failure overlay: red title, cause, numbered
recovery steps, `ENTER Retry` / `ESC Back`. If controller already has YAGCC:
card `YAGCC 0.58 installed` → button becomes `Reinstall / update`.

#### Step 2 — Inputs (`inputs_screen`)

```
┌──────────────────────────────────────────┐
│ ‹ Step 2/6 · Inputs                      │
├──────────────────────────────────────────┤
│  ┌──────── 2D guitar (46×60) ────────┐   │
│  │  G R Y B O   (press lights tile)   │   │
│  │  [strum]  ★ ＋   ~ whammy/tilt    │   │
│  └──────────────────────────────────┘   │
│  ✓ Green    GP6      ✓ Red    GP7        │
│  ● Yellow   press twice… (presses: ●○)   │
│  ○ Blue     ○ Orange  ○ Strum ↑ ↓       │
├──────────────────────────────────────────┤
│ ENTER map all   S skip tile  C clear     │
└──────────────────────────────────────────┘
```
Guided mode overlay card: big target name in fret colour (`Press GREEN twice`),
two progress dots, live press counter, `Press only this control`; on success
auto-advance with check toast. If wrong pin/shared: inline warning + retry.
Skip/clear per tile via `S`/`C`; list scrolls. After 9 main controls, optional
card `More controls?` (D-pad, Select, Home, stick click, analog stick) → guided
or Skip. Completion: `All 9 inputs mapped ✓` → next.

#### Step 3 — Whammy & Tilt (`calibrate_screen`)

Two sub-panels (or tabs via Z/C): **Whammy** and **Tilt**.

Whammy:
```
│ Whammy bar                                │
│  rest 212 ────●───────── full 3890  (74%) │
│  [██████████████░░░░░░░░░░]  GP27         │
│  Sweep rest → full → rest, twice          │
│  Direction: Normal   [invert]             │
```
Live bar + detected channel; completion auto-advances or shows `Whammy ready ✓`.
Manual capture: `Set rest` / `Set full` fallback. Skip if no whammy.

Tilt:
```
│ Tilt sensor                               │
│  ( ) None   ( ) Switch   (•) Accelerometer│
│  ✓ ADXL345 found on GP4/GP5               │
│  Hold guitar level → [ Capture level ]    │
│  Tilt neck up →      [ Capture tilted ]   │
│  Angle meter [──────●────]  threshold 35% │
│  Acts as: Star Power ▾                    │
```
Accel axis auto-derived from largest delta; error "Rest and tilted read almost
the same — tilt further" with Retry; switch flow: `tilt the neck up` → detects
active polarity → `Acts as` chooser. Skip = no tilt.

#### Step 4 — Lights (`lights_screen`)

```
┌──────────────────────────────────────────┐
│ ‹ Step 4/6 · Lights                      │
├──────────────────────────────────────────┤
│ Hardware: SK9822 · Data GP5 · Clock GP6  │
│ Layout: 5 frets ×1 · 0 strum   [Setup]   │
│ Look: [ GH Classic ][ Rock Band ][ Neon ]│
│ Fret colours  G R Y B O  (swatch strip)  │
│ Brightness [██████████░░] 150/150        │
│ Effect: Breathe ▾   Press: Light up ▾    │
│ [ T ] Test on guitar   [P] Preview       │
├──────────────────────────────────────────┤
│ ENTER edit  T test  S skip LEDs  ESC back│
└──────────────────────────────────────────┘
```
Led setup sub-flow: type cards (3 wires WS2812/SK6812, 4 wires APA102/SK9822) →
pin pickers → layout chips (Frets only / +Strum / Strum only / Custom) →
chain-order wizard (lights LED n, press target) → `Test all white` → done.
Colour detail: 12-swatch grid per fret + hue stepper; "Pressed = same/idle/own".
Effect detail: animation list with 1-line descriptions + speed/level/fade.
Hardware LEDs mirror preview live (LEDPREVIEW firmware 0.35+; graceful if older).

#### Step 5 — Modes (`modes_screen`)

```
┌──────────────────────────────────────────┐
│ ‹ Step 5/6 · Mode                        │
├──────────────────────────────────────────┤
│ ● Auto (recommended)                     │
│   Detects PC/console and switches itself │
│ ○ XInput        Clone Hero / YARG (PC)   │
│ ○ HID Gamepad   Steam Deck / macOS       │
│ ○ Keyboard      Fortnite Festival        │
│ ○ PS3 GH / RB   ○ Switch   ○ Xbox 360    │
├──────────────────────────────────────────┤
│ ENTER set & reboot  ESC back      [4][5] │
└──────────────────────────────────────────┘
```
Each row expands description on focus (2 lines max). Selecting a mode without
config channel (PS3/Switch) shows warning: "Guitar restarts in PS3 mode; hold
Plus while plugging in to return to setup." Confirm → `SETMODE` + `REBOOT` +
wait for enumeration (state pill `Restarting…`).

#### Step 6 — Finish (`finish_screen`)

```
┌──────────────────────────────────────────┐
│ ‹ Step 6/6 · Ready                       │
├──────────────────────────────────────────┤
│           ✓  Guitar ready!               │
│  Polybar · Pico 2 · YAGCC 0.58           │
│  Inputs 9/9 · Whammy GP27 · Tilt ADXL345 │
│  Lights SK9822 · Mode XInput             │
│                                          │
│  Unplug and plug into Clone Hero / YARG  │
│  Hold Green at plug-in = XInput shortcut │
├──────────────────────────────────────────┤
│ ENTER Live test   S save   ESC home      │
└──────────────────────────────────────────┘
```
If dirty: `Unsaved changes — ENTER saves` before leaving. Celebration = subtle
fret-colour sweep on glyph only (skipped with Reduce Motion).

### 4.4 Live Test (`live_screen`)

```
┌──────────────────────────────────────────┐
│ ‹ Live Test                     USB●     │
├──────────────────────────────────────────┤
│ [2D guitar: frets light, strum rocks,    │
│  whammy swings, tilt leans]  ✓ G ✓ R …  │
│  Whammy 62%   Tilt 18°   Stick 0,0       │
│  ▸ Checklist 7/9   ⚠ Stuck: Blue?        │
│  TAB diagnostics · R reset checklist     │
├──────────────────────────────────────────┤
│ F/X scroll  TAB raw data  R reset  ESC   │
└──────────────────────────────────────────┘
```
All-on-screen big values; raw diagnostics drawer shows INFO/STATUS fields,
pins, ADC/accel raw, hex, version; copyable error summary not needed on device
(SSH can read log). Smooth 25 ms polling → render at ~15 fps with only changed
widgets invalidated.

### 4.5 Settings hub (`settings_screen`)

```
┌──────────────────────────────────────────┐
│ ‹ Settings                       Saved●  │
├──────────────────────────────────────────┤
│ › Guitar     Name, firmware, backups     │
│ › Inputs     Buttons, stick, extra pads  │
│ › Feel       Debounce, whammy, tilt      │
│ › Lights     Theme, colours, effects     │
│ › Modes      Output, shortcuts, keys     │
│ › App        Display, help, advanced     │
├──────────────────────────────────────────┤
│ F/X move  ENTER open  ESC home    [4][5] │
└──────────────────────────────────────────┘
```
Each category opens a `FocusList` of rows (`label` + muted current value + `›`).
Detail rows use the reusable controls; editing applies live (`SETCFG`/`SETEXT`)
and shows the persistent save indicator; `ENTER` on a row commits `SAVE` or the
row has explicit Save when leaving. Back with unsaved changes → dialog `Save
changes?` (Save / Discard / Cancel).

Concrete detail screens (from `SETTINGS-BLUEPRINT.md`):
- **Guitar**: Name (text editor), Firmware/board, Save, Backups, Reset defaults,
  Reboot, Reboot to BOOTSEL.
- **Inputs**: Main buttons (9 rows + Remap), More controls (7 pads + stick),
  Stick (calibrate/deadzone/flip/swap).
- **Feel**: Button debounce (mode + time), Strum (shared lockout, release guard),
  Whammy (smoothing, dead zone, curve, recalibrate), Tilt switch (type, settle,
  invert, acts as), Tilt sensors (capture, threshold, invert, act as).
- **Lights**: Hardware setup, Layout, Theme, Colours, Effect (idle/press/star/
  whammy), Brightness, Sleep timer, Mode flash, Star glow, Advanced overdrive.
- **Modes**: Output mode, XInput options, Keyboard preset, Hold-at-plug-in
  shortcuts, Mode cheat sheet.
- **App**: Reduce motion, Colour-blind fret labels, Show advanced, Language,
  Replay welcome tour, Help, About/licenses.

### 4.6 Dialogs, empty, loading, error patterns

- **Confirm**: `Reset every setting to defaults? Pins, calibration, lights and
  modes on this guitar will be replaced.` Cancel focused by default (safe).
- **Empty**: `No backups yet — connect a guitar and choose Back up` + Back.
- **Loading**: skeleton-free; short operation shows spinner in row; >400 ms shows
  `Reading controller…`; never freeze.
- **Error sheet** (full-content card): red icon, title (`Couldn't flash the
  board`), one-line cause, 2–3 numbered actions, `ENTER Retry`, `ESC Back`.
- **Text input** (name): CPZ on-screen keyboard is the physical keyboard; input
  field shows char count `12/25`, inline validation `Only letters, digits,
  spaces and basic punctuation`, live `Shows up as: NAME` preview.

### 4.7 Guide & Advanced

- **Guide**: paged cards (1/5..5/5): What you need · USB switch HOST + BOOTSEL ·
  Wiring checklist (fret/strum/Start-Select/whammy/tilt/LED power-3V3-5V rules) ·
  Pressing controls & modes cheat sheet · Where to get firmware/source/credits
  (Three Pieces Controllers CC BY-NC-SA 4.0 + YAGCC GPL-3.0). Original wording
  only; no copied build-guide diagrams.
- **Advanced** (`showAdvanced` required): Diagnostics (raw status/INFO, log
  viewer), Maintenance (nuke/reflash, defaults, BOOTSEL, format backups), Expert
  settings (filters, overdrive LEDs, console ports v2, mapping v2) clearly
  labelled "Change only if you know your wiring".

---

## 5. Microcopy & tone

- Short, friendly, active voice: `Hold BOOTSEL while plugging into USB-A.`
  Not `Bootloader entry sequence failed.`
- Name the control by its physical label: `Green fret`, `Strum Down`, `Plus /
  Start`, `Whammy bar`.
- Say what happened and what to do next: `Whammy didn't move. Push the bar all
  the way down and try again.`
- Units always shown (`150 / 150`, `15 ms`, `62%`, `GP27`).
- Confirmations name the object: `Saved to guitar`, `Backup saved: Polybar XInput`.
- Avoid jargon: "controller" not "HID device"; "firmware" explained once in the
  welcome card.

## 6. Accessibility & QA checklist (before each milestone)

- [ ] Every interactive control reachable via keyboard; focus visibly 2 px ring.
- [ ] Text contrast ≥ 4.5:1 on all surfaces; fret colours paired with letters
      and/or position; status uses icon + text, never colour alone.
- [ ] No text clipped or overlapping at 320×170 in all 4 states (normal, focused,
      error, long value); screenshots checked for every screen.
- [ ] Back always goes one level; long Esc exits cleanly; dialogs restore focus.
- [ ] Progress/loading blocks only what it must; cancel safe paths tested.
- [ ] Reduce Motion disables non-essential animation.
- [ ] All destructive actions confirm; default focus is Cancel.
- [ ] Every error path has next action + Back/Retry; no dead ends.
- [ ] Live telemetry UI stays responsive while worker polls/flashes; CPU/RAM
      within budget (target < 15% one core idle-ish, RSS < 30 MB).
- [ ] No emoji icons; consistent icon set; typography sizes 10/12/14 only.
- [ ] Empty/loading/error states exist for every list/detail screen.
