#include "screen_wizard.h"
#include "firmware.h"
#include "keys.h"
#include "picoboot.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <chrono>

namespace ff {
namespace {

uint64_t wizNowMs() {
    using namespace std::chrono;
    return static_cast<uint64_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

const char* kFuncNames[kNumFunctions] = {"Green", "Red", "Yellow", "Blue", "Orange",
                                         "Strum Up", "Strum Down", "Star", "Plus"};
const char* kFuncShort[kNumFunctions] = {"Green", "Red", "Yellow", "Blue", "Orange",
                                         "Strm Up", "Strm Dn", "Star", "Plus"};
const char* kFretLetters[5] = {"G", "R", "Y", "B", "O"};

lv_color_t funcTone(int f) {
    if (f >= 0 && f < kNumFrets) return ui::fretColor(f);
    if (f == kStrumUp || f == kStrumDown) return ui::violet();
    return ui::accent();
}

// Console modes emulate a real console guitar and therefore do not expose YAGCC's
// vendor config interface on USB. To get back to setup, unplug and hold Plus
// (the Start switch) while plugging USB back in: firmware 0.58 then boots a
// one-off XInput setup session with the config interface, without saving.
bool modeHidesConfig(uint8_t mode) {
    switch (mode) {
        case kModePs3Gh:
        case kModePs3Rb:
        case kModeSwitch:
        case kModeWiiRb:
        case kModeOgXbox:
        case kModePs4:
        case kModeXbone:
        case kModePs5: return true;
        default: return false;
    }
}

const char* modeDescription(uint8_t mode) {
    switch (mode) {
        case kModeXInput: return "XInput guitar - YARG, Clone Hero on PC, Steam Deck";
        case kModePs3Gh: return "PS3 Guitar Hero - hold Plus at plug-in to reconfigure";
        case kModeHid: return "Generic HID gamepad - Clone Hero, YARG";
        case kModePs3Rb: return "PS3 Rock Band - hold Plus at plug-in to reconfigure";
        case kModeKeyboard: return "Keyboard - Fortnite Festival / Clone Hero";
        case kModeSwitch: return "Switch HORI guitar - hold Plus at plug-in to reconfigure";
        case kModeWiiRb: return "Wii Rock Band - hold Plus at plug-in to reconfigure";
        case kModeOgXbox: return "Original Xbox - hold Plus at plug-in to reconfigure";
        case kModePs4: return "PS4 guitar - hold Plus at plug-in to reconfigure";
        case kModeXbone: return "Xbox One guitar - hold Plus at plug-in to reconfigure";
        case kModeAuto: return "Auto - picks the best mode for the host";
        case kModePs5: return "PS5 guitar - hold Plus at plug-in to reconfigure";
        case kModeX360: return "Xbox 360 guitar (RedOctane / Harmonix)";
        default: return "";
    }
}

const char* idleName(uint8_t v) {
    static const char* names[] = {"Off", "Solid", "Breathe", "Heartbeat", "Rainbow", "Rainbow wave",
                                  "Color wave", "Sparkle", "Chase", "Fire", "Hue drift"};
    return v < 11 ? names[v] : "Solid";
}
const char* pressName(uint8_t v) {
    static const char* names[] = {"None", "Color", "Flash + fade", "Dim", "Off", "Strobe", "Ripple",
                                  "Rainbow", "Spark", "Sweep"};
    return v < 10 ? names[v] : "Color";
}

struct RgbPreset { const char* name; uint8_t r, g, b; };
const RgbPreset kPalette[10] = {
    {"Green", 0x22, 0xC5, 0x5E}, {"Red", 0xEF, 0x44, 0x44}, {"Yellow", 0xFA, 0xCC, 0x15},
    {"Blue", 0x3B, 0x82, 0xF6}, {"Orange", 0xFB, 0x92, 0x3C}, {"Purple", 0xA8, 0x55, 0xF7},
    {"Cyan", 0x22, 0xD3, 0xEE}, {"Pink", 0xF4, 0x72, 0xB6}, {"White", 0xFF, 0xFF, 0xFF},
    {"Lime", 0x84, 0xCC, 0x16},
};

int paletteIndexOf(const MainConfig& cfg, int slot) {
    const uint8_t r = cfg.fretColorComp(slot, 0), g = cfg.fretColorComp(slot, 1), b = cfg.fretColorComp(slot, 2);
    for (int i = 0; i < 10; i++) {
        if (kPalette[i].r == r && kPalette[i].g == g && kPalette[i].b == b) return i;
    }
    return -1;
}

std::string hexColor(const MainConfig& cfg, int slot) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", cfg.fretColorComp(slot, 0), cfg.fretColorComp(slot, 1),
                  cfg.fretColorComp(slot, 2));
    return buf;
}

std::string pinText(uint8_t pin) {
    if (pin == kPinNone) return "-";
    return "GP" + std::to_string(pin);
}

// Find which function or feature already uses pin. Returns empty if free; sets label.
std::string pinOwner(const MainConfig& cfg, int pin, int exceptFunc) {
    if (pin == 0 || pin == 1) return "ADXL345 I2C (GP0/GP1)";
    for (int f = 0; f < kNumFunctions; f++) {
        if (f != exceptFunc && cfg.pin(f) == pin) return kFuncNames[f];
    }
    if (cfg.tiltPin() == pin) return "tilt switch";
    if (cfg.rgbPin() == pin) return "LED data";
    if (cfg.ledClkPin() == pin) return "LED clock";
    if (cfg.hostPin() == pin) return "USB host";
    return "";
}

} // namespace

WizardScreen::WizardScreen(App& app) : Screen(app) { step_ = app.wizardStep(); }

void WizardScreen::refresh() {
    if (!view_) return;
    delete fxList_;
    fxList_ = nullptr;
    delete modeList_;
    modeList_ = nullptr;
    lv_obj_clean(view_);
    build();
}

void WizardScreen::build() {
    step_ = app_.wizardStep();
    switch (step_) {
        case 0: buildFlash(); break;
        case 1: buildInputs(); break;
        case 2: buildTilt(); break;
        case 3: buildLights(); break;
        case 4: buildModes(); break;
        default: buildFinish(); break;
    }
}

