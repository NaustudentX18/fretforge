#include "presets.h"
#include "sha256.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

using namespace ff;

static void test_sha256() {
    assert(sha256Hex(reinterpret_cast<const uint8_t*>(""), 0) ==
           "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    const char* abc = "abc";
    assert(sha256Hex(reinterpret_cast<const uint8_t*>(abc), 3) ==
           "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    std::string big(1000, 'a');
    assert(sha256Hex(reinterpret_cast<const uint8_t*>(big.data()), big.size()) ==
           "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3");
}

static void test_target_presets() {
    const auto& list = targetPresets();
    assert(list.size() >= 5);
    bool hasXinput = false, hasKeyboard = false, hasAuto = false;
    for (const auto& p : list) {
        if (std::string(p.id) == "pc-xinput") { hasXinput = p.usbMode == kModeXInput && p.xinputType == 0; }
        if (std::string(p.id) == "fortnite-keyboard") hasKeyboard = p.usbMode == kModeKeyboard;
        if (std::string(p.id) == "auto") hasAuto = p.usbMode == kModeAuto;
    }
    assert(hasXinput && hasKeyboard && hasAuto);
    MainConfig c = MainConfig::makeDefault();
    c.setUsbMode(kModePs3Gh);
    applyTargetPreset(c, list[0]);
    c.seal();
    assert(c.usbMode() == kModeXInput);
    assert(c.xinputType() == 0);
    assert(!c.starDpadLeft());
    assert(c.valid());
}

static void test_light_presets() {
    const auto& list = lightPresets();
    assert(list.size() == 6);
    MainConfig c = MainConfig::makeDefault();
    c.setRgbEnabled(true);
    c.setRgbPin(22);
    for (const auto& p : list) {
        const uint8_t idle = p.fretIdle, press = p.fretPress;
        assert(idle < 11);
        assert(press < 10);
        assert(p.starAnim < 7);
        assert(p.speed >= 1 && p.speed <= 10);
        assert(p.fade >= 1 && p.fade <= 10);
        applyLightPreset(c, p);
        c.seal();
        assert(c.valid());
        assert(c.fretColorComp(0, 1) == p.fretColor[0][1]);
        assert(c.starColor(2) == p.starColor[2]);
        assert(c.rgbBrightness() == p.brightness);
        assert(c.zoneIdle(0) == idle && c.zonePress(0) == press);
        assert(c.zoneIdle(1) == p.strumIdle && c.zonePress(1) == p.strumPress);
        assert(((c.ledFlags() & 2) != 0) == p.starFlash);
    }
    // No LED preset turns the strip on or off by itself; that stays an explicit toggle.
    assert(c.rgbEnabled());
}

static void test_wiring_presets() {
    const auto& list = wiringPresets();
    assert(list.size() >= 2);
    MainConfig c = MainConfig::makeDefault();
    ExtConfig e = ExtConfig::makeDefault();
    applyWiringPreset(c, e, list[0]);
    assert(c.pin(kGreen) == 6 && c.pin(kOrange) == 10);
    assert(c.pin(kStrumUp) == 11 && c.pin(kStrumDown) == 12);
    assert(c.pin(kStar) == 13 && c.pin(kPlus) == 14);
    assert(c.accelSda() == 0 && c.accelScl() == 1);
    assert(!c.hasWhammy());
    assert(!c.rgbEnabled() && c.rgbPin() == kPinNone);
    assert(c.valid());
    const auto ts = c.tiltSensor(0);
    assert(ts.src == kSrcAccelY && ts.threshold == 35 && ts.min == 1900 && ts.max == 3100);
    // second preset adds whammy + LEDs
    applyWiringPreset(c, e, list[1]);
    assert(c.hasWhammy());
    assert(c.rgbEnabled() && c.rgbPin() == 22);
    assert(c.pin(kGreen) == 6);
    assert(c.valid());
    // round-trip through the wire parser
    MainConfig c2;
    std::string err;
    assert(c2.parse(c.raw.data(), kCfgSize, &err));
    assert(c2.rgbPin() == 22 && c2.hasWhammy());
}

int main() {
    test_sha256();
    test_target_presets();
    test_light_presets();
    test_wiring_presets();
    std::printf("test_presets: all tests passed\n");
    return 0;
}
