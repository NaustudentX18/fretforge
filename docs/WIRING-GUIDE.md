# FretForge — DIY Handwired Wiring Guide (Pico 2 / YAGCC v0.58)

Target build: custom handwired Polybar-style guitar on a **Raspberry Pi Pico 2
(RP2350, non-W)** with YAGCC 0.58 already flashed (verified 2026-12-16).

Parts:
- 5× frets — Green, Red, Yellow, Blue, Orange (Cherry MX / Kailh Choc, 2-pin switch)
- 2× strum — Strum Up, Strum Down (Cherry MX switches)
- 2× micro switches — Select (Star Power), Start (Plus)
- 1× GY-291 **ADXL345** accelerometer (blue board) — I2C tilt sensor
- Red USB-C breakout board (VBUS / GND / D− / D+; onboard CC resistors)
- No whammy, no LEDs, no joystick, no external resistors.

**Electrical rule:** every switch connects its GPIO to **GND** when pressed.
YAGCC enables internal pull-ups, so switches are active-low. Never wire a
switch to 3V3 or VBUS. Do not use GP0/GP1 for switches — they are the I2C bus.

---

## 1. Pico 2 pin layout

Pin numbering is the standard Pico 40-pin header. Pin 1 is at the top-left when
looking at the top of the board with the USB connector at the top; pins 1–20
run down the left, pins 21–40 run up the right (pin 40 top-right).

| Function | Pico GPIO | Physical pin | Other end |
|---|---|---|---|
| Green fret | GP6 | **9** | switch contact; other contact → GND bus |
| Red fret | GP7 | **10** | switch contact; other contact → GND bus |
| Yellow fret | GP8 | **11** | switch contact; other contact → GND bus |
| Blue fret | GP9 | **12** | switch contact; other contact → GND bus |
| Orange fret | GP10 | **14** | switch contact; other contact → GND bus |
| Strum Up | GP11 | **15** | switch contact; other contact → GND bus |
| Strum Down | GP12 | **16** | switch contact; other contact → GND bus |
| Star Power (Select) | GP13 | **17** | micro switch NO; COM → GND bus |
| Plus / Start | GP14 | **19** | micro switch NO; COM → GND bus |
| ADXL345 SDA | GP0 | **1** | module SDA |
| ADXL345 SCL | GP1 | **2** | module SCL |
| ADXL345 VCC | 3V3(OUT) | **36** | module VCC (3.3 V only) |
| ADXL345 GND | GND / AGND | **33** (or 38) | module GND |
| USB-C VBUS | VBUS | **40** | red board VBUS (already wired) |
| USB-C GND | GND | **38** | red board GND (already wired) |
| USB-C D− | TP2 | back test pad | red board D− (already wired) |
| USB-C D+ | TP3 | back test pad | red board D+ (already wired) |

Switch ground bus: connect to any Pico GND pin (use **pin 8** near the frets,
or pin 13/18). All GND pins are common. Confirm continuity between the switch
ground bus and pin 38 before powering.

Spare pins left free: GP2–GP5 (pins 4–7), GP15–GP22 (pins 20–29), GP26–GP28
(pins 31, 32, 34). Do not use GP23–GP25/GP29 or the RUN pin (pin 30).

USB-C breakout: VBUS→40, GND→38, D−→TP2, D+→TP3; CC1/CC2 left open because the
red board has its own CC pull-downs (C-to-C cables work). TP1 is the close
coupled USB ground pad — optional, good for signal integrity.

---

## 2. Switch wiring details

### Cherry MX / Kailh Choc frets and strum switches (2-pin)
- Use the two switch contact pins. Ignore LED pins if the switch has them.
- One pin → the assigned GPIO pin.
- The other pin → common GND bus.
- No polarity, no resistors.

### Micro switches (3-pin: COM / NO / NC)
- Use **COM** and **NO** (normally open). Leave **NC** unconnected.
- COM → common GND bus; NO → GPIO (GP13 for Select/Star, GP14 for Start/Plus).
- Test with a multimeter: continuity between COM and NO only while pressed.
  Wiring NC by mistake makes YAGCC see the button held at rest.

### Common ground
- Daisy-chain or star all switch ground legs to one ground bus wire.
- Connect that bus to a Pico GND pin (pin 8 is next to the fret GPIOs).
- Insulate every splice with heat-shrink; label both ends of each wire.

---

## 3. GY-291 ADXL345 (blue board)

Wire by label, not by physical pin order:

| GY-291 label | Connect to |
|---|---|
| VCC | Pico **3V3(OUT) pin 36** — never VBUS/5 V |
| GND | Pico **GND pin 33 (AGND)** or pin 38 |
| SDA | Pico **GP0 pin 1** |
| SCL | Pico **GP1 pin 2** |
| CS | **3V3** (I2C mode; many GY-291 boards already pull it high) |
| SDO / ALT | Leave open (default address `0x53`; `0x1D` if high — YAGCC detects either) |
| INT / INT1 / INT2 | Leave open |

- The module has its own I2C pull-up resistors; none needed externally.
- Keep SDA/SCL wires short and route them away from the USB D+/D− pair.
- Power from 3V3 keeps the I2C lines at 3.3 V safe for the Pico.
- I2C pin pair rule in YAGCC: SDA must be an even GPIO and SCL the next odd
  pin — GP0/GP1 matches.
- If the blue board is actually an MPU-6050 (GY-521): VCC→3V3, GND→GND,
  SDA→GP0, SCL→GP1, AD0→GND (address `0x68`); YAGCC also detects it.
