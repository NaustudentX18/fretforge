#include "screen_live.h"

#include <algorithm>
#include <cstdio>

namespace ff {
namespace {
const char* kLiveFuncNames[kNumFunctions] = {"Green", "Red", "Yellow", "Blue", "Orange",
                                             "Strum Up", "Strum Down", "Star", "Plus"};
}

void LiveTestScreen::build() {
    lv_obj_t* v = view_;
    const auto& s = app_.snap();
    lastState_ = s.state;
    const bool ready = app_.haveConfig() && s.state == DeviceState::Ready;
    std::string badge = "OFFLINE";
    std::string bcol;
    if (s.state == DeviceState::Ready) { badge = "LIVE"; bcol = "ok"; }
    else if (s.state == DeviceState::BootromDetected) { badge = "BOOTSEL"; bcol = "warn"; }
    else if (s.state == DeviceState::Flashing || s.state == DeviceState::Rebooting) { badge = "BUSY"; bcol = "warn"; }
    else if (s.state == DeviceState::UnsupportedOfficial || s.state == DeviceState::Error) { badge = "ERROR"; bcol = "danger"; }
    ui::drawTitleBar(v, "Live test", badge, true, bcol);

    if (!ready) {
        ui::box(v, 8, 26, 304, 68, ui::surface(), 7, true, ui::border());
        std::string title = "No controller connected";
        std::string sub = "Plug the Pico 2 or guitar into the CPZ USB-A port (HOST mode).";
        if (s.state == DeviceState::BootromDetected) {
            title = "Pico 2 is in BOOTSEL";
            sub = "Flash YAGCC firmware from the wizard first, then run the live test.";
        } else if (s.state == DeviceState::Flashing || s.state == DeviceState::Rebooting) {
            title = "Controller is busy";
            sub = "Wait for the Pico 2 to restart and appear as a YAGCC controller.";
        } else if (s.state == DeviceState::UnsupportedOfficial) {
            title = "Official 3DPCS firmware";
            sub = "RP2040-only. FretForge needs YAGCC on Pico 2 (RP2350).";
        }
        ui::label(v, title, 18, 35, 284, ui::f14(), ui::text());
        lv_obj_t* sl = ui::label(v, sub, 18, 57, 284, ui::f10(), ui::muted());
        ui::wrapLabel(sl);
        ui::button(v, 90, 102, 140, 24, "MOCK DEVICE", true);
        ui::drawHintBar(v, {{"ENTER", "Mock"}, {"ESC", "Back"}});
        return;
    }

    guitar_.build(v, 8, 24, 162, 114, app_.settings().colorBlindLabels);
    lv_obj_t* panel = ui::box(v, 176, 24, 136, 114, ui::surface(), 7, true, ui::border());

    ui::label(panel, "MODE", 8, 4, 120, ui::f10(), ui::muted());
    modeLbl_ = ui::label(panel, modeName(app_.cfg().usbMode()), 8, 14, 122, ui::f12(), ui::accent());

    ui::label(panel, "HELD", 8, 30, 120, ui::f10(), ui::muted());
    heldLbl_ = ui::label(panel, "-", 8, 40, 122, ui::f10(), ui::text());
    lv_label_set_long_mode(heldLbl_, LV_LABEL_LONG_WRAP);
    lv_obj_set_height(heldLbl_, 20);

    ui::label(panel, "TILT", 8, 63, 120, ui::f10(), ui::muted());
    tiltLbl_ = ui::label(panel, "-", 8, 73, 122, ui::f12(), ui::text());

    ui::label(panel, "ACCEL X / Y / Z", 8, 90, 122, ui::f10(), ui::muted());
    accelLbl_ = ui::label(panel, "-", 8, 100, 122, ui::f10(), ui::muted());

    ui::drawHintBar(v, {{"ESC", "Back"}, {"H", "Help"}});
    tick();
}

void LiveTestScreen::tick() {
    if (!view_) return;
    const auto& s = app_.snap();
    if (s.state != lastState_) {
        if (view_) lv_obj_clean(view_);
        build();
        return;
    }
    if (!app_.haveConfig() || s.state != DeviceState::Ready || !modeLbl_) return;
    const auto& cfg = app_.cfg();
    const auto& st = s.status;
    guitar_.update(cfg, st.valid ? &st : nullptr);
    ui::setText(modeLbl_, modeName(cfg.usbMode()));

    std::string held;
    if (st.valid) {
        for (int f = 0; f < kNumFunctions; f++) {
            const uint8_t pin = cfg.pin(f);
            if (pin < kNumDigitalPins && pinPressed(st, pin)) {
                if (!held.empty()) held += ", ";
                held += kLiveFuncNames[f];
            }
        }
    }
    ui::setText(heldLbl_, held.empty() ? "-" : held);

    const auto ts = cfg.tiltSensor(0);
    if (ts.src == kPinNone) {
        ui::setText(tiltLbl_, "not fitted");
        lv_obj_set_style_text_color(tiltLbl_, ui::muted(), 0);
    } else {
        const int pct = tiltValuePercent(st, ts.src, ts.invert, ts.min, ts.max);
        if (pct < 0) {
            ui::setText(tiltLbl_, "no reading");
            lv_obj_set_style_text_color(tiltLbl_, ui::muted(), 0);
        } else {
            const bool active = pct >= ts.threshold;
            ui::setText(tiltLbl_, std::to_string(pct) + "% " + (active ? "STAR" : "level"));
            lv_obj_set_style_text_color(tiltLbl_, active ? ui::accent() : ui::text(), 0);
        }
    }

    if (st.valid && st.accelType != kAccelNone && st.accelRaw[0] != 0xFFFF) {
        char buf[48];
        std::snprintf(buf, sizeof(buf), "%u / %u / %u", st.accelRaw[0], st.accelRaw[1], st.accelRaw[2]);
        ui::setText(accelLbl_, buf);
    } else {
        ui::setText(accelLbl_, "none");
    }
}

void LiveTestScreen::onKey(uint32_t key) {
    if (key == kKeyEsc) {
        app_.back();
    } else if (key == kKeyEnter || key == ' ') {
        const bool ready = app_.haveConfig() && app_.snap().state == DeviceState::Ready;
        if (!ready && app_.snap().state != DeviceState::BootromDetected &&
            app_.snap().state != DeviceState::Flashing && app_.snap().state != DeviceState::Rebooting) {
            app_.device().enableMock();
            app_.toast("Switching to mock device...");
        }
    }
}

std::string LiveTestScreen::helpText() const {
    return "Live test shows every fret, strum, Star/Plus button, the tilt meter and live accelerometer readings. Press each control on the guitar and watch it light up here.";
}

} // namespace ff