void WizardScreen::tick() {
    if (!view_) return;
    switch (step_) {
        case 0: {
            const auto& s = app_.snap();
            if (s.state != flashLastState_) {
                flashFocus_ = 0;
                refresh();
                return;
            }
            if (s.state == DeviceState::Flashing) updateFlashLive();
            break;
        }
        case 1:
            if (mapView_ == 1) mappingTick();
            break;
        case 2:
            if (calPhase_ == 1 || calPhase_ == 2) {
                const auto& s = app_.snap();
                const uint64_t now = wizNowMs();
                const bool accelOk = s.status.valid && s.status.accelType != kAccelNone &&
                                     s.status.accelRaw[0] != 0xFFFF && s.status.accelRaw[1] != 0xFFFF &&
                                     s.status.accelRaw[2] != 0xFFFF;
                if (calDetectMs_ == 0) {
                    if (!accelOk) {
                        if (now - calStartMs_ > 1800) {
                            calPhase_ = 4;
                            calErrorCode_ = 2;
                            calFocus_ = 0;
                            refresh();
                        }
                        return;
                    }
                    calDetectMs_ = now;
                    calStartMs_ = now;
                    calLastSampleMs_ = 0;
                    calSamples_ = 0;
                    calSum_[0] = calSum_[1] = calSum_[2] = 0;
                    refresh();
                    return;
                }
                if (!accelOk) {
                    if (now - calStartMs_ > 3000) {
                        calPhase_ = 4;
                        calErrorCode_ = 3;
                        calFocus_ = 0;
                        refresh();
                    }
                    return;
                }
                // Live raw readout
                if (calRaw_) {
                    char buf[64];
                    std::snprintf(buf, sizeof(buf), "X %4u   Y %4u   Z %4u", s.status.accelRaw[0],
                                  s.status.accelRaw[1], s.status.accelRaw[2]);
                    ui::setText(calRaw_, buf);
                }
                if (now - calLastSampleMs_ >= 40) {
                    calLastSampleMs_ = now;
                    for (int a = 0; a < 3; a++) calSum_[a] += static_cast<double>(s.status.accelRaw[a]);
                    calSamples_++;
                    if (calBarFill_) {
                        const int w = std::max(4, calBarW_ * std::min(22, calSamples_) / 22);
                        lv_obj_set_width(calBarFill_, w);
                    }
                }
                if (calSamples_ >= 22) {
                    double avg[3];
                    for (int a = 0; a < 3; a++) avg[a] = calSum_[a] / static_cast<double>(calSamples_);
                    if (calPhase_ == 1) {
                        for (int a = 0; a < 3; a++) calLevel_[a] = avg[a];
                        calPhase_ = 2;
                        calDetectMs_ = now; // accel already known present
                        calStartMs_ = now;
                        calLastSampleMs_ = 0;
                        calSamples_ = 0;
                        calSum_[0] = calSum_[1] = calSum_[2] = 0;
                        refresh();
                    } else {
                        for (int a = 0; a < 3; a++) calTilted_[a] = avg[a];
                        double best = -1.0;
                        int axis = 0;
                        for (int a = 0; a < 3; a++) {
                            const double d = std::fabs(calTilted_[a] - calLevel_[a]);
                            if (d > best) { best = d; axis = a; }
                        }
                        if (best < 100.0) {
                            calPhase_ = 4;
                            calErrorCode_ = 1;
                            calFocus_ = 0;
                            refresh();
                        } else {
                            calRange_ = best;
                            finishTiltConfig(calLevel_, calTilted_, axis);
                        }
                    }
                }
            } else if (calPhase_ == 3) {
                updateTiltLive();
            }
            break;
        case 3:
            break;
        case 4:
            break;
        default: {
            break;
        }
    }
}

void WizardScreen::onKey(uint32_t key) {
    switch (step_) {
        case 0: keyFlash(key); break;
        case 1: keyInputs(key); break;
        case 2: keyTilt(key); break;
        case 3: keyLights(key); break;
        case 4: keyModes(key); break;
        default: keyFinish(key); break;
    }
}

std::string WizardScreen::helpText() const {
    switch (step_) {
        case 0: return "Flash step. Put the Pico 2 in BOOTSEL (hold BOOTSEL while plugging it into the CPZ USB-A port in HOST mode) and press Flash firmware. Only RP2350 / Pico 2 YAGCC firmware is bundled.";
        case 1: return "Inputs step. Choose Map Inputs, then press and release each control once. Each press is saved right away. GP0 and GP1 are reserved for the ADXL345 I2C bus.";
        case 2: return "Tilt step. Keep the guitar level and still for the first capture, then tilt the neck up for the second. FretForge picks the axis, range and invert automatically.";
        case 3: return "Lights step. Pick a fret, then choose a preset color. Effects tab changes brightness and LED idle/press effects. With no LED strip fitted this step is skipped.";
        case 4: return "Modes step. Pick the default USB mode for your console or PC, press ENTER to save, then reconnect the guitar to apply it.";
        default: return "Finish. Review the summary, run a Live test, restart the guitar to apply the USB mode, or go Home.";
    }
}

// ---------------------------------------------------------------- Flash

void WizardScreen::buildFlash() {
    lv_obj_t* v = view_;
    const auto& s = app_.snap();
    flashLastState_ = s.state;
    std::string badge = "OFFLINE";
    std::string bcol = "";
    switch (s.state) {
        case DeviceState::Ready: badge = "READY"; bcol = "ok"; break;
        case DeviceState::BootromDetected: badge = "BOOTSEL"; bcol = "warn"; break;
        case DeviceState::Flashing: badge = "FLASH"; bcol = "warn"; break;
        case DeviceState::Rebooting: badge = "REBOOT"; bcol = "warn"; break;
        case DeviceState::UnsupportedOfficial: badge = "3DPCS"; bcol = "danger"; break;
        case DeviceState::Error: badge = "ERROR"; bcol = "danger"; break;
        default: break;
    }
    ui::drawTitleBar(v, "Wizard 1/6 - Flash", badge, true, bcol);

    if (s.state == DeviceState::BootromDetected) {
        const auto fwList = listFirmware();
        const FirmwareFile* fw = findFirmware(fwList, app_.firmwareId());
        if (!fw) fw = findFirmware(fwList, "pico2");
        const bool fwOk = fw && fw->exists && fw->size > 0;
        char meta[96]{};
        if (fwOk) {
            std::snprintf(meta, sizeof(meta), "%s - %zu KB - sha %s", fw->file.c_str(),
                          (fw->size + 1023) / 1024, fw->sha256.substr(0, 10).c_str());
        } else {
            std::snprintf(meta, sizeof(meta), "Firmware file missing from assets/firmware");
        }
        ui::box(v, 8, 24, 304, 86, ui::surface(), 7, true, ui::border());
        ui::label(v, "PICO 2 IN BOOTSEL", 18, 31, 280, ui::f12(), ui::accent());
        ui::label(v, fw && fw->exists ? "Ready to flash YAGCC 0.58" : "Firmware image missing", 18, 47, 284, ui::f14(),
                  fw && fw->exists ? ui::text() : ui::danger());
        ui::label(v, std::string("Image: ") + (fw ? fw->label : std::string("(none)")) + "  (Z/C to switch)",
                  18, 67, 284, ui::f10(), ui::muted());
        ui::label(v, meta, 18, 80, 284, ui::f10(), ui::muted());
        ui::button(v, 60, 114, 200, 24, fwOk ? "FLASH FIRMWARE" : "NO FIRMWARE", true, !fwOk);
        ui::drawHintBar(v, {{"ENTER", "Flash"}, {"Z/C", "Image"}, {"ESC", "Back"}});
        return;
    }
    if (s.state == DeviceState::Flashing) {
        ui::box(v, 8, 24, 304, 104, ui::surface(), 7, true, ui::border());
        ui::label(v, "Flashing YAGCC 0.58", 18, 32, 284, ui::f14(), ui::text());
        flashStage_ = ui::label(v, flashStageName(s.flash.stage), 18, 50, 284, ui::f12(), ui::accent());
        ui::box(v, 18, 72, 264, 8, ui::surface2(), 4, true, ui::border());
        flashBarW_ = 264;
        flashBarFill_ = ui::box(v, 18, 72, 0, 8, ui::accent(), 4);
        flashPct_ = ui::label(v, std::to_string(s.flash.percent) + "%", 18, 84, 264, ui::f14(), ui::text(),
                              LV_TEXT_ALIGN_CENTER);
        ui::label(v, "Keep USB-A connected - do not unplug the Pico 2", 18, 104, 284, ui::f10(), ui::muted(),
                  LV_TEXT_ALIGN_CENTER);
        updateFlashLive();
        ui::drawHintBar(v, {{"", "Please wait"}});
        return;
    }
    if (s.state == DeviceState::Rebooting) {
        ui::box(v, 8, 24, 304, 100, ui::surface(), 7, true, ui::border());
        ui::label(v, "Firmware written", 18, 34, 284, ui::f14(), ui::accent());
        ui::label(v, "Restarting the controller...", 18, 55, 284, ui::f12(), ui::text());
        ui::label(v, "Waiting for the YAGCC controller to appear.\nThis usually takes a few seconds.", 18, 76, 284,
                  ui::f10(), ui::muted());
        lv_obj_t* l = lv_obj_get_child(v, lv_obj_get_child_cnt(v) - 1);
        ui::wrapLabel(l);
        ui::drawHintBar(v, {{"", "Waiting for controller"}});
        return;
    }
    if (s.state == DeviceState::Ready) {
        ui::box(v, 8, 24, 304, 86, ui::surface(), 7, true, ui::border());
        ui::label(v, "YAGCC 0.58 is installed", 18, 31, 284, ui::f12(), ui::accent());
        ui::label(v, "Firmware up to date - Pico 2", 18, 47, 284, ui::f14(), ui::text());
        ui::label(v, "Continue to map inputs. To re-flash, put the Pico 2\nin BOOTSEL first (hold BOOTSEL while plugging).",
                  18, 67, 284, ui::f10(), ui::muted());
        ui::button(v, 8, 114, 146, 24, "CONTINUE >", flashFocus_ == 0);
        ui::button(v, 166, 114, 146, 24, "RE-FLASH", flashFocus_ == 1);
        ui::drawHintBar(v, {{"ENTER", "Next"}, {"Z/C", "Select"}, {"ESC", "Back"}});
        return;
    }
    if (s.state == DeviceState::UnsupportedOfficial) {
        ui::box(v, 8, 24, 304, 72, ui::surface(), 7, true, ui::danger());
        ui::label(v, "3DPCS firmware found", 18, 31, 284, ui::f14(), ui::text());
        lv_obj_t* warn = ui::label(v, "USB 2e8a:1178 - official 3DPCS firmware is RP2040-only.\nFretForge requires YAGCC on Pico 2 (RP2350).", 18, 50, 284,
                                   ui::f10(), ui::muted());
        ui::wrapLabel(warn);
        ui::button(v, 8, 104, 146, 24, "MOCK DEVICE", flashFocus_ == 0);
        ui::button(v, 166, 104, 146, 24, "BACK", flashFocus_ == 1);
        ui::drawHintBar(v, {{"Z/C", "Select"}, {"ENTER", "Open"}, {"ESC", "Back"}});
        return;
    }
    // Disconnected / Error
    ui::box(v, 8, 24, 304, 86, ui::surface(), 7, true, ui::border());
    ui::label(v, "Put Pico 2 in BOOTSEL", 18, 31, 284, ui::f14(), ui::text());
    ui::label(v, "1  Flip CPZ USB switch to HOST (right USB-A)", 18, 51, 284, ui::f10(), ui::accent());
    ui::label(v, "2  Hold BOOTSEL and plug Pico 2 into USB-A", 18, 67, 284, ui::f10(), ui::accent());
    ui::label(v, "3  Release BOOTSEL - waiting for 2e8a:000f", 18, 83, 284, ui::f10(), ui::muted());
    if (!s.message.empty()) {
        ui::label(v, s.message, 18, 96, 284, ui::f10(), ui::danger());
    }
    ui::button(v, 8, 114, 146, 24, "RECHECK", flashFocus_ == 0);
    ui::button(v, 166, 114, 146, 24, "MOCK DEVICE", flashFocus_ == 1);
    ui::drawHintBar(v, {{"Z/C", "Select"}, {"ENTER", "Use"}, {"ESC", "Back"}});
}