- If the board has only three pins (VCC/GND/DO), it is a digital tilt switch
  module, not I2C — stop and use a free GPIO (e.g. GP15) for DO instead.

---

## 4. Wiring and soldering order

Do all of this **unplugged / unpowered**. Never solder with USB power attached.

1. **Pre-solder pigtails** — cut and tin a wire for every switch and the
   ADXL345, heat-shrink the switch end, and label the Pico end. Keep wire
   runs loose enough to reach the Pico without strain.
2. **Check the existing USB-C wiring** — VBUS pin 40, GND pin 38, D− TP2,
   D+ TP3. Verify no bridge between D+/D− or to VBUS/GND; keep D+/D− short and
   twisted together. Reuse the wires already proven to enumerate.
3. **Run the switch ground bus** — solder one black wire to Pico pin 8 (GND)
   and route it to the fret, strum, and micro-switch positions. Leave a
   soldering tail at each switch.
4. **Frets, left to right** — Green GP6 (pin 9), Red GP7 (pin 10), Yellow GP8
   (pin 11), Blue GP9 (pin 12), Orange GP10 (pin 14). Signal to GPIO; other
   switch contact to the ground bus. After each one, buzzer-check GPIO↔GND:
   open when released, short when pressed.
5. **Strum** — Strum Up GP11 (pin 15), Strum Down GP12 (pin 16); second legs
   to the ground bus. Check open/closed with the multimeter.
6. **Select / Start** — Select/Star micro switch NO → GP13 (pin 17); Start/Plus
   micro switch NO → GP14 (pin 19); both COM → ground bus; NC left open.
   Check that they are open at rest and close only when pressed.
7. **ADXL345** — VCC → pin 36 (3V3), GND → pin 33 (or 38), SDA → pin 1 (GP0),
   SCL → pin 2 (GP1), CS → 3V3; leave SDO / INT open. Check continuity
   end-to-end for SDA and SCL; make sure they are not swapped.
8. **Tie grounds and strain-relieve** — confirm the switch ground bus, ADXL345
   GND, and USB-C GND all show continuity to Pico pin 38. Anchor wires with
   tape/zip ties so flexing the guitar does not pull on Pico solder joints.
9. **Pre-power checks** —
   - No short between 3V3 (pin 36) and GND.
   - No short between VBUS (pin 40) and GND.
   - D+ and D− not bridged to each other or to GND.
   - Each switch GPIO↔GND open released / closed pressed.
   - No switch wire connected to 3V3 or VBUS; GP0/GP1 only to ADXL345.
10. **Power and enumerate** — plug the red USB-C into the PC/sleeper (only one
    USB connection; do not also plug the Pico's own USB connector). Expect
    `1209:0004` “YAGCC Guitar” on Linux in Auto mode (or hold Green while
    plugging for XInput mode). Firmware must report 0.58.
11. **Configure** — open the YAGCC configurator
    (https://cr4zysh4rk.github.io/YAGCC/ in Chromium) or FretForge:
    - Map the 9 controls. Press-twice discovery finds each pin; if setting pins
      directly use GP6–GP10 frets, GP11 Up, GP12 Down, GP13 Star, GP14 Plus.
    - Tilt: choose I2C accelerometer with SDA GP0 / SCL GP1; confirm
      “ADXL345 found”; capture level (~1 s), then tilted, assign **Star Power**,
      accept the axis/threshold.
    - Choose USB mode (Auto or XInput), **Save to guitar**, unplug and replug.
12. **Verify** — in the configurator's Test/Live page confirm all 5 frets, both
    strum directions, Star, Plus, and tilt → Star Power. Then test in Clone
    Hero / YARG.

---

## 5. Quick reference pin diagram

```
                 Pico 2 (top view, USB at top)
        left header                         right header
  1  GP0  ── ADXL SDA                  40  VBUS  ── USB-C VBUS
  2  GP1  ── ADXL SCL                  39  VSYS
  3  GND                               38  GND   ── USB-C GND / ADXL GND
  4  GP2                               37  3V3_EN
  5  GP3                               36  3V3   ── ADXL VCC / CS
  6  GP4                               35  ADC_VREF
  7  GP5                               34  GP28
  8  GND  ── switch ground bus         33  AGND  ── ADXL GND (alt)
  9  GP6  ── Green                     32  GP27
 10  GP7  ── Red                       31  GP26
 11  GP8  ── Yellow                    30  RUN
 12  GP9  ── Blue                      29  GP22
 13  GND                               28  GND
 14  GP10 ── Orange                    27  GP21
 15  GP11 ── Strum Up                  26  GP20
 16  GP12 ── Strum Down                25  GP19
 17  GP13 ── Star (Select)             24  GP18
 18  GND                               23  GND
 19  GP14 ── Plus (Start)              22  GP17
 20  GP15                              21  GP16

 Back pads: TP1 GND, TP2 USB D−, TP3 USB D+, TP6 BOOTSEL
```

## 6. Recovery notes

- If YAGCC stops responding or you need to re-flash: hold **Star + Plus** while
  plugging USB, or hold the Pico **BOOTSEL** button while plugging; the board
  appears as RP2350 mass storage (`2e8a:000f`) and the YAGCC v0.58 UF2 can be
  copied over.
- If USB is not seen at all: check D+/D− (TP2/TP3), VBUS/GND, and that only one
  USB connector is plugged in; the red board's CC resistors are onboard so a
  C-to-C cable is fine.
- If one button reads stuck: it is probably wired to NC instead of NO, or its
  GPIO is shorted to GND; power off and check continuity.
