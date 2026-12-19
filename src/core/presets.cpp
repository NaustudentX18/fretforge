#include "presets.h"

namespace ff {

const std::vector<TargetPreset>& targetPresets() {
    static const std::vector<TargetPreset> kPresets = {
        {"pc-xinput", "Clone Hero / YARG / Stage Tour (PC)",
         "XInput Guitar Hero pad. Clone Hero, YARG and Stage Tour on PC or Steam Deck.",
         kModeXInput, 0, false},
        {"fortnite-keyboard", "Fortnite Festival (Keyboard)",
         "USB keyboard preset for Fortnite Festival on PC and consoles.",
         kModeKeyboard, 0, false},
        {"hid-pc", "Generic HID gamepad (PC)",
         "Plain HID gamepad. Clone Hero and YARG accept it on any host.",
         kModeHid, 0, false},
        {"ps3-gh", "PS3 Guitar Hero",
         "PS3 Guitar Hero guitar identity. Console modes hide setup: hold Plus at plug-in.",
         kModePs3Gh, 0, false},
        {"x360", "Xbox 360 guitar (RedOctane / Harmonix)",
         "XInput with an Xbox 360 guitar USB identity.",
         kModeX360, 0, false},
        {"auto", "Auto detect",
         "Detect the host console or computer and boot the matching mode.",
         kModeAuto, 0, false},
    };
    return kPresets;
}

void applyTargetPreset(MainConfig& c, const TargetPreset& p) {
    c.setUsbMode(p.usbMode);
    c.setXinputType(p.xinputType);
    c.setStarDpadLeft(p.starDpadLeft);
}

const std::vector<LightPreset>& lightPresets() {
    static const std::vector<LightPreset> kPresets = {
        {"polybar-classic", "Polybar Classic",
         "Fret colours with a solid glow, brightening on press. White strum, cyan Star.",
         {{0x22, 0xC5, 0x5E}, {0xEF, 0x44, 0x44}, {0xFA, 0xCC, 0x15}, {0x3B, 0x82, 0xF6}, {0xFB, 0x92, 0x3C}},
         {0x22, 0xD3, 0xEE}, 1 /* solid */, 170, 1 /* solid */, 1 /* colour */, 1, 1, 55, 5, 5, true},
        {"gh-classic", "Guitar Hero Classic",
         "Frets glow and flash-fade on press, Star pulses white.",
         {{0x22, 0xC5, 0x5E}, {0xEF, 0x44, 0x44}, {0xFA, 0xCC, 0x15}, {0x3B, 0x82, 0xF6}, {0xFB, 0x92, 0x3C}},
         {0xFF, 0xFF, 0xFF}, 0 /* pulse */, 140, 1, 2 /* flash + fade */, 1, 2, 60, 5, 4, true},
        {"rockband", "Rock Band",
         "Dark until played: frets flash on press, strum sweeps, Star solid gold.",
         {{0x22, 0xC5, 0x5E}, {0xEF, 0x44, 0x44}, {0xFA, 0xCC, 0x15}, {0x3B, 0x82, 0xF6}, {0xFB, 0x92, 0x3C}},
         {0xFF, 0xC1, 0x40}, 1, 190, 0 /* off */, 2, 0, 9 /* sweep */, 70, 6, 3, false},
        {"neon", "Neon",
         "Vivid fret colours, breathing idle, rainbow Star.",
         {{0x39, 0xFF, 0x14}, {0xFF, 0x2D, 0x55}, {0xFF, 0xE6, 0x00}, {0x00, 0xB3, 0xFF}, {0xFF, 0x7A, 0x00}},
         {0xFF, 0x4F, 0xD8}, 2 /* rainbow */, 220, 2 /* breathe */, 2, 2, 6 /* ripple */, 70, 7, 5, true},
        {"stealth", "Stealth",
         "Frets stay dark and light only while held.",
         {{0x22, 0xC5, 0x5E}, {0xEF, 0x44, 0x44}, {0xFA, 0xCC, 0x15}, {0x3B, 0x82, 0xF6}, {0xFB, 0x92, 0x3C}},
         {0x22, 0xD3, 0xEE}, 1, 110, 0, 1, 0, 1, 80, 4, 4, false},
        {"mono-white", "Mono White",
         "Every LED white, steady idle, dim while held.",
         {{0xFF, 0xFF, 0xFF}, {0xFF, 0xFF, 0xFF}, {0xFF, 0xFF, 0xFF}, {0xFF, 0xFF, 0xFF}, {0xFF, 0xFF, 0xFF}},
         {0xFF, 0xFF, 0xFF}, 1, 120, 1, 3 /* dim */, 1, 3, 60, 4, 4, false},
    };
    return kPresets;
}

void applyLightPreset(MainConfig& c, const LightPreset& p) {
    for (int f = 0; f < kNumFrets; f++)
        c.setFretColorAll(f, p.fretColor[f][0], p.fretColor[f][1], p.fretColor[f][2]);
    c.setStarColor(p.starColor[0], p.starColor[1], p.starColor[2]);
    c.setStarAnim(p.starAnim);
    c.setRgbBrightness(p.brightness);
    c.setZoneIdle(0, p.fretIdle);
    c.setZonePress(0, p.fretPress);
    c.setZoneIdle(1, p.strumIdle);
    c.setZonePress(1, p.strumPress);
    c.setZoneLevel(0, p.level);
    c.setZoneLevel(1, p.level);
    c.setZoneSpeed(0, p.speed);
    c.setZoneSpeed(1, p.speed);
    c.setZoneFade(0, p.fade);
    c.setZoneFade(1, p.fade);
    if (p.starFlash) c.setLedFlags(static_cast<uint8_t>(c.ledFlags() | 0x02));
    else c.setLedFlags(static_cast<uint8_t>(c.ledFlags() & ~0x02));
}

const std::vector<WiringPreset>& wiringPresets() {
    static const std::vector<WiringPreset> kPresets = {
        {"diy-handwired", "DIY handwired Pico 2",
         "Frets GP6-GP10, strum GP11/GP12, Star GP13, Plus GP14. ADXL345 on I2C0 GP0/GP1. No whammy or LEDs.",
         },
        {"polybar-usk", "Polybar USK (Whammy + LEDs)",
         "Same button pins plus a whammy on ADC0 and a WS2812 strip on GP22. Verify your pins before saving.",
         },
    };
    return kPresets;
}

void applyWiringPreset(MainConfig& c, ExtConfig& e, const WiringPreset& p) {
    (void)e;
    if (std::string_view(p.id) == "diy-handwired") {
        const uint8_t pins[kNumFunctions] = {6, 7, 8, 9, 10, 11, 12, 13, 14};
        for (int f = 0; f < kNumFunctions; f++) c.setPin(f, pins[f]);
        c.setWhammyCh(kPinNone);
        c.setWhammyInvert(false);
        c.setTiltPin(kPinNone);
        c.setAccelPins(0, 1);
        c.setTiltSensorDefault(0, kSrcAccelY, 1 /* press */, false, 35, 1900, 3100);
        c.setTiltFunc(0, kTiltFuncStar);
        c.setTiltFunc(1, kTiltFuncStar);
        c.setRgbEnabled(false);
        c.setRgbPin(kPinNone);
        c.setStrumLeds(0);
        c.setNoFretLeds(0);
        c.setTiltEnabled(false);
    } else if (std::string_view(p.id) == "polybar-usk") {
        const uint8_t pins[kNumFunctions] = {6, 7, 8, 9, 10, 11, 12, 13, 14};
        for (int f = 0; f < kNumFunctions; f++) c.setPin(f, pins[f]);
        c.setWhammyCh(0);
        c.setWhammyInvert(false);
        c.setTiltPin(kPinNone);
        c.setAccelPins(0, 1);
        c.setTiltSensorDefault(0, kSrcAccelY, 1, false, 35, 1900, 3100);
        c.setTiltFunc(0, kTiltFuncStar);
        c.setTiltFunc(1, kTiltFuncStar);
        c.setRgbEnabled(true);
        c.setRgbPin(22);
        c.setLedType(0);
        c.setLedOrder(0);
        c.setFretLeds(1);
        c.setStrumLeds(0);
        c.setRgbBrightness(150);
    }
    c.seal();
}

} // namespace ff