void WizardScreen::updateFlashLive() {
    const auto& s = app_.snap();
    if (flashStage_) ui::setText(flashStage_, flashStageName(s.flash.stage));
    if (flashPct_) ui::setText(flashPct_, std::to_string(s.flash.percent) + "%");
    if (flashBarFill_) {
        const int pct = std::max(0, std::min(100, s.flash.percent));
        lv_obj_set_width(flashBarFill_, std::max(2, flashBarW_ * pct / 100));
    }
}

void WizardScreen::keyFlash(uint32_t key) {
    const DeviceState st = app_.snap().state;
    if (key == kKeyEsc) {
        app_.back();
        return;
    }
    if (key == kKeyLeft || key == kKeyRight) {
        if (st == DeviceState::BootromDetected) {
            const std::string cur = app_.firmwareId();
            app_.setFirmwareId(cur == "pico2" ? "pico2_w" : "pico2", true);
            refresh();
        } else if (st == DeviceState::Ready || st == DeviceState::Disconnected || st == DeviceState::Error ||
            st == DeviceState::UnsupportedOfficial) {
            flashFocus_ = flashFocus_ ? 0 : 1;
            refresh();
        }
        return;
    }
    if (key != kKeyEnter && key != ' ') return;
    if (st == DeviceState::BootromDetected) {
        app_.showDialog("Flash YAGCC 0.58?", "This replaces the firmware on your Pico 2. Keep USB-A connected until it restarts.",
                        "Flash", [&app = app_] { app.startFlash(); });
    } else if (st == DeviceState::Ready) {
        if (flashFocus_ == 0) {
            app_.setWizardStep(1);
        } else {
            app_.showDialog("Re-flash firmware",
                            "Put the Pico 2 in BOOTSEL first: hold BOOTSEL while plugging it into the CPZ USB-A port, then confirm.",
                            "Flash", [&app = app_] {
                                if (app.snap().state == DeviceState::BootromDetected) app.startFlash();
                                else app.toast("Put Pico 2 in BOOTSEL first (hold BOOTSEL while plugging USB-A)", true);
                            });
        }
    } else if (st == DeviceState::UnsupportedOfficial) {
        if (flashFocus_ == 1) app_.back();
        else app_.device().enableMock();
    } else if (st == DeviceState::Disconnected || st == DeviceState::Error) {
        if (flashFocus_ == 0) app_.toast("Still waiting for Pico 2 in BOOTSEL (2e8a:000f)...");
        else app_.device().enableMock();
    }
}

// ---------------------------------------------------------------- Inputs

