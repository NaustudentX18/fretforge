#include "screen_misc.h"

#include <algorithm>
#include <cstdio>

namespace ff {
namespace {

std::string diagStateName(DeviceState st) {
    switch (st) {
        case DeviceState::Disconnected: return "Disconnected";
        case DeviceState::BootromDetected: return "BootromDetected";
        case DeviceState::Flashing: return "Flashing";
        case DeviceState::Rebooting: return "Rebooting";
        case DeviceState::Ready: return "Ready";
        case DeviceState::UnsupportedOfficial: return "UnsupportedOfficial";
        case DeviceState::Error: return "Error";
        default: return "Unknown";
    }
}

std::string diagPin(uint8_t p) {
    if (p == kPinNone) return "-";
    return "GP" + std::to_string(p);
}

std::string diagTiltSrc(uint8_t src) {
    if (src == kPinNone) return "none";
    if (src >= kSrcAccelX && src <= kSrcAccelZ) return std::string("Accel ") + "XYZ"[src - kSrcAccelX];
    if (src < 3) return "ADC" + std::to_string(src);
    return "src" + std::to_string(src);
}

} // namespace

// ---------------------------------------------------------------- TextEdit

TextEditScreen::TextEditScreen(App& app, int field) : Screen(app), field_(field) {
    if (field_ == 0) buf_ = app.ext().devName();
}

void TextEditScreen::build() {
    lv_obj_t* v = view_;
    ui::drawTitleBar(v, "Device name", "", true, "violet");
    ui::label(v, "Device name", 10, 25, 300, ui::f10(), ui::muted());
    lv_obj_t* box = ui::box(v, 8, 40, 304, 32, ui::surface2(), 6, true, ui::accent());
    valueLbl_ = ui::label(box, "", 10, 8, 284, ui::f14(), ui::text());
    countLbl_ = ui::label(v, "", 8, 78, 304, ui::f10(), ui::muted(), LV_TEXT_ALIGN_RIGHT);
    ui::label(v, "Shown in Live test and as the USB device name.", 8, 94, 304, ui::f10(), ui::muted());
    ui::label(v, "Type on the CPZ keyboard - letters, digits, spaces.", 8, 110, 304, ui::f10(), ui::muted());
    ui::label(v, "Leave empty to use the default name.", 8, 126, 304, ui::f10(), ui::muted());
    updateText();
    ui::drawHintBar(v, {{"ENTER", "Save"}, {"BKSP", "Delete"}, {"ESC", "Cancel"}});
}

void TextEditScreen::updateText() {
    if (valueLbl_) {
        std::string shown = buf_.empty() ? "_" : (buf_ + "_");
        if (buf_.empty()) lv_obj_set_style_text_color(valueLbl_, ui::muted(), 0);
        else lv_obj_set_style_text_color(valueLbl_, ui::text(), 0);
        ui::setText(valueLbl_, shown);
    }
    if (countLbl_) ui::setText(countLbl_, std::to_string(buf_.size()) + "/25");
}

void TextEditScreen::onKey(uint32_t key) {
    if (key == kKeyEsc) {
        app_.back();
        return;
    }
    if (key == kKeyEnter) {
        if (field_ == 0) {
            app_.ext().setDevName(buf_);
            app_.ext().seal();
            if (app_.haveConfig()) app_.applyConfig(true, true);
            else app_.toast("Device name saved");
        }
        app_.back();
        return;
    }
    if (key == kKeyBackspace) {
        if (!buf_.empty()) buf_.pop_back();
        updateText();
        return;
    }
    if (key == kKeyDelete) {
        buf_.clear();
        updateText();
        return;
    }
    if (key >= 32 && key < 127 && buf_.size() < 25) {
        buf_.push_back(static_cast<char>(key));
        updateText();
    }
}

std::string TextEditScreen::helpText() const {
    return "Edit the device name with the physical keyboard. ENTER saves, Backspace deletes, Delete clears the whole name, ESC cancels.";
}

// ---------------------------------------------------------------- Backups

void BackupsScreen::build() {
    lv_obj_t* v = view_;
    backups_ = listBackups();
    ui::drawTitleBar(v, "Backups", std::to_string(backups_.size()), true, "violet");
    std::vector<ui::MenuRow> rows;
    rows.push_back({"Save backup now", "", "", true, false, false});
    for (const auto& b : backups_) {
        rows.push_back({b.name, "RESTORE", "", false, false, false});
    }
    if (focus_ >= static_cast<int>(rows.size())) focus_ = 0;
    delete list_;
    list_ = new ui::MenuList(v, 8, 23, 304, 100);
    list_->setRows(rows);
    list_->setFocus(focus_);
    list_->onRowChanged = [this] {
        focus_ = list_->focus();
        if (descLbl_) {
            if (focus_ == 0) ui::setText(descLbl_, "Snapshot config + extension page to local storage.");
            else if (focus_ - 1 < static_cast<int>(backups_.size())) {
                const auto& b = backups_[focus_ - 1];
                ui::setText(descLbl_, (b.created.empty() ? b.name : b.created) + " - fw " + b.firmware + " - " + b.board);
            }
        }
    };
    descLbl_ = ui::label(v, "", 8, 125, 304, ui::f10(), ui::muted());
    ui::wrapLabel(descLbl_, 1);
    lv_obj_set_height(descLbl_, 21);
    if (descLbl_) {
        if (focus_ == 0 || backups_.empty())
            ui::setText(descLbl_, backups_.empty() ? "No backups yet - ENTER saves the first one." : "Snapshot config + extension page to local storage.");
        else {
            const auto& b = backups_[focus_ - 1];
            ui::setText(descLbl_, (b.created.empty() ? b.name : b.created) + " - fw " + b.firmware);
        }
    }
    ui::drawHintBar(v, {{"F/X", "Move"}, {"ENTER", "Open"}, {"ESC", "Back"}});
}

void BackupsScreen::refresh() {
    delete list_;
    list_ = nullptr;
    if (view_) lv_obj_clean(view_);
    build();
}

void BackupsScreen::saveNow() {
    if (!app_.haveConfig() || app_.snap().state != DeviceState::Ready) {
        app_.toast("Connect a ready controller first", true);
        return;
    }
    MainConfig m = app_.cfg();
    ExtConfig e = app_.ext();
    m.seal();
    e.seal();
    BackupInfo info;
    std::string err;
    if (writeBackup(m.raw.data(), kCfgSize, e.raw.data(), kExtSize, app_.firmwareVersionString(),
                    app_.boardString(), &info, &err)) {
        app_.toast("Backup saved: " + info.name);
        focus_ = 0;
        refresh();
    } else {
        app_.toast("Backup failed: " + err, true);
    }
}

void BackupsScreen::onKey(uint32_t key) {
    if (key == kKeyEsc) {
        app_.back();
        return;
    }
    if (!list_) return;
    if (key == kKeyUp) { list_->move(-1); focus_ = list_->focus(); }
    else if (key == kKeyDown) { list_->move(1); focus_ = list_->focus(); }
    else if (key == kKeyEnter || key == ' ') {
        if (focus_ == 0) {
            saveNow();
        } else if (focus_ - 1 < static_cast<int>(backups_.size())) {
            const BackupInfo b = backups_[focus_ - 1];
            app_.showDialog("Restore backup?", "Replace the guitar config with " + b.name + "?", "Restore",
                            [&app = app_, path = b.path] {
                                std::vector<uint8_t> mb, eb;
                                std::string err;
                                if (!readBackup(path, mb, eb, &err)) {
                                    app.toast("Restore failed: " + err, true);
                                    return;
                                }
                                MainConfig mc;
                                ExtConfig ec;
                                if (!mc.parse(mb.data(), mb.size(), &err) || !ec.parse(eb.data(), eb.size(), &err)) {
                                    app.toast("Restore failed: " + err, true);
                                    return;
                                }
                                app.cfg() = mc;
                                app.ext() = ec;
                                app.applyConfig(true, true);
                                app.back();
                                app.toast("Backup restored");
                            });
        }
    }
}

std::string BackupsScreen::helpText() const {
    return "Backups store the guitar config and extension page as JSON in the app data folder. Save one before big changes, and restore any earlier snapshot here.";
}

// ---------------------------------------------------------------- Guide

void GuideScreen::build() {
    lv_obj_t* v = view_;
    const std::string badge = std::to_string(page_ + 1) + "/4";
    ui::drawTitleBar(v, "Guide", badge, true, "violet");
    ui::box(v, 8, 24, 304, 120, ui::surface(), 7, true, ui::border());
    if (page_ == 0) {
        ui::label(v, "Suggested wiring - map yours", 16, 30, 288, ui::f12(), ui::accent());
        const char* letters[5] = {"G", "R", "Y", "B", "O"};
        for (int i = 0; i < 5; i++) {
            lv_obj_t* b = ui::box(v, 12 + i * 60, 47, 56, 26, ui::dimColor(ui::fretColor(i), 35), 4, true,
                                  ui::fretColor(i));
            ui::label(b, letters[i], 4, 2, 48, ui::f12(), ui::text(), LV_TEXT_ALIGN_CENTER);
            ui::label(b, "GP" + std::to_string(6 + i), 4, 15, 48, ui::f10(), ui::muted(), LV_TEXT_ALIGN_CENTER);
        }
        lv_obj_t* c1 = ui::box(v, 12, 78, 144, 20, ui::surface2(), 4, true, ui::violet());
        ui::label(c1, "Strum Up  GP11", 0, 5, 144, ui::f10(), ui::text(), LV_TEXT_ALIGN_CENTER);
        lv_obj_t* c2 = ui::box(v, 164, 78, 144, 20, ui::surface2(), 4, true, ui::violet());
        ui::label(c2, "Strum Down  GP12", 0, 5, 144, ui::f10(), ui::text(), LV_TEXT_ALIGN_CENTER);
        lv_obj_t* c3 = ui::box(v, 12, 102, 144, 20, ui::surface2(), 4, true, ui::accent());
        ui::label(c3, "Star (Select)  GP13", 0, 5, 144, ui::f10(), ui::text(), LV_TEXT_ALIGN_CENTER);
        lv_obj_t* c4 = ui::box(v, 164, 102, 144, 20, ui::surface2(), 4, true, ui::accent());
        ui::label(c4, "Plus (Start)  GP14", 0, 5, 144, ui::f10(), ui::text(), LV_TEXT_ALIGN_CENTER);
        ui::label(v, "Any free GP2-GP22. ADXL: GP0 SDA GP1 SCL", 12, 128, 296, ui::f10(), ui::accent(),
                  LV_TEXT_ALIGN_CENTER);
    } else if (page_ == 1) {
        ui::label(v, "Flash the Pico 2", 16, 30, 288, ui::f12(), ui::accent());
        ui::label(v, "1  Flip CPZ USB switch to HOST (right USB-A)", 16, 48, 288, ui::f12(), ui::text());
        ui::label(v, "2  Hold BOOTSEL, plug Pico 2 into USB-A", 16, 65, 288, ui::f12(), ui::text());
        ui::label(v, "3  Release BOOTSEL - Pico shows as RP2", 16, 82, 288, ui::f12(), ui::text());
        ui::label(v, "4  Wizard -> FLASH FIRMWARE", 16, 99, 288, ui::f12(), ui::text());
        ui::label(v, "YAGCC 0.58 writes in seconds, then restarts.", 16, 118, 288, ui::f10(), ui::muted());
        ui::label(v, "No PC or browser needed.", 16, 131, 288, ui::f10(), ui::accent());
    } else if (page_ == 2) {
        ui::label(v, "Pick a USB mode", 16, 30, 288, ui::f12(), ui::accent());
        ui::label(v, "XInput - Clone Hero PC, YARG, Steam Deck", 16, 46, 288, ui::f10(), ui::text());
        ui::label(v, "HID Gamepad - Clone Hero, YARG, any host", 16, 59, 288, ui::f10(), ui::text());
        ui::label(v, "PS3 GH / RB - PS3 guitar dongles", 16, 72, 288, ui::f10(), ui::text());
        ui::label(v, "Switch - HORI guitar - Xbox 360 / One", 16, 85, 288, ui::f10(), ui::text());
        ui::label(v, "Keyboard - Fortnite Festival", 16, 98, 288, ui::f10(), ui::text());
        ui::label(v, "PS4 / PS5 - consoles", 16, 111, 288, ui::f10(), ui::text());
        ui::label(v, "Save in Wizard step 5, then reconnect.", 16, 128, 288, ui::f10(), ui::accent());
    } else {
        ui::label(v, "Troubleshooting", 16, 30, 288, ui::f12(), ui::accent());
        ui::label(v, "- Pico not listed? USB switch HOST, data cable", 16, 46, 288, ui::f10(), ui::text());
        ui::label(v, "- BOOTSEL: hold while plugging, then release", 16, 60, 288, ui::f10(), ui::text());
        ui::label(v, "- 3DPCS / RP2 found? Flash YAGCC pico2 UF2", 16, 74, 288, ui::f10(), ui::text());
        ui::label(v, "- Tilt missing? GP0 SDA, GP1 SCL, 3V3, GND", 16, 88, 288, ui::f10(), ui::text());
        ui::label(v, "- Setup missing? Hold Plus while plugging USB in", 16, 102, 288, ui::f10(), ui::text());
        ui::label(v, "Refs: Three Pieces Polybar docs (CC BY-NC-SA 4.0)", 16, 119, 288, ui::f10(),
                  ui::muted(), LV_TEXT_ALIGN_CENTER);
    }
    ui::drawHintBar(v, {{"Z/C", "Page"}, {"ESC", "Back"}, {"H", "Help"}});
}

void GuideScreen::onKey(uint32_t key) {
    if (key == kKeyEsc) app_.back();
    else if (key == kKeyLeft) { page_ = (page_ + 3) % 4; if (view_) { lv_obj_clean(view_); build(); } }
    else if (key == kKeyRight) { page_ = (page_ + 1) % 4; if (view_) { lv_obj_clean(view_); build(); } }
}

std::string GuideScreen::helpText() const {
    return "Guide pages cover the DIY wiring pinout, flashing the Pico 2 from the Cardputer Zero, USB mode choices, and troubleshooting.";
}

// ---------------------------------------------------------------- Advanced

void AdvancedScreen::build() {
    lv_obj_t* v = view_;
    ui::drawTitleBar(v, "Advanced", "", true, "violet");
    rows_.clear();
    auto& a = app_;
    {
        Row r;
        r.label = "Diagnostics";
        r.chevron = true;
        r.desc = "Live USB IDs, status bytes, accelerometer raw values and config summary.";
        r.action = [&a] { a.go(Route{ScreenId::Diagnostics, 0}, true); };
        rows_.push_back(r);
    }
    {
        Row r;
        r.label = "Reflash firmware";
        r.chevron = true;
        r.desc = "Flash the bundled YAGCC 0.58 image to a Pico 2 or Pico 2 W in BOOTSEL.";
        r.action = [&a] {
            if (a.snap().state == DeviceState::BootromDetected) {
                a.showDialog("Flash YAGCC 0.58?", "This replaces the firmware on your Pico 2. Keep USB-A connected.", "Flash",
                             [&a] { a.startFlash(); });
            } else {
                a.showDialog("Re-flash firmware",
                             "Put the Pico 2 in BOOTSEL first: hold BOOTSEL while plugging it into the CPZ USB-A port, then confirm.",
                             "Flash", [&a] {
                                 if (a.snap().state == DeviceState::BootromDetected) a.startFlash();
                                 else a.toast("Put Pico 2 in BOOTSEL first", true);
                             });
            }
        };
        rows_.push_back(r);
    }
    {
        Row r;
        r.label = "Reboot to BOOTSEL";
        r.chevron = true;
        r.disabled = !(app_.haveConfig() && app_.snap().state == DeviceState::Ready);
        r.desc = "Restart the controller into firmware update mode.";
        r.action = [&a] {
            if (!a.haveConfig() || a.snap().state != DeviceState::Ready) {
                a.toast("No controller connected", true);
                return;
            }
            a.showDialog("Reboot to BOOTSEL?", "The controller restarts into update mode. Flash from the wizard, or re-plug to exit.",
                         "Reboot", [&a] {
                             a.device().requestReboot(true);
                             a.go(Route{ScreenId::Home, 0}, false);
                             a.toast("Rebooting to BOOTSEL...");
                         });
        };
        rows_.push_back(r);
    }
    {
        Row r;
        r.label = "Restore defaults";
        r.chevron = true;
        r.desc = "Reset the guitar config to YAGCC defaults.";
        r.action = [&a] {
            if (!a.haveConfig()) {
                a.toast("No controller connected", true);
                return;
            }
            a.showDialog("Restore defaults?", "Resets all pins, tilt, lights and modes to YAGCC defaults. Backups are kept.",
                         "Restore", [&a] {
                             a.device().requestDefaults();
                             a.go(Route{ScreenId::Home, 0}, false);
                             a.toast("Restoring guitar defaults...");
                         });
        };
        rows_.push_back(r);
    }
    {
        Row r;
        r.label = "Reconnect / rescan";
        r.chevron = true;
        r.desc = "Force a fresh USB scan for bootrom or YAGCC controllers.";
        r.action = [&a] {
            a.device().requestDisconnectScan();
            a.toast("Scanning USB for controller...");
        };
        rows_.push_back(r);
    }
    {
        Row r;
        r.label = "Show advanced options";
        r.value = app_.settings().showAdvanced ? "ON" : "OFF";
        r.desc = "Reveal accelerometer filters and idle sleep in Settings > Feel.";
        r.action = [this, &a] {
            a.settingsMut().showAdvanced = !a.settings().showAdvanced;
            a.saveSettings();
            refresh();
        };
        rows_.push_back(r);
    }
    {
        Row r;
        r.label = "About FretForge";
        r.chevron = true;
        r.desc = "Version, licenses and credits.";
        r.action = [&a] { a.go(Route{ScreenId::About, 0}, true); };
        rows_.push_back(r);
    }
    std::vector<ui::MenuRow> mrows;
    for (const auto& r : rows_) mrows.push_back({r.label, r.value, "", r.chevron && r.value.empty(), false, r.disabled});
    if (focus_ >= static_cast<int>(mrows.size())) focus_ = 0;
    delete list_;
    list_ = new ui::MenuList(v, 8, 23, 304, 100);
    list_->setRows(mrows);
    list_->setFocus(focus_);
    list_->onRowChanged = [this] {
        focus_ = list_->focus();
        updateDesc();
    };
    descLbl_ = ui::label(v, "", 8, 125, 304, ui::f10(), ui::muted());
    ui::wrapLabel(descLbl_, 1);
    lv_obj_set_height(descLbl_, 21);
    updateDesc();
    ui::drawHintBar(v, {{"F/X", "Move"}, {"ENTER", "Open"}, {"ESC", "Back"}});
}

void AdvancedScreen::refresh() {
    delete list_;
    list_ = nullptr;
    if (view_) lv_obj_clean(view_);
    build();
}

void AdvancedScreen::updateDesc() {
    if (!descLbl_) return;
    if (focus_ >= 0 && focus_ < static_cast<int>(rows_.size())) ui::setText(descLbl_, rows_[focus_].desc);
    else ui::setText(descLbl_, "");
}

void AdvancedScreen::onKey(uint32_t key) {
    if (key == kKeyEsc) {
        app_.back();
        return;
    }
    if (!list_) return;
    if (key == kKeyUp) { list_->move(-1); focus_ = list_->focus(); updateDesc(); }
    else if (key == kKeyDown) { list_->move(1); focus_ = list_->focus(); updateDesc(); }
    else if (key == kKeyEnter || key == ' ') {
        if (focus_ < 0 || focus_ >= static_cast<int>(rows_.size())) return;
        const Row r = rows_[focus_];
        if (r.disabled) {
            app_.toast("Not available right now", true);
            return;
        }
        if (r.action) r.action();
    }
}

std::string AdvancedScreen::helpText() const {
    return "Advanced holds diagnostics, re-flashing, rebooting to BOOTSEL, restoring defaults, USB rescan, the advanced-options toggle and About.";
}

// ---------------------------------------------------------------- Diagnostics

void DiagnosticsScreen::build() {
    lv_obj_t* v = view_;
    const std::string badge = std::to_string(page_ + 1) + "/3";
    ui::drawTitleBar(v, "Diagnostics", badge, true, "violet");
    ui::box(v, 8, 24, 304, 118, ui::surface(), 7, true, ui::border());
    body_ = ui::label(v, "", 16, 30, 288, ui::f10(), ui::text(), LV_TEXT_ALIGN_LEFT);
    ui::wrapLabel(body_, 2);
    lv_obj_set_height(body_, 104);
    updateBody();
    ui::drawHintBar(v, {{"Z/C", "Page"}, {"ESC", "Back"}, {"H", "Help"}});
}

void DiagnosticsScreen::updateBody() {
    if (!body_ || !view_) return;
    const auto& s = app_.snap();
    std::string out;
    char buf[160];
    if (page_ == 0) {
        std::snprintf(buf, sizeof(buf), "State: %s%s\n", diagStateName(s.state).c_str(), s.demo ? " (mock)" : "");
        out += buf;
        if (s.vid || s.pid) std::snprintf(buf, sizeof(buf), "USB: %04x:%04x", s.vid, s.pid);
        else std::snprintf(buf, sizeof(buf), "USB: n/a");
        out += buf;
        std::snprintf(buf, sizeof(buf), "  Board: %s\n", s.info.valid ? boardName(s.info.board) : "-");
        out += buf;
        std::snprintf(buf, sizeof(buf), "Firmware: YAGCC %u.%02u  Mode: %s\n", s.info.valid ? s.info.major : 0,
                      s.info.valid ? s.info.minor : 0, modeName(s.info.valid ? s.info.mode : 0));
        out += buf;
        std::snprintf(buf, sizeof(buf), "Pins: %u  ADC: %u  Funcs: %u  Auto host: %u\n",
                      s.info.valid ? s.info.digitalPins : 0, s.info.valid ? s.info.adcChannels : 0,
                      s.info.valid ? s.info.funcs : 0, s.info.valid ? s.info.autoHost : 0);
        out += buf;
        std::snprintf(buf, sizeof(buf), "Setup session: %s - XInput fallback: %s\n",
                      (s.info.valid && s.info.setupSession) ? "yes" : "no",
                      (s.info.valid && s.info.xinputFallback) ? "yes" : "no");
        out += buf;
        std::snprintf(buf, sizeof(buf), "Demo: %s - Config loaded: %s\n", s.demo ? "yes" : "no",
                      app_.haveConfig() ? "yes" : "no");
        out += buf;
        out += "Message: " + (s.message.empty() ? std::string("-") : s.message) + "\n";
        out += "Input: " + app_.inputPath();
    } else if (page_ == 1) {
        if (s.status.valid) {
            std::snprintf(buf, sizeof(buf), "Status: %zu bytes - serial %u\nMask: 0x%08X\n", s.status.length,
                          s.status_serial, s.status.mask);
            out += buf;
            out += "Save flags: ";
            if (s.status.savePending()) out += "pending ";
            else if (s.status.saveOk()) out += "ok ";
            else out += "unknown ";
            out += "\n";
            out += "Pressed: ";
            bool any = false;
            if (app_.haveConfig()) {
                const auto& cfg = app_.cfg();
                static const char* names[kNumFunctions] = {"Green", "Red", "Yellow", "Blue", "Orange",
                                                           "StrumUp", "StrumDown", "Star", "Plus"};
                for (int f = 0; f < kNumFunctions; f++) {
                    const uint8_t pin = cfg.pin(f);
                    if (pin < kNumDigitalPins && pinPressed(s.status, pin)) {
                        if (any) out += ", ";
                        out += names[f];
                        any = true;
                    }
                }
            }
            out += any ? "\n" : "none\n";
            if (s.status.accelType != kAccelNone && s.status.accelRaw[0] != 0xFFFF) {
                std::snprintf(buf, sizeof(buf), "Accel: %s X %u Y %u Z %u\n", accelTypeName(s.status.accelType),
                              s.status.accelRaw[0], s.status.accelRaw[1], s.status.accelRaw[2]);
                out += buf;
            } else {
                out += "Accel: none\n";
            }
            if (app_.haveConfig()) {
                const auto ts = app_.cfg().tiltSensor(0);
                if (ts.src != kPinNone) {
                    const int pct = tiltValuePercent(s.status, ts.src, ts.invert, ts.min, ts.max);
                    std::snprintf(buf, sizeof(buf), "Tilt: %s - %d%% - %s\n", diagTiltSrc(ts.src).c_str(), pct,
                                  pct >= static_cast<int>(ts.threshold) ? "ACTIVE" : "rest");
                    out += buf;
                } else {
                    out += "Tilt: not fitted\n";
                }
            }
            std::snprintf(buf, sizeof(buf), "Pad buttons: 0x%05X - saving: %s", s.status.padButtons,
                          s.saving ? "yes" : "no");
            out += buf;
        } else {
            out = "No live status yet.\nConnect the controller or use mock mode.";
        }
    } else {
        if (!app_.haveConfig()) {
            out = "No config loaded.";
        } else {
            const auto& cfg = app_.cfg();
            const auto& ext = app_.ext();
            std::snprintf(buf, sizeof(buf), "Main cfg: v%u - valid %s\nExt cfg: valid %s\n",
                          cfg.version(), cfg.valid() ? "yes" : "no", ext.valid() ? "yes" : "no");
            out += buf;
            out += "Pins:";
            for (int f = 0; f < kNumFunctions; f++) {
                out += " ";
                static const char* shortNames[kNumFunctions] = {"G", "R", "Y", "B", "O", "SU", "SD", "St", "Pl"};
                out += shortNames[f];
                out += diagPin(cfg.pin(f));
            }
            out += "\n";
            out += "Whammy: " + diagPin(cfg.hasWhammy() ? static_cast<uint8_t>(26 + cfg.whammyCh()) : kPinNone);
            out += " - Tilt switch: " + diagPin(cfg.tiltPin()) + "\n";
            const auto ts = cfg.tiltSensor(0);
            std::snprintf(buf, sizeof(buf), "Tilt: %s -> %s @ %u%% (%u..%u)\n", diagTiltSrc(ts.src).c_str(),
                          ts.target == 0 ? "Whammy" : "Star", ts.threshold, ts.min, ts.max);
            out += buf;
            if (cfg.hasLeds()) {
                std::snprintf(buf, sizeof(buf), "LEDs: %s %s - bri %u - %u/%u LEDs\n", diagPin(cfg.rgbPin()).c_str(),
                              cfg.ledType() == 0 ? "WS2812" : (cfg.ledType() == 1 ? "SK6812" : "APA102"),
                              cfg.rgbBrightness(), cfg.fretLeds(), cfg.strumLeds());
                out += buf;
            } else {
                out += "LEDs: not fitted\n";
            }
            out += "USB mode: " + std::string(modeName(cfg.usbMode())) + " - Name: " +
                   (ext.devName().empty() ? std::string("Polybar Guitar") : ext.devName());
        }
    }
    const char* cur = lv_label_get_text(body_);
    if (!cur || out != cur) ui::setText(body_, out);
}

void DiagnosticsScreen::tick() { updateBody(); }

void DiagnosticsScreen::onKey(uint32_t key) {
    if (key == kKeyEsc) app_.back();
    else if (key == kKeyLeft) { page_ = (page_ + 2) % 3; updateBody(); }
    else if (key == kKeyRight) { page_ = (page_ + 1) % 3; updateBody(); }
}

std::string DiagnosticsScreen::helpText() const {
    return "Diagnostics pages show device identity, live status and accelerometer readings, and a summary of the loaded config.";
}

// ---------------------------------------------------------------- About

void AboutScreen::build() {
    lv_obj_t* v = view_;
    ui::drawTitleBar(v, "About FretForge", "", true, "violet");
    ui::label(v, "FretForge", 10, 26, 300, ui::f16(), ui::accent());
    ui::label(v, "v0.2.0 - Polybar guitar workshop", 10, 44, 300, ui::f12(), ui::text());
    ui::label(v, "GPL-3.0 - open source for Cardputer Zero", 10, 61, 300, ui::f10(), ui::muted());
    ui::label(v, "Firmware: YAGCC 0.58 (c) Cr4zySh4rk - GPL-3.0", 10, 76, 300, ui::f10(), ui::muted());
    ui::label(v, "Hardware refs: Polybar System by Three Pieces", 10, 91, 300, ui::f10(), ui::muted());
    ui::label(v, "CC BY-NC-SA 4.0 - guide link only, not bundled", 10, 106, 300, ui::f10(), ui::muted());
    ui::label(v, "Not affiliated with M5Stack or Polybar System", 10, 121, 300, ui::f10(), ui::muted());
    ui::label(v, "Source: github.com/NaustudentX18/fretforge", 10, 136, 300, ui::f10(), ui::muted());
    ui::drawHintBar(v, {{"ESC", "Back"}, {"H", "Help"}});
}

void AboutScreen::onKey(uint32_t key) {
    if (key == kKeyEsc) app_.back();
}

std::string AboutScreen::helpText() const {
    return "FretForge is an independent GPL-3.0 companion for Polybar guitars on Cardputer Zero, using open YAGCC firmware. Guide hardware references come from Three Pieces Polybar documentation.";
}

} // namespace ff
