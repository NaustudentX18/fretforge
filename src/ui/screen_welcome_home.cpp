#include "screen_welcome_home.h"
#include "keys.h"
#include "picoboot.h"

#include <algorithm>
#include <cstdio>

namespace ff {

// ---------------------------------------------------------------- Welcome

void WelcomeScreen::build() {
    lv_obj_t* v = view_;
    ui::drawTitleBar(v, "FretForge", "Setup tour", false, "violet");
    if (page_ == 0) {
        ui::box(v, 10, 26, 300, 114, ui::surface(), 7, true, ui::border());
        // small original fret motif
        const char* letters[5] = {"G", "R", "Y", "B", "O"};
        for (int i = 0; i < 5; i++) {
            lv_obj_t* bar = ui::box(v, 122 + i * 16, 33, 12, 34, ui::dimColor(ui::fretColor(i), 38), 3, true,
                                    ui::fretColor(i));
            ui::label(bar, letters[i], 0, 9, 12, ui::f10(), ui::text(), LV_TEXT_ALIGN_CENTER);
        }
        ui::label(v, "Set up your Polybar guitar", 20, 76, 280, ui::f14(), ui::text(), LV_TEXT_ALIGN_CENTER);
        lv_obj_t* tag = ui::label(v, "From a blank Pico 2 to Clone Hero-ready,\nright from your Cardputer Zero.",
                                  20, 96, 280, ui::f10(), ui::muted(), LV_TEXT_ALIGN_CENTER);
        lv_obj_set_style_text_line_space(tag, 2, 0);
    } else if (page_ == 1) {
        ui::box(v, 10, 24, 300, 120, ui::surface(), 7, true, ui::border());
        ui::label(v, "Before you start", 20, 31, 280, ui::f14(), ui::text());
        ui::label(v, "1  Flip the CPZ USB switch to HOST", 20, 55, 280, ui::f12(), ui::accent());
        ui::label(v, "   The right-side USB-A port talks to your guitar.", 20, 71, 280, ui::f10(), ui::muted());
        ui::label(v, "2  Hold BOOTSEL and plug Pico 2 into USB-A", 20, 91, 280, ui::f12(), ui::accent());
        ui::label(v, "   Needed only for the first flash. ADXL345 on GP0/GP1.", 20, 107, 280, ui::f10(), ui::muted());
    } else {
        ui::box(v, 10, 24, 300, 120, ui::surface(), 7, true, ui::border());
        ui::label(v, "Your one-stop guitar workshop", 20, 30, 280, ui::f14(), ui::text());
        ui::label(v, "Flash YAGCC 0.58 firmware", 20, 52, 260, ui::f12(), ui::text());
        ui::label(v, "Map every fret, strum and Start/Select", 20, 68, 260, ui::f12(), ui::text());
        ui::label(v, "Calibrate the ADXL345 tilt sensor", 20, 84, 260, ui::f12(), ui::text());
        ui::label(v, "Pick a mode, save, and test live", 20, 100, 260, ui::f12(), ui::text());
        ui::label(v, "No PC or web browser required.", 20, 121, 280, ui::f10(), ui::accent());
    }
    ui::drawHintBar(v, {{"ENTER", page_ == 2 ? "Start" : "Next"}, {"Z/C", "Page"}, {"ESC", "Skip"}});
}

void WelcomeScreen::onKey(uint32_t key) {
    if (key == kKeyEnter || key == ' ') {
        if (page_ < 2) {
            page_++;
            if (view_) { lv_obj_clean(view_); build(); }
        } else {
            app_.settingsMut().firstRunDone = true;
            app_.saveSettings();
            app_.go(Route{ScreenId::Home, 0}, false);
        }
    } else if (key == kKeyLeft && page_ > 0) {
        page_--;
        if (view_) { lv_obj_clean(view_); build(); }
    } else if (key == kKeyRight && page_ < 2) {
        page_++;
        if (view_) { lv_obj_clean(view_); build(); }
    } else if (key == kKeyEsc) {
        app_.settingsMut().firstRunDone = true;
        app_.saveSettings();
        app_.go(Route{ScreenId::Home, 0}, false);
    }
}

std::string WelcomeScreen::helpText() const {
    return "Welcome to FretForge. This short tour covers what you need and what the app will do. You can replay it from Settings > App.";
}

// ---------------------------------------------------------------- Home

namespace {

int setupDoneSteps(const MainConfig& cfg, bool ready) {
    if (!ready) return 0;
    int done = 1; // flash
    bool allPins = true;
    for (int f = 0; f < kNumFunctions; f++) if (cfg.pin(f) == kPinNone) allPins = false;
    if (allPins) done++;
    if (cfg.tiltSensor(0).src != kPinNone) done++;
    if (!cfg.hasLeds()) done++; // no LEDs wired -> lights step done
    else if (cfg.rgbEnabled()) done++;
    done++; // mode step has a valid stored mode once configured
    return done;
}

std::string stateBadge(DeviceState st) {
    switch (st) {
        case DeviceState::Ready: return "READY";
        case DeviceState::BootromDetected: return "BOOTSEL";
        case DeviceState::Flashing: return "FLASHING";
        case DeviceState::Rebooting: return "REBOOT";
        case DeviceState::UnsupportedOfficial: return "3DPCS";
        case DeviceState::Error: return "ERROR";
        default: return "OFFLINE";
    }
}

std::string badgeColor(DeviceState st) {
    switch (st) {
        case DeviceState::Ready: return "ok";
        case DeviceState::BootromDetected:
        case DeviceState::Flashing:
        case DeviceState::Rebooting: return "warn";
        case DeviceState::UnsupportedOfficial:
        case DeviceState::Error: return "danger";
        default: return "";
    }
}

} // namespace

void HomeScreen::build() {
    lv_obj_t* v = view_;
    const DeviceSnapshot& s = app_.snap();
    ui::drawTitleBar(v, "FretForge", stateBadge(s.state), false, badgeColor(s.state));

    // Hero card
    lv_obj_t* hero = ui::box(v, 8, 24, 304, 54, ui::surface(), 7, true, ui::border());
    char title[96]{};
    char sub[128]{};
    char meta[96]{};
    int done = 0;
    if (s.state == DeviceState::Ready && app_.haveConfig()) {
        const auto& cfg = app_.cfg();
        const auto& ext = app_.ext();
        const std::string name = ext.devName().empty() ? "Polybar Guitar" : ext.devName();
        std::snprintf(title, sizeof(title), "%s", name.c_str());
        std::snprintf(sub, sizeof(sub), "YAGCC %s - %s - %s", app_.firmwareVersionString().c_str(),
                      app_.boardString().c_str(), modeName(cfg.usbMode()));
        done = setupDoneSteps(cfg, true);
        if (done >= 5) std::snprintf(meta, sizeof(meta), "Setup complete - ready to play");
        else std::snprintf(meta, sizeof(meta), "Setup %d/5", done);
    } else if (s.state == DeviceState::BootromDetected) {
        std::snprintf(title, sizeof(title), "Pico 2 in BOOTSEL");
        std::snprintf(sub, sizeof(sub), "Ready to flash YAGCC 0.58");
        std::snprintf(meta, sizeof(meta), "USB-A - CPZ in HOST mode");
    } else if (s.state == DeviceState::Flashing) {
        std::snprintf(title, sizeof(title), "Flashing firmware");
        std::snprintf(sub, sizeof(sub), "%s %d%%", flashStageName(s.flash.stage), s.flash.percent);
        std::snprintf(meta, sizeof(meta), "Keep the Pico 2 plugged in");
    } else if (s.state == DeviceState::Rebooting) {
        std::snprintf(title, sizeof(title), "Restarting guitar");
        std::snprintf(sub, sizeof(sub), "Waiting for YAGCC controller...");
        std::snprintf(meta, sizeof(meta), "Takes a few seconds");
    } else if (s.state == DeviceState::UnsupportedOfficial) {
        std::snprintf(title, sizeof(title), "Official 3DPCS firmware");
        std::snprintf(sub, sizeof(sub), "RP2040-only; FretForge uses open YAGCC");
        std::snprintf(meta, sizeof(meta), "USB 2e8a:1178 detected");
    } else {
        std::snprintf(title, sizeof(title), "Plug in your Pico 2 or guitar");
        std::snprintf(sub, sizeof(sub), "USB switch HOST - hold BOOTSEL to flash");
        std::snprintf(meta, sizeof(meta), "No controller connected");
    }
    heroTitle_ = ui::label(hero, title, 10, 6, 284, ui::f14(), ui::text());
    heroSub_ = ui::label(hero, sub, 10, 24, 284, ui::f10(), ui::muted());
    heroMeta_ = ui::label(hero, meta, 10, 38, 284, ui::f10(), ui::accent());
    // small progress bar at bottom of hero if ready
    if (s.state == DeviceState::Ready) {
        progressW_ = 90;
        lv_obj_t* track = ui::box(hero, 204, 39, 90, 5, ui::surface2(), 2, true, ui::border());
        progressFill_ = ui::box(track, 0, 0, progressW_ * std::max(0, std::min(5, done)) / 5, 5, ui::accent(), 2);
    }

    // Menu rows
    std::vector<ui::MenuRow> rows;
    rows.push_back({"Live test", "", "See every control", true, false, false});
    std::string setupSub = "Start setup";
    if (s.state == DeviceState::Ready) {
        const int step = app_.nextSetupStep();
        const char* names[5] = {"Flash", "Inputs", "Tilt", "Lights", "Modes"};
        setupSub = std::string("Continue at ") + names[std::max(0, std::min(4, step))];
    } else if (s.state == DeviceState::BootromDetected) {
        setupSub = "Step 1 - Flash firmware";
    }
    rows.push_back({s.state == DeviceState::Ready ? "Continue setup" : "Setup wizard", "", setupSub, true, false, false});
    rows.push_back({"Settings", "", "Guitar - Inputs - Feel - Modes", true, false, false});
    rows.push_back({"Guide", "", "Wiring - BOOTSEL - modes", true, false, false});
    rows.push_back({"Advanced", "", "Diagnostics - reflash - backup", true, false, false});

    delete list_;
    list_ = new ui::MenuList(v, 8, 82, 304, 66);
    list_->setRows(rows);
    list_->setFocus(focus_);

    ui::drawHintBar(v, {{"F/X", "Move"}, {"ENTER", "Open"}, {"HOLD ESC", "Exit"}});
    lastState_ = s.state;
    lastSerial_ = s.status_serial;
}

void HomeScreen::tick() {
    const auto& s = app_.snap();
    // Rebuild when state changes meaningfully (not every live status poll).
    if (s.state != lastState_) {
        if (view_) lv_obj_clean(view_);
        build();
        return;
    }
    if (s.state == DeviceState::Flashing || s.state == DeviceState::Rebooting) {
        lastSerial_ = s.status_serial;
        ui::setText(heroSub_, std::string(flashStageName(s.flash.stage)) + " " +
                                 std::to_string(s.flash.percent) + "%");
        return;
    }
    if (s.state == DeviceState::Ready && app_.haveConfig()) {
        const auto& cfg = app_.cfg();
        const auto& ext = app_.ext();
        const int done = setupDoneSteps(cfg, true);
        const std::string name = ext.devName().empty() ? "Polybar Guitar" : ext.devName();
        const std::string fp = name + "|" + std::to_string(done) + "|" + std::string(modeName(cfg.usbMode())) +
                               "|" + std::to_string((int)cfg.pin(0)) + "|" + std::to_string((int)cfg.pin(8)) +
                               "|" + std::to_string(cfg.tiltSensor(0).src);
        if (fp != lastFingerprint_) {
            lastFingerprint_ = fp;
            if (view_) lv_obj_clean(view_);
            build();
        }
    }
}

void HomeScreen::openRow(int idx) {
    switch (idx) {
        case 0:
            app_.go(Route{ScreenId::LiveTest, 0}, true);
            break;
        case 1:
            app_.openWizardFromHome();
            break;
        case 2:
            app_.go(Route{ScreenId::Settings, 0}, true);
            break;
        case 3:
            app_.go(Route{ScreenId::Guide, 0}, true);
            break;
        case 4:
            app_.go(Route{ScreenId::Advanced, 0}, true);
            break;
        default:
            break;
    }
}

void HomeScreen::onKey(uint32_t key) {
    if (!list_) return;
    if (key == kKeyUp) { list_->move(-1); focus_ = list_->focus(); }
    else if (key == kKeyDown) { list_->move(1); focus_ = list_->focus(); }
    else if (key == kKeyEnter || key == ' ') openRow(list_->focus());
    else if (key >= '4' && key <= '8') {
        const int idx = static_cast<int>(key - '4');
        if (idx < list_->count()) {
            list_->setFocus(idx);
            focus_ = idx;
            openRow(idx);
        }
    }
}

std::string HomeScreen::helpText() const {
    return "Home shows the connected controller and setup progress. Open Setup wizard to flash YAGCC and map inputs; Live test shows every control in real time; Settings holds device, input, feel, mode and app options.";
}

} // namespace ff