void WizardScreen::buildInputs() {
    lv_obj_t* v = view_;
    const auto& s = app_.snap();
    const bool ready = app_.haveConfig() && s.state == DeviceState::Ready;
    if (mapView_ == 0) {
        int mapped = 0;
        if (ready) {
            for (int f = 0; f < kNumFunctions; f++) if (app_.cfg().pin(f) != kPinNone) mapped++;
        }
        const std::string badge = std::to_string(mapped) + "/9";
        ui::drawTitleBar(v, "Wizard 2/6 - Inputs", badge, true, mapped == 9 ? "ok" : "violet");
        ui::label(v, ready ? "Map every control to its GPIO pin" : "Waiting for a ready controller",
                  8, 23, 304, ui::f10(), ui::muted());
        for (int f = 0; f < kNumFunctions; f++) {
            const int col = f % 3, row = f / 3;
            const int x = 8 + col * 102, y = 37 + row * 26;
            lv_obj_t* cell = ui::box(v, x, y, 98, 22, ui::surface(), 4, true, ui::border());
            ui::box(cell, 1, 1, 3, 20, funcTone(f), 1);
            ui::label(cell, kFuncShort[f], 7, 5, 58, ui::f10(), ui::text());
            const uint8_t pin = ready ? app_.cfg().pin(f) : kPinNone;
            ui::label(cell, pinText(pin), 60, 5, 34, ui::f10(), pin == kPinNone ? ui::muted() : ui::accent(),
                      LV_TEXT_ALIGN_RIGHT);
        }
        ui::button(v, 8, 116, 146, 24, "MAP INPUTS", inputFocus_ == 0, !ready);
        ui::button(v, 166, 116, 146, 24, "CLEAR ALL", inputFocus_ == 1, !ready, ui::danger());
        ui::drawHintBar(v, {{"Z/C", "Select"}, {"ENTER", "Open"}, {"ESC", "Back"}});
        return;
    }
    if (mapView_ == 1) {
        ui::drawTitleBar(v, "Wizard 2/6 - Map", std::to_string(mapIdx_ + 1) + "/9", true, "violet");
        std::string prompt = std::string("Map ") + kFuncNames[mapIdx_];
        if (mapIdx_ < kNumFrets) prompt += " fret";
        else if (mapIdx_ == kStrumUp || mapIdx_ == kStrumDown) prompt += " switch";
        else prompt += " button";
        lv_obj_t* card = ui::box(v, 8, 24, 304, 44, ui::surface(), 7, true, ui::border());
        mapDot_ = ui::box(card, 10, 10, 24, 24, funcTone(mapIdx_), 12, true, funcTone(mapIdx_));
        if (mapIdx_ < kNumFrets) {
            ui::label(mapDot_, kFretLetters[mapIdx_], 0, 5, 24, ui::f12(), ui::bg(), LV_TEXT_ALIGN_CENTER);
        }
        mapPrompt_ = ui::label(card, prompt, 42, 5, 250, ui::f14(), ui::text());
        mapSub_ = ui::label(card, "Press the control now...", 42, 24, 250, ui::f10(), ui::muted());
        mapFooter_ = ui::label(v, "", 10, 72, 300, ui::f10(), ui::muted());
        for (int f = 0; f < kNumFunctions; f++) {
            const int col = f % 3, row = f / 3;
            const int x = 8 + col * 102, y = 86 + row * 16;
            const uint8_t pin = ready ? app_.cfg().pin(f) : kPinNone;
            const bool current = f == mapIdx_;
            lv_color_t br = current ? ui::accent() : (pin != kPinNone ? ui::accentDim() : ui::border());
            lv_obj_t* cell = ui::box(v, x, y, 98, 14, current ? ui::surface2() : ui::surface(), 3, true, br);
            std::string txt = std::string(kFuncShort[f]) + " " + pinText(pin);
            ui::label(cell, txt, 0, 2, 98, ui::f10(), pin == kPinNone ? ui::muted() : ui::text(),
                      LV_TEXT_ALIGN_CENTER);
        }
        ui::label(v, "Press & release each control - GP0/GP1 are I2C", 8, 135, 304, ui::f10(), ui::muted(),
                  LV_TEXT_ALIGN_CENTER);
        if (mapError_.empty()) {
            if (mapWaitReleasePin_ >= 0) {
                ui::setText(mapSub_, "Release " + pinText(static_cast<uint8_t>(mapWaitReleasePin_)) + "...");
            }
            if (mapIdx_ > 0) {
                const int prev = mapIdx_ - 1;
                ui::setText(mapFooter_, std::string("Saved: ") + kFuncNames[prev] + " -> " +
                                      pinText(ready ? app_.cfg().pin(prev) : kPinNone));
            } else {
                ui::setText(mapFooter_, "Tip: press the same way you play in Clone Hero");
            }
        } else {
            ui::setText(mapSub_, "Choose another control or release");
            lv_obj_set_style_text_color(mapFooter_, ui::danger(), 0);
            ui::setText(mapFooter_, mapError_);
        }
        ui::drawHintBar(v, {{"ENTER", "Skip"}, {"BKSP", "Clear"}, {"ESC", "Done"}});
        return;
    }
    // Done view
    ui::drawTitleBar(v, "Wizard 2/6 - Inputs", "DONE", true, "ok");
    ui::box(v, 8, 24, 304, 84, ui::surface(), 7, true, ui::border());
    ui::label(v, "All 9 controls mapped", 18, 31, 284, ui::f14(), ui::accent());
    ui::label(v, "Every press was saved to the guitar.", 18, 49, 284, ui::f10(), ui::muted());
    for (int row = 0; row < 3; row++) {
        const int f0 = row * 3;
        std::string line;
        for (int i = 0; i < 3; i++) {
            const int f = f0 + i;
            if (i) line += " - ";
            line += std::string(kFuncNames[f]);
            if (f == kStrumUp) line = (i ? line : "") ; // names long; keep short below
            // shorten names for grid line
        }
        line.clear();
        for (int i = 0; i < 3; i++) {
            const int f = f0 + i;
            if (i) line += " - ";
            std::string nm = kFuncNames[f];
            if (f == kStrumUp) nm = "StrmUp";
            else if (f == kStrumDown) nm = "StrmDn";
            line += nm + " " + pinText(ready ? app_.cfg().pin(f) : kPinNone);
        }
        ui::label(v, line, 18, 64 + row * 12, 284, ui::f10(), ui::text());
    }
    ui::button(v, 8, 116, 146, 24, "CONTINUE >", inputFocus_ == 0);
    ui::button(v, 166, 116, 146, 24, "REMAP ALL", inputFocus_ == 1);
    ui::drawHintBar(v, {{"Z/C", "Select"}, {"ENTER", "Open"}, {"ESC", "Back"}});
}

void WizardScreen::startMapping(int startIdx) {
    mapView_ = 1;
    mapIdx_ = std::max(0, std::min(kNumFunctions - 1, startIdx));
    mapWaitReleasePin_ = -1;
    mapConflictWait_ = false;
    mapError_.clear();
    const auto& st = app_.snap().status;
    mapPrevMask_ = st.valid ? ((~st.mask) & ((1u << kNumDigitalPins) - 1u)) : 0xFFFFFFFFu;
    refresh();
}

void WizardScreen::advanceMapping() {
    mapWaitReleasePin_ = -1;
    mapConflictWait_ = false;
    mapError_.clear();
    mapIdx_++;
    if (mapIdx_ >= kNumFunctions) {
        mapView_ = 2;
        inputFocus_ = 0;
    }
    refresh();
}

void WizardScreen::mappingTick() {
    if (!app_.haveConfig() || app_.snap().state != DeviceState::Ready) return;
    const auto& st = app_.snap().status;
    if (!st.valid) return;
    auto& cfg = app_.cfg();
    uint32_t pressed = (~st.mask) & ((1u << kNumDigitalPins) - 1u);
    if (mapWaitReleasePin_ >= 0) {
        if ((pressed & (1u << mapWaitReleasePin_)) == 0) {
            mapWaitReleasePin_ = -1;
            mapPrevMask_ = pressed;
            if (mapConflictWait_) {
                mapConflictWait_ = false;
                mapError_.clear();
                refresh();
            } else {
                advanceMapping();
            }
        } else {
            const std::string desired = "Release GP" + std::to_string(mapWaitReleasePin_) + "...";
            if (mapSub_ && desired != lv_label_get_text(mapSub_)) ui::setText(mapSub_, desired);
        }
        return;
    }
    const uint32_t newly = pressed & ~mapPrevMask_;
    mapPrevMask_ = pressed;
    if (!newly) return;
    const int pin = __builtin_ctz(newly);
    const std::string owner = pinOwner(cfg, pin, mapIdx_);
    if (!owner.empty()) {
        mapError_ = "GP" + std::to_string(pin) + " already used by " + owner;
        mapWaitReleasePin_ = pin;
        mapConflictWait_ = true;
        refresh();
        return;
    }
    cfg.setPin(mapIdx_, static_cast<uint8_t>(pin));
    cfg.seal();
    app_.applyConfig(true, false);
    mapError_.clear();
    mapWaitReleasePin_ = pin;
    refresh();
}

