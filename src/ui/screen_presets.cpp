#include "screen_presets.h"

#include "presets.h"

#include <algorithm>
#include <cstdio>

namespace ff {
namespace {

const char* kKindTitle[3] = {"Target presets", "Light presets", "Wiring presets"};

std::string lightLookLabel(const MainConfig& c) {
    const uint8_t idle = c.zoneIdle(0);
    switch (idle) {
        case 0: return "Off";
        case 1: return "Solid";
        case 2: return "Breathe";
        case 3: return "Heartbeat";
        case 4: return "Rainbow";
        case 7: return "Sparkle";
        case 8: return "Chase";
        case 9: return "Fire";
        default: return "Custom";
    }
}

std::string mappedPinsLabel(const MainConfig& c) {
    int n = 0;
    for (int f = 0; f < kNumFunctions; f++) {
        if (c.pin(f) != kPinNone) n++;
    }
    return std::to_string(n) + "/9 pins";
}

} // namespace

PresetsScreen::PresetsScreen(App& app, int kind) : Screen(app), kind_(std::max(0, std::min(2, kind))) {}

void PresetsScreen::collect() {
    rows_.clear();
    const bool ready = app_.haveConfig();
    if (kind_ == 0) {
        for (const auto& p : targetPresets()) {
            Row r;
            r.name = p.name;
            r.desc = p.desc;
            if (ready) r.value = app_.cfg().usbMode() == p.usbMode ? "current" : "";
            rows_.push_back(std::move(r));
        }
    } else if (kind_ == 1) {
        for (const auto& p : lightPresets()) {
            Row r;
            r.name = p.name;
            r.desc = p.desc;
            rows_.push_back(std::move(r));
        }
    } else {
        for (const auto& p : wiringPresets()) {
            Row r;
            r.name = p.name;
            r.desc = p.desc;
            rows_.push_back(std::move(r));
        }
    }
}

void PresetsScreen::build() {
    lv_obj_t* v = view_;
    collect();
    std::string badge;
    if (!app_.haveConfig()) badge = "OFFLINE";
    else if (kind_ == 0) badge = modeName(app_.cfg().usbMode());
    else if (kind_ == 1) badge = app_.cfg().hasLeds() ? lightLookLabel(app_.cfg()) : "NO LEDS";
    else badge = mappedPinsLabel(app_.cfg());
    ui::drawTitleBar(v, kKindTitle[kind_], badge, true, "violet");
    std::vector<ui::MenuRow> mr;
    for (const auto& r : rows_) mr.push_back({r.name, r.value, "", true, false, false});
    delete list_;
    list_ = new ui::MenuList(v, 8, 23, 304, 100);
    list_->setRows(mr);
    list_->setFocus(focus_);
    descLbl_ = ui::label(v, "", 8, 125, 304, ui::f10(), ui::muted());
    ui::wrapLabel(descLbl_, 1);
    lv_obj_set_height(descLbl_, 21);
    auto update = [this] {
        if (!descLbl_) return;
        const std::string txt = (!rows_.empty() && focus_ >= 0 && focus_ < static_cast<int>(rows_.size()))
                                    ? rows_[focus_].desc
                                    : std::string("");
        ui::setText(descLbl_, txt);
    };
    list_->onRowChanged = [this, update] {
        focus_ = list_->focus();
        update();
    };
    update();
    ui::drawHintBar(v, {{"F/X", "Move"}, {"ENTER", "Apply"}, {"ESC", "Back"}});
}

void PresetsScreen::apply(int idx) {
    if (idx < 0 || idx >= static_cast<int>(rows_.size())) return;
    if (!app_.haveConfig() || app_.snap().state != DeviceState::Ready) {
        app_.toast("Connect a controller first", true);
        return;
    }
    MainConfig& cfg = app_.cfg();
    ExtConfig& ext = app_.ext();
    if (kind_ == 0) {
        const auto& list = targetPresets();
        if (idx >= static_cast<int>(list.size())) return;
        applyTargetPreset(cfg, list[idx]);
        app_.applyConfig(true, true);
        app_.toast(std::string("Target set: ") + list[idx].name + " - reconnect USB");
    } else if (kind_ == 1) {
        const auto& list = lightPresets();
        if (idx >= static_cast<int>(list.size())) return;
        applyLightPreset(cfg, list[idx]);
        app_.applyConfig(true, true);
        app_.toast(std::string("Lights: ") + list[idx].name);
    } else {
        const auto& list = wiringPresets();
        if (idx >= static_cast<int>(list.size())) return;
        applyWiringPreset(cfg, ext, list[idx]);
        app_.applyConfig(true, true);
        app_.toast(std::string("Wiring: ") + list[idx].name);
    }
    if (view_) lv_obj_clean(view_);
    build();
}

void PresetsScreen::onKey(uint32_t key) {
    if (key == kKeyEsc) {
        app_.back();
        return;
    }
    if (!list_) return;
    if (key == kKeyUp) { list_->move(-1); focus_ = list_->focus(); return; }
    if (key == kKeyDown) { list_->move(1); focus_ = list_->focus(); return; }
    if (key == kKeyEnter || key == ' ') {
        const int f = focus_;
        if (kind_ == 2) {
            const auto& list = wiringPresets();
            if (f < 0 || f >= static_cast<int>(list.size())) return;
            const std::string name = list[f].name;
            app_.showDialog(std::string("Apply ") + name + "?",
                            "This overwrites every input pin, the ADXL345 pins and LED options with the preset values. Save a backup first if unsure.",
                            "Apply", [this, f] { apply(f); });
        } else {
            apply(f);
        }
    }
}

std::string PresetsScreen::helpText() const {
    switch (kind_) {
        case 0: return "Target presets set the USB mode and XInput flavour for a game or console in one step. Reconnect USB after applying.";
        case 1: return "Light presets set fret colours, Star Power colour and LED idle and press effects. They only show on a guitar with an LED strip.";
        default: return "Wiring presets fill the nine input pins and ADXL345 pins for a known build. The guided Inputs wizard always discovers your real pins.";
    }
}

} // namespace ff