void WizardScreen::keyInputs(uint32_t key) {
    if (mapView_ == 0) {
        if (key == kKeyLeft || key == kKeyRight) {
            inputFocus_ = inputFocus_ ? 0 : 1;
            refresh();
        } else if (key == kKeyEnter || key == ' ') {
            if (!app_.haveConfig() || app_.snap().state != DeviceState::Ready) {
                app_.toast("Connect and flash a Pico 2 first", true);
                return;
            }
            if (inputFocus_ == 0) {
                int first = -1;
                for (int f = 0; f < kNumFunctions; f++) {
                    if (app_.cfg().pin(f) == kPinNone) { first = f; break; }
                }
                startMapping(first >= 0 ? first : 0);
            } else {
                app_.showDialog("Clear mapped inputs?", "Unmaps all 9 controls. Other settings stay intact.", "Clear",
                                [&app = app_] {
                                    for (int f = 0; f < kNumFunctions; f++) app.cfg().setPin(f, kPinNone);
                                    app.cfg().seal();
                                    app.applyConfig(true, true);
                                    app.rebuild();
                                });
            }
        } else if (key == kKeyEsc) {
            app_.back();
        }
        return;
    }
    if (mapView_ == 1) {
        if (key == kKeyEsc) {
            mapView_ = 0;
            inputFocus_ = 0;
            refresh();
        } else if (key == kKeyEnter) {
            advanceMapping();
        } else if (key == kKeyBackspace) {
            if (!app_.haveConfig()) return;
            app_.cfg().setPin(mapIdx_, kPinNone);
            app_.cfg().seal();
            app_.applyConfig(true, false);
            mapWaitReleasePin_ = -1;
            mapConflictWait_ = false;
            mapError_.clear();
            refresh();
        }
        return;
    }
    // done view
    if (key == kKeyLeft || key == kKeyRight) {
        inputFocus_ = inputFocus_ ? 0 : 1;
        refresh();
    } else if (key == kKeyEnter || key == ' ') {
        if (inputFocus_ == 0) app_.setWizardStep(2);
        else startMapping(0);
    } else if (key == kKeyEsc) {
        app_.back();
    }
}

// ---------------------------------------------------------------- Tilt

std::string WizardScreen::tiltIntroStatus() const {
    const auto& s = app_.snap();
    if (app_.haveConfig()) {
        const auto ts = app_.cfg().tiltSensor(0);
        if (ts.src != kPinNone) {
            std::string src;
            if (ts.src >= kSrcAccelX && ts.src <= kSrcAccelZ) {
                const char axis = "XYZ"[ts.src - kSrcAccelX];
                src = std::string("ADXL345 axis ") + axis;
            } else if (ts.src <= 2) {
                src = "ADC" + std::to_string(ts.src);
            } else {
                src = "source " + std::to_string(ts.src);
            }
            const char* acts = "Star Power";
            const uint8_t tf = app_.cfg().tiltFunc(1);
            if (ts.target == 0) acts = "Whammy";
            else if (tf == 0 || tf == 8) acts = "Star Power";
            else if (tf == 1) acts = "Green"; else if (tf == 2) acts = "Red";
            else if (tf == 3) acts = "Yellow"; else if (tf == 4) acts = "Blue";
            else if (tf == 5) acts = "Orange"; else if (tf == 6) acts = "Strum Up";
            else if (tf == 7) acts = "Strum Down"; else if (tf == 9) acts = "Plus";
            return "Configured: " + src + " - " + acts + " @ " + std::to_string(ts.threshold) + "%";
        }
    }
    if (s.status.valid) {
        if (s.status.accelType != kAccelNone) {
            return std::string(accelTypeName(s.status.accelType)) + " found on GP0/GP1";
        }
        return "No accelerometer detected yet on GP0/GP1";
    }
    return "Waiting for controller...";
}

void WizardScreen::buildTilt() {
    lv_obj_t* v = view_;
    const auto& s = app_.snap();
    const bool ready = app_.haveConfig() && s.state == DeviceState::Ready;
    ui::drawTitleBar(v, "Wizard 3/6 - Tilt", calPhase_ == 3 ? "DONE" : (calPhase_ == 4 ? "ERROR" : "ADXL"), true,
                     calPhase_ == 3 ? "ok" : (calPhase_ == 4 ? "danger" : "violet"));

    if (calPhase_ == 0) {
        ui::box(v, 8, 24, 304, 78, ui::surface(), 7, true, ui::border());
        ui::label(v, "ADXL345 tilt sensor", 18, 31, 284, ui::f14(), ui::text());
        ui::label(v, tiltIntroStatus(), 18, 51, 284, ui::f12(), ready ? ui::accent() : ui::muted());
        lv_obj_t* desc = ui::label(v, "Wired to I2C0: SDA GP0 - SCL GP1 - 3V3 - GND.\nWe capture LEVEL + TILTED, then pick the axis.",
                                  18, 69, 284, ui::f10(), ui::muted());
        ui::wrapLabel(desc);
        const bool configured = ready && app_.cfg().tiltSensor(0).src != kPinNone;
        ui::button(v, 8, 114, 146, 24, configured ? "RECAPTURE" : "START CAPTURE", calFocus_ == 0);
        ui::button(v, 166, 114, 146, 24, "SKIP >", calFocus_ == 1);
        ui::drawHintBar(v, {{"Z/C", "Select"}, {"ENTER", "Open"}, {"ESC", "Back"}});
        return;
    }
    if (calPhase_ == 1 || calPhase_ == 2) {
        const bool level = calPhase_ == 1;
        ui::box(v, 8, 24, 304, 102, ui::surface(), 7, true, ui::border());
        ui::label(v, level ? "Step A - Hold guitar LEVEL" : "Step B - Tilt guitar UP", 18, 32, 284, ui::f14(),
                  ui::text());
        calStatus_ = ui::label(v, level ? "Rest it in normal playing position" : "Lift the neck like Star Power",
                               18, 52, 284, ui::f12(), ui::accent());
        calSub_ = ui::label(v, calDetectMs_ == 0 ? "Detecting ADXL345 on GP0/GP1..." : "Keep still - sampling...", 18,
                            71, 284, ui::f10(), ui::muted());
        calRaw_ = ui::label(v, "X ----   Y ----   Z ----", 18, 86, 284, ui::f10(), ui::muted());
        ui::box(v, 18, 102, 264, 8, ui::surface2(), 4, true, ui::border());
        calBarW_ = 264;
        calBarFill_ = ui::box(v, 18, 102, 4, 8, ui::accent(), 4);
        if (calBarFill_) {
            const int w = std::max(4, calBarW_ * std::min(22, calSamples_) / 22);
            lv_obj_set_width(calBarFill_, w);
        }
        ui::label(v, "Capture 1 of 2 - hold still", 18, 115, 284, ui::f10(), ui::muted(), LV_TEXT_ALIGN_CENTER);
        ui::drawHintBar(v, {{"ESC", "Cancel"}, {"", "Hold still"}});
        return;
    }
    if (calPhase_ == 3) {
        const auto ts = ready ? app_.cfg().tiltSensor(0) : MainConfig::TiltSensor{};
        const char axis = (ts.src >= kSrcAccelX && ts.src <= kSrcAccelZ) ? "XYZ"[ts.src - kSrcAccelX] : '?';
        ui::box(v, 8, 24, 304, 80, ui::surface(), 7, true, ui::border());
        ui::label(v, "Tilt configured", 18, 31, 284, ui::f14(), ui::accent());
        ui::label(v, std::string("ADXL345 - using axis ") + axis + " - " + std::to_string(ts.threshold) + "% trigger",
                  18, 51, 284, ui::f12(), ui::text());
        char detail[96];
        std::snprintf(detail, sizeof(detail), "Range %u-%u - %s - trigger %u%%", ts.min, ts.max,
                      ts.invert ? "inverted" : "normal", ts.threshold);
        ui::label(v, detail, 18, 68, 284, ui::f10(), ui::muted());
        ui::box(v, 18, 84, 264, 7, ui::surface2(), 3, true, ui::border());
        tiltLiveW_ = 264;
        tiltMeterFill_ = ui::box(v, 18, 84, 0, 7, ui::accent(), 3);
        tiltStateLbl_ = ui::label(v, "Tilt: waiting", 18, 94, 284, ui::f10(), ui::muted());
        ui::button(v, 8, 116, 146, 24, "CONTINUE >", calFocus_ == 0);
        ui::button(v, 166, 116, 146, 24, "RECAPTURE", calFocus_ == 1);
        updateTiltLive();
        ui::drawHintBar(v, {{"Z/C", "Select"}, {"ENTER", "Open"}, {"ESC", "Back"}});
        return;
    }
    // calPhase_ == 4 error
    std::string title = "Calibration failed";
    std::string msg = "Positions too close - tilt the guitar further and try again.";
    if (calErrorCode_ == 2) {
        title = "ADXL345 not found";
        msg = "No accelerometer on GP0/GP1. Check SDA GP0, SCL GP1, 3V3 and GND, then try again.";
    } else if (calErrorCode_ == 3) {
        title = "No sensor readings";
        msg = "The accelerometer stopped reporting. Re-check the wiring and try again.";
    }
    ui::box(v, 8, 24, 304, 78, ui::surface(), 7, true, ui::danger());
    ui::label(v, title, 18, 31, 284, ui::f14(), ui::danger());
    lv_obj_t* ml = ui::label(v, msg, 18, 51, 284, ui::f10(), ui::muted());
    ui::wrapLabel(ml);
    ui::button(v, 8, 114, 146, 24, "TRY AGAIN", calFocus_ == 0);
    ui::button(v, 166, 114, 146, 24, "SKIP >", calFocus_ == 1);
    ui::drawHintBar(v, {{"Z/C", "Select"}, {"ENTER", "Open"}, {"ESC", "Back"}});
}

void WizardScreen::updateTiltLive() {
    if (!app_.haveConfig()) return;
    const auto ts = app_.cfg().tiltSensor(0);
    const auto& s = app_.snap();
    const int raw = tiltSourceRaw(s.status, ts.src);
    const int pct = tiltValuePercent(s.status, ts.src, ts.invert, ts.min, ts.max);
    if (tiltMeterFill_) {
        const int w = pct < 0 ? 0 : std::max(3, tiltLiveW_ * pct / 100);
        lv_obj_set_width(tiltMeterFill_, w);
        lv_obj_set_style_bg_color(tiltMeterFill_, pct >= 0 && pct >= ts.threshold ? ui::accent() : ui::violet(), 0);
    }
    if (tiltStateLbl_) {
        char buf[80];
        if (pct < 0) std::snprintf(buf, sizeof(buf), "Tilt: no reading%s", raw < 0 ? "" : "");
        else std::snprintf(buf, sizeof(buf), "Tilt %d%% - %s", pct, pct >= ts.threshold ? "STAR POWER" : "level");
        ui::setText(tiltStateLbl_, buf);
    }
}

void WizardScreen::startTiltCapture() {
    if (!app_.haveConfig() || app_.snap().state != DeviceState::Ready) {
        app_.toast("Connect and flash a Pico 2 first", true);
        return;
    }
    auto& cfg = app_.cfg();
    const bool changed = cfg.accelSda() != 0 || cfg.accelScl() != 1;
    cfg.setAccelPins(0, 1);
    cfg.setTiltFunc(1, kTiltFuncStar);
    cfg.setTiltEnabled(true);
    cfg.seal();
    app_.applyConfig(true, changed);
    calPhase_ = 1;
    calDetectMs_ = 0;
    calStartMs_ = wizNowMs();
    calLastSampleMs_ = 0;
    calSamples_ = 0;
    calSum_[0] = calSum_[1] = calSum_[2] = 0;
    calLevel_[0] = calLevel_[1] = calLevel_[2] = 0;
    calTilted_[0] = calTilted_[1] = calTilted_[2] = 0;
    calFocus_ = 0;
    calErrorCode_ = 0;
    refresh();
}

void WizardScreen::finishTiltConfig(double level[3], double tilted[3], int axis) {
    auto& cfg = app_.cfg();
    auto ts = cfg.tiltSensor(0);
    const double lv = level[axis], tv = tilted[axis];
    ts.src = static_cast<uint8_t>(kSrcAccelX + axis);
    ts.target = 1; // ATILT_STAR (press)
    ts.invert = lv > tv ? 1 : 0;
    ts.threshold = 35;
    ts.min = static_cast<uint16_t>(std::max(0.0, std::min(4095.0, std::floor(std::min(lv, tv)))));
    ts.max = static_cast<uint16_t>(std::max(0.0, std::min(4095.0, std::ceil(std::max(lv, tv)))));
    if (ts.max <= ts.min + 8) ts.max = static_cast<uint16_t>(std::min(4095, ts.min + 9));
    cfg.setTiltSensor(0, ts);
    cfg.setAccelPins(0, 1);
    cfg.setTiltFunc(1, kTiltFuncStar);
    cfg.seal();
    app_.applyConfig(true, true);
    calAxis_ = axis;
    calPhase_ = 3;
    calFocus_ = 0;
    refresh();
}

void WizardScreen::keyTilt(uint32_t key) {
    if (key == kKeyEsc) {
        if (calPhase_ == 1 || calPhase_ == 2) {
            calPhase_ = 0;
            calFocus_ = 0;
            refresh();
        } else if (calPhase_ == 3 || calPhase_ == 4) {
            calPhase_ = 0;
            calFocus_ = 0;
            refresh();
        } else {
            app_.back();
        }
        return;
    }
    if (calPhase_ == 1 || calPhase_ == 2) return;
    if (key == kKeyLeft || key == kKeyRight) {
        calFocus_ = calFocus_ ? 0 : 1;
        refresh();
        return;
    }
    if (key != kKeyEnter && key != ' ') return;
    if (calPhase_ == 0) {
        if (calFocus_ == 0) startTiltCapture();
        else app_.setWizardStep(3);
    } else if (calPhase_ == 3) {
        if (calFocus_ == 0) app_.setWizardStep(3);
        else {
            calPhase_ = 0;
            calFocus_ = 0;
            refresh();
        }
    } else if (calPhase_ == 4) {
        if (calFocus_ == 0) {
            calPhase_ = 0;
            calFocus_ = 0;
            refresh();
        } else {
            app_.setWizardStep(3);
        }
    }
}

// ---------------------------------------------------------------- Lights

void WizardScreen::buildLights() {
    lv_obj_t* v = view_;
    const bool ready = app_.haveConfig() && app_.snap().state == DeviceState::Ready;
    const bool hasLeds = ready && app_.cfg().hasLeds();
    ui::drawTitleBar(v, "Wizard 4/6 - Lights", hasLeds ? "LED" : "SKIP", true, hasLeds ? "violet" : "");
    if (!hasLeds) {
        ui::box(v, 8, 24, 304, 78, ui::surface(), 7, true, ui::border());
        ui::label(v, "No LEDs fitted", 18, 31, 284, ui::f14(), ui::text());
        lv_obj_t* d = ui::label(v, "No addressable LED strip is configured (rgb_enabled is off or no data pin). You can continue now and add LEDs later in Settings > Lights.",
                                 18, 51, 284, ui::f10(), ui::muted());
        ui::wrapLabel(d);
        ui::button(v, 8, 114, 146, 24, "CONTINUE >", lightFocus_ == 0);
        ui::button(v, 166, 114, 146, 24, "LIGHTS SETTINGS", lightFocus_ == 1);
        ui::drawHintBar(v, {{"Z/C", "Select"}, {"ENTER", "Open"}, {"ESC", "Back"}});
        return;
    }
    // tabs
    ui::box(v, 8, 23, 148, 18, lightsTab_ == 0 ? ui::surface2() : ui::surface(), 4, true,
            lightsTab_ == 0 ? ui::accent() : ui::border());
    ui::label(v, "Colors", 8, 27, 148, ui::f10(), lightsTab_ == 0 ? ui::text() : ui::muted(), LV_TEXT_ALIGN_CENTER);
    ui::box(v, 164, 23, 148, 18, lightsTab_ == 1 ? ui::surface2() : ui::surface(), 4, true,
            lightsTab_ == 1 ? ui::accent() : ui::border());
    ui::label(v, "Effects", 164, 27, 148, ui::f10(), lightsTab_ == 1 ? ui::text() : ui::muted(), LV_TEXT_ALIGN_CENTER);

    if (lightsTab_ == 0) {
        const auto& cfg = app_.cfg();
        ui::label(v, "Fret color - Z/C slot, F/X preset", 8, 43, 304, ui::f10(), ui::muted());
        for (int i = 0; i < kNumFrets; i++) {
            const int x = 8 + i * 60;
            lv_obj_t* box = ui::box(v, x, 55, 58, 28, lightSlot_ == i ? ui::surface2() : ui::surface(), 4, true,
                                    lightSlot_ == i ? ui::accent() : ui::border());
            if (lightSlot_ == i) lv_obj_set_style_border_width(box, 2, 0);
            ui::label(box, kFretLetters[i], 0, 2, 58, ui::f10(), lightSlot_ == i ? ui::text() : ui::muted(),
                      LV_TEXT_ALIGN_CENTER);
            lv_color_t col = lv_color_make(cfg.fretColorComp(i, 0), cfg.fretColorComp(i, 1), cfg.fretColorComp(i, 2));
            lv_obj_t* sw = ui::box(box, 5, 13, 48, 12, col, 3, true, ui::border());
            (void)sw;
        }
        ui::label(v, "Preset colors", 8, 87, 304, ui::f10(), ui::muted());
        const int sel = paletteIndexOf(cfg, lightSlot_);
        for (int i = 0; i < 10; i++) {
            const int col = i % 5, row = i / 5;
            const int x = 8 + col * 60, y = 99 + row * 16;
            const bool focused = i == sel;
            lv_obj_t* sw = ui::box(v, x, y, 58, 14,
                                   lv_color_make(kPalette[i].r, kPalette[i].g, kPalette[i].b), 3, true,
                                   focused ? ui::accent() : ui::border());
            if (focused) lv_obj_set_style_border_width(sw, 2, 0);
        }
        std::string info = std::string(kFretLetters[lightSlot_]) + "  " + hexColor(cfg, lightSlot_);
        if (sel >= 0) info = std::string(kFretLetters[lightSlot_]) + "  " + kPalette[sel].name + "  " + hexColor(cfg, lightSlot_);
        ui::label(v, info, 8, 131, 304, ui::f10(), ui::accent());
        ui::drawHintBar(v, {{"TAB", "Tab"}, {"Z/C", "Slot"}, {"F/X", "Color"}, {"ESC", "Back"}});
        return;
    }

    // Effects tab
    const auto& cfg = app_.cfg();
    std::vector<ui::MenuRow> rows;
    rows.push_back({"Brightness", std::to_string(cfg.rgbBrightness()) + " /255", "", false, false, false});
    rows.push_back({"Fret idle", idleName(cfg.zoneIdle(0)), "", false, false, false});
    rows.push_back({"Fret press", pressName(cfg.zonePress(0)), "", false, false, false});
    rows.push_back({"Strum idle", idleName(cfg.zoneIdle(1)), "", false, false, false});
    rows.push_back({"Strum press", pressName(cfg.zonePress(1)), "", false, false, false});
    delete fxList_;
    fxList_ = new ui::MenuList(v, 8, 44, 304, 92);
    fxList_->setRows(rows);
    fxList_->setFocus(fxIndex_);
    ui::drawHintBar(v, {{"TAB", "Tab"}, {"F/X", "Item"}, {"Z/C", "Adjust"}, {"ESC", "Back"}});
}

void WizardScreen::keyLights(uint32_t key) {
    const bool ready = app_.haveConfig() && app_.snap().state == DeviceState::Ready;
    const bool hasLeds = ready && app_.cfg().hasLeds();
    if (!hasLeds) {
        if (key == kKeyEsc) app_.back();
        else if (key == kKeyLeft || key == kKeyRight) {
            lightFocus_ = lightFocus_ ? 0 : 1;
            refresh();
        } else if (key == kKeyEnter || key == ' ') {
            if (lightFocus_ == 0) app_.setWizardStep(4);
            else app_.go(Route{ScreenId::SettingsDetail, kGroupLights}, true);
        }
        return;
    }
    if (key == kKeyTab) {
        lightsTab_ = lightsTab_ ? 0 : 1;
        refresh();
        return;
    }
    if (key == kKeyEsc) {
        app_.back();
        return;
    }
    if (!ready) return;
    auto& cfg = app_.cfg();
    if (lightsTab_ == 0) {
        if (key == kKeyLeft) { lightSlot_ = (lightSlot_ + kNumFrets - 1) % kNumFrets; refresh(); }
        else if (key == kKeyRight) { lightSlot_ = (lightSlot_ + 1) % kNumFrets; refresh(); }
        else if (key == kKeyUp || key == kKeyDown) {
            int idx = paletteIndexOf(cfg, lightSlot_);
            if (idx < 0) idx = 0;
            idx = (idx + (key == kKeyDown ? 1 : 9)) % 10;
            cfg.setFretColorAll(lightSlot_, kPalette[idx].r, kPalette[idx].g, kPalette[idx].b);
            cfg.seal();
            app_.applyConfig(true, false);
            refresh();
        }
        return;
    }
    // Effects list
    if (!fxList_) return;
    if (key == kKeyUp) { fxList_->move(-1); fxIndex_ = fxList_->focus(); }
    else if (key == kKeyDown) { fxList_->move(1); fxIndex_ = fxList_->focus(); }
    else if (key == kKeyLeft || key == kKeyRight) {
        const int dir = key == kKeyRight ? 1 : -1;
        if (fxIndex_ == 0) {
            int v = static_cast<int>(cfg.rgbBrightness()) + dir * 16;
            v = std::max(0, std::min(255, v));
            cfg.setRgbBrightness(static_cast<uint8_t>(v));
        } else if (fxIndex_ == 1) {
            cfg.setZoneIdle(0, static_cast<uint8_t>((cfg.zoneIdle(0) + 11 + dir) % 11));
        } else if (fxIndex_ == 2) {
            cfg.setZonePress(0, static_cast<uint8_t>((cfg.zonePress(0) + 10 + dir) % 10));
        } else if (fxIndex_ == 3) {
            cfg.setZoneIdle(1, static_cast<uint8_t>((cfg.zoneIdle(1) + 11 + dir) % 11));
        } else if (fxIndex_ == 4) {
            cfg.setZonePress(1, static_cast<uint8_t>((cfg.zonePress(1) + 10 + dir) % 10));
        }
        cfg.seal();
        app_.applyConfig(true, false);
        refresh();
    }
}

// ---------------------------------------------------------------- Modes

void WizardScreen::buildModes() {
    lv_obj_t* v = view_;
    const auto& s = app_.snap();
    const bool ready = app_.haveConfig() && s.state == DeviceState::Ready;
    ui::drawTitleBar(v, "Wizard 5/6 - Modes", "USB", true, "violet");
    std::string top = "Default mode";
    if (ready) top += std::string(" - running ") + modeName(s.info.valid ? s.info.mode : app_.cfg().usbMode());
    ui::label(v, top, 8, 23, 304, ui::f10(), ui::muted());
    const uint8_t cur = ready ? app_.cfg().usbMode() : static_cast<uint8_t>(kModeXInput);
    if (modeSelected_ < 0 || modeSelected_ >= kNumModes) modeSelected_ = cur < kNumModes ? cur : 0;
    std::vector<ui::MenuRow> rows;
    for (int m = 0; m < kNumModes; m++) {
        std::string value;
        if (ready && s.info.valid && s.info.mode == m) value = "Running";
        else if (m == cur) value = "Saved";
        rows.push_back({modeName(static_cast<uint8_t>(m)), value, "", true, false, !ready});
    }
    delete modeList_;
    modeList_ = new ui::MenuList(v, 8, 37, 304, 92);
    modeList_->setRows(rows);
    modeList_->setFocus(modeSelected_);
    modeList_->onRowChanged = [this] {
        modeSelected_ = modeList_->focus();
        if (modeDesc_) ui::setText(modeDesc_, modeDescription(static_cast<uint8_t>(modeSelected_)));
    };
    modeDesc_ = ui::label(v, modeDescription(static_cast<uint8_t>(modeSelected_)), 8, 131, 304, ui::f10(),
                          ui::accent());
    ui::drawHintBar(v, {{"F/X", "Choose"}, {"ENTER", "Save"}, {"ESC", "Back"}});
}

void WizardScreen::keyModes(uint32_t key) {
    if (key == kKeyEsc) {
        app_.back();
        return;
    }
    const bool ready = app_.haveConfig() && app_.snap().state == DeviceState::Ready;
    if (!modeList_ || !ready) return;
    if (key == kKeyUp) {
        modeList_->move(-1);
        modeSelected_ = modeList_->focus();
        if (modeDesc_) ui::setText(modeDesc_, modeDescription(static_cast<uint8_t>(modeSelected_)));
    } else if (key == kKeyDown) {
        modeList_->move(1);
        modeSelected_ = modeList_->focus();
        if (modeDesc_) ui::setText(modeDesc_, modeDescription(static_cast<uint8_t>(modeSelected_)));
    } else if (key == kKeyEnter || key == ' ') {
        auto& cfg = app_.cfg();
        cfg.setUsbMode(static_cast<uint8_t>(modeSelected_));
        cfg.seal();
        app_.applyConfig(true, false);
        app_.setWizardStep(5);
    }
}

// ---------------------------------------------------------------- Finish

void WizardScreen::buildFinish() {
    lv_obj_t* v = view_;
    const auto& s = app_.snap();
    const bool ready = app_.haveConfig() && s.state == DeviceState::Ready;
    ui::drawTitleBar(v, "Wizard 6/6 - Finish", ready ? "READY" : "SETUP", true, ready ? "ok" : "");
    ui::box(v, 8, 24, 304, 76, ui::surface(), 7, true, ui::border());
    std::string name = "No controller configured";
    std::string line2 = "Connect the Pico 2 and finish setup";
    std::string line3 = "Inputs 0/9 - Tilt not set";
    std::string line4 = "No LEDs fitted";
    bool modeNeedsReboot = false;
    if (ready) {
        const auto& cfg = app_.cfg();
        const auto& ext = app_.ext();
        name = ext.devName().empty() ? "Polybar Guitar" : ext.devName();
        line2 = "YAGCC " + app_.firmwareVersionString() + " - " + app_.boardString() + " - " +
                modeName(cfg.usbMode());
        int mapped = 0;
        for (int f = 0; f < kNumFunctions; f++) if (cfg.pin(f) != kPinNone) mapped++;
        const auto ts = cfg.tiltSensor(0);
        std::string tilt = "Tilt not set";
        if (ts.src >= kSrcAccelX && ts.src <= kSrcAccelZ) {
            tilt = std::string("Tilt ADXL345 axis ") + "XYZ"[ts.src - kSrcAccelX];
        } else if (ts.src <= 2) {
            tilt = "Tilt ADC" + std::to_string(ts.src);
        }
        line3 = "Inputs " + std::to_string(mapped) + "/9 - " + tilt;
        if (cfg.hasLeds()) {
            line4 = "LEDs: " + pinText(cfg.rgbPin()) + " - " + std::to_string(cfg.rgbBrightness()) + " /255";
        } else {
            line4 = "LEDs: none fitted";
        }
        modeNeedsReboot = s.info.valid && cfg.usbMode() != s.info.mode;
        if (modeNeedsReboot) line4 += " - Reboot to apply";
    }
    ui::label(v, name, 18, 31, 284, ui::f14(), ui::text());
    ui::label(v, line2, 18, 49, 284, ui::f10(), ui::muted());
    ui::label(v, line3, 18, 64, 284, ui::f10(), ui::accent());
    ui::label(v, line4, 18, 79, 284, ui::f10(), modeNeedsReboot ? ui::warning() : ui::muted());
    ui::button(v, 8, 106, 96, 26, "LIVE TEST", finishFocus_ == 0);
    ui::button(v, 110, 106, 96, 26, "REBOOT", finishFocus_ == 1, !ready, ui::warning());
    ui::button(v, 212, 106, 100, 26, "HOME", finishFocus_ == 2);
    ui::label(v, "Settings are saved on the guitar", 8, 135, 304, ui::f10(), ui::muted(), LV_TEXT_ALIGN_CENTER);
    ui::drawHintBar(v, {{"Z/C", "Select"}, {"ENTER", "Open"}, {"ESC", "Back"}});
}

void WizardScreen::keyFinish(uint32_t key) {
    if (key == kKeyEsc) {
        app_.back();
        return;
    }
    if (key == kKeyLeft) {
        finishFocus_ = (finishFocus_ + 2) % 3;
        refresh();
    } else if (key == kKeyRight) {
        finishFocus_ = (finishFocus_ + 1) % 3;
        refresh();
    } else if (key == kKeyEnter || key == ' ') {
        if (finishFocus_ == 0) {
            app_.go(Route{ScreenId::LiveTest, 0}, true);
        } else if (finishFocus_ == 1) {
            if (!app_.haveConfig() || app_.snap().state != DeviceState::Ready) {
                app_.toast("No controller to restart", true);
                return;
            }
            const bool hidden = modeHidesConfig(app_.cfg().usbMode());
            app_.showDialog("Restart controller?",
                            hidden ? "This mode hides USB setup. To return: unplug, hold Plus, plug USB in."
                                   : "Reconnect to apply the USB mode. Saved settings are kept.",
                            "Restart", [&app = app_] {
                                app.device().requestReboot(false);
                                app.go(Route{ScreenId::Home, 0}, false);
                                app.toast("Restarting guitar...");
                            });
        } else {
            app_.go(Route{ScreenId::Home, 0}, false);
        }
    }
}

} // namespace ff
