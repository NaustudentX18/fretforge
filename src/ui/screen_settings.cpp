#include "screen_settings.h"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace ff {
namespace {

const char* kSetFuncNames[kNumFunctions] = {"Green", "Red", "Yellow", "Blue", "Orange",
                                            "Strum Up", "Strum Down", "Star", "Plus"};
const char* kFeelDebounceNames[3] = {"Hold after release", "Press delay", "Both edges"};
const char* kLedTypeNames[3] = {"WS2812", "SK6812 RGBW", "APA102"};
const char* kLedOrderNames[6] = {"GRB", "RGB", "BRG", "RBG", "GBR", "BGR"};
const char* kStarAnimNames[7] = {"Pulse", "Solid", "Rainbow", "Strobe", "Chase", "Fire", "Sparkle"};
const char* kActsNames[10] = {"Star Power", "Whammy", "Green", "Red", "Yellow", "Blue", "Orange",
                              "Strum Up", "Strum Down", "Plus"};
const char* kTiltSrcNames[7] = {"None", "ADC0", "ADC1", "ADC2", "Accel X", "Accel Y", "Accel Z"};
const uint8_t kTiltSrcVals[7] = {kPinNone, 0, 1, 2, kSrcAccelX, kSrcAccelY, kSrcAccelZ};
const uint8_t kSwitchFuncVals[9] = {0, 1, 2, 3, 4, 5, 6, 7, 9};
const char* kSwitchFuncNames[9] = {"Star Power", "Green", "Red", "Yellow", "Blue", "Orange",
                                   "Strum Up", "Strum Down", "Plus"};

struct Preset { const char* name; uint8_t r, g, b; };
const Preset kSetPalette[10] = {
    {"Green", 0x22, 0xC5, 0x5E}, {"Red", 0xEF, 0x44, 0x44}, {"Yellow", 0xFA, 0xCC, 0x15},
    {"Blue", 0x3B, 0x82, 0xF6}, {"Orange", 0xFB, 0x92, 0x3C}, {"Purple", 0xA8, 0x55, 0xF7},
    {"Cyan", 0x22, 0xD3, 0xEE}, {"Pink", 0xF4, 0x72, 0xB6}, {"White", 0xFF, 0xFF, 0xFF},
    {"Lime", 0x84, 0xCC, 0x16},
};

int paletteIndexFor(uint8_t r, uint8_t g, uint8_t b) {
    for (int i = 0; i < 10; i++) {
        if (kSetPalette[i].r == r && kSetPalette[i].g == g && kSetPalette[i].b == b) return i;
    }
    return -1;
}

std::string trimValue(const std::string& s, size_t maxLen = 18) {
    if (s.size() <= maxLen) return s;
    if (maxLen <= 2) return s.substr(0, maxLen);
    return s.substr(0, maxLen - 2) + "..";
}

std::string pinLabel(uint8_t pin) {
    if (pin == kPinNone) return "None";
    return "GP" + std::to_string(pin);
}

std::string whammyLabel(uint8_t ch) {
    if (ch == kPinNone) return "None";
    return "ADC" + std::to_string(ch) + " GP" + std::to_string(26 + ch);
}

std::string debounceLabel(const MainConfig& cfg) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.1f ms", static_cast<double>(cfg.debounce100us()) / 10.0);
    return buf;
}

std::string tiltSourceLabel(uint8_t src) {
    for (int i = 0; i < 7; i++) if (kTiltSrcVals[i] == src) return kTiltSrcNames[i];
    return "None";
}

int actsAsIndex(const MainConfig& cfg) {
    const auto ts = cfg.tiltSensor(0);
    if (ts.target == 0) return 1; // whammy
    const uint8_t tf = cfg.tiltFunc(1);
    switch (tf) {
        case 0: case 8: return 0;
        case 1: return 2;
        case 2: return 3;
        case 3: return 4;
        case 4: return 5;
        case 5: return 6;
        case 6: return 7;
        case 7: return 8;
        case 9: return 9;
        default: return 0;
    }
}

void setActsAs(MainConfig& cfg, int idx) {
    auto ts = cfg.tiltSensor(0);
    if (idx == 1) {
        ts.target = 0; // whammy
    } else {
        ts.target = 1; // press
        static const uint8_t vals[10] = {0, 0, 1, 2, 3, 4, 5, 6, 7, 9};
        cfg.setTiltFunc(1, vals[std::max(0, std::min(9, idx))]);
    }
    cfg.setTiltSensor(0, ts);
}

int switchActsIndex(const MainConfig& cfg) {
    const uint8_t v = cfg.tiltFunc(0);
    for (int i = 0; i < 9; i++) if (kSwitchFuncVals[i] == v || (i == 0 && v == 8)) return i;
    return 0;
}

std::vector<uint8_t> pinOptions(const MainConfig& cfg, int excludeFunc, int kind, uint8_t current) {
    // kind: 0 digital input, 1 LED data, 2 LED clock, 3 tilt switch
    bool used[kNumDigitalPins] = {};
    if (cfg.accelSda() != kPinNone && cfg.accelSda() < kNumDigitalPins) used[cfg.accelSda()] = true;
    if (cfg.accelScl() != kPinNone && cfg.accelScl() < kNumDigitalPins) used[cfg.accelScl()] = true;
    for (int f = 0; f < kNumFunctions; f++) {
        if (f == excludeFunc) continue;
        const uint8_t p = cfg.pin(f);
        if (p < kNumDigitalPins) used[p] = true;
    }
    if (cfg.tiltPin() < kNumDigitalPins && (kind != 3 || cfg.tiltPin() != current)) used[cfg.tiltPin()] = true;
    if (cfg.rgbPin() < kNumDigitalPins && (kind != 1 || cfg.rgbPin() != current)) used[cfg.rgbPin()] = true;
    if (cfg.ledClkPin() < kNumDigitalPins && (kind != 2 || cfg.ledClkPin() != current)) used[cfg.ledClkPin()] = true;
    if (cfg.hostPin() < kNumDigitalPins) used[cfg.hostPin()] = true;
    std::vector<uint8_t> opts;
    opts.push_back(kPinNone);
    for (int p = 2; p < kNumDigitalPins; p++) {
        if (!used[p] || p == current) opts.push_back(static_cast<uint8_t>(p));
    }
    if (current != kPinNone && std::find(opts.begin(), opts.end(), current) == opts.end()) {
        opts.insert(opts.begin() + 1, current);
    }
    // GP0/GP1 are reserved for the ADXL345 I2C bus on this build.
    opts.erase(std::remove_if(opts.begin(), opts.end(), [](uint8_t p) { return p == 0 || p == 1; }), opts.end());
    return opts;
}

uint8_t cyclePin(const MainConfig& cfg, int excludeFunc, int kind, uint8_t current, int dir) {
    auto opts = pinOptions(cfg, excludeFunc, kind, current);
    auto it = std::find(opts.begin(), opts.end(), current);
    if (it == opts.end()) return opts.empty() ? kPinNone : opts[0];
    const int n = static_cast<int>(opts.size());
    int idx = static_cast<int>(it - opts.begin());
    idx = (idx + dir + n) % n;
    return opts[idx];
}

std::string modeValue(uint8_t mode) {
    if (mode == kPinNone || mode >= kNumModes) return "Default";
    return modeName(mode);
}

void applyCfg(App& app, bool toast = false) {
    app.cfg().seal();
    app.ext().seal();
    app.applyConfig(true, toast);
}

} // namespace

// ---------------------------------------------------------------- Settings home

void SettingsScreen::build() {
    lv_obj_t* v = view_;
    ui::drawTitleBar(v, "Settings", "", true);
    const bool ready = app_.haveConfig() && app_.snap().state == DeviceState::Ready;
    const auto& cfg = app_.cfg();
    const auto& ext = app_.ext();

    std::string subGuitar = "Device info - backups";
    std::string subInputs = "Map pins - whammy - tilt switch";
    std::string subFeel = "Debounce - tilt - accel";
    std::string subLights = "No LEDs fitted";
    std::string subModes = "USB mode - boot modes";
    std::string subApp = "Labels - guided tour - about";
    int mapped = 0;
    if (ready) {
        for (int f = 0; f < kNumFunctions; f++) if (cfg.pin(f) != kPinNone) mapped++;
        const std::string nm = ext.devName().empty() ? "Polybar Guitar" : ext.devName();
        subGuitar = nm + " - " + app_.boardString();
        subInputs = std::to_string(mapped) + "/9 mapped" + (cfg.hasWhammy() ? " - whammy" : " - no whammy");
        const auto ts = cfg.tiltSensor(0);
        subFeel = debounceLabel(cfg) + " - " + (ts.src == kPinNone ? "tilt off" : tiltSourceLabel(ts.src) + " " + std::to_string(ts.threshold) + "%");
        if (cfg.hasLeds()) {
            subLights = pinLabel(cfg.rgbPin()) + " - " + std::to_string(cfg.rgbBrightness()) + "/255";
        } else {
            subLights = "No LEDs fitted";
        }
        subModes = std::string(modeName(cfg.usbMode())) +
                   ((app_.snap().info.valid && app_.snap().info.mode != cfg.usbMode()) ? " - reboot" : " - default");
        subApp = std::string(app_.settings().colorBlindLabels ? "G R Y B O labels" : "Plain labels") +
                 (app_.settings().showAdvanced ? " - Advanced" : "");
    } else {
        subGuitar = "Connect a controller first";
    }

    struct GroupInfo { const char* name; std::string sub; lv_color_t tone; const char* glyph; };
    const GroupInfo groups[kGroupCount] = {
        {"Guitar", subGuitar, ui::accent(), "G"},
        {"Inputs", subInputs, ui::fretColor(1), "I"},
        {"Feel", subFeel, ui::violet(), "F"},
        {"Lights", subLights, ui::fretColor(2), "L"},
        {"Modes", subModes, ui::fretColor(3), "M"},
        {"App", subApp, ui::warning(), "A"},
    };
    for (int i = 0; i < kGroupCount; i++) {
        const int col = i % 2, row = i / 2;
        const int x = 8 + col * 156, y = 26 + row * 40;
        lv_obj_t* card = ui::box(v, x, y, 148, 34, focus_ == i ? ui::surface2() : ui::surface(), 6, true,
                                 focus_ == i ? ui::accent() : ui::border());
        if (focus_ == i) lv_obj_set_style_border_width(card, 2, 0);
        ui::box(card, 8, 8, 18, 18, ui::dimColor(groups[i].tone, 40), 5, true, groups[i].tone);
        ui::label(card, groups[i].glyph, 8, 11, 18, ui::f10(), ui::text(), LV_TEXT_ALIGN_CENTER);
        ui::label(card, groups[i].name, 31, 4, 110, ui::f12(), ui::text());
        ui::label(card, trimValue(groups[i].sub, 18), 31, 19, 112, ui::f10(), ui::muted());
    }
    ui::drawHintBar(v, {{"F/X", "Move"}, {"Z/C", "Move"}, {"ENTER", "Open"}, {"ESC", "Back"}});
}

void SettingsScreen::openGroup(int g) {
    app_.go(Route{ScreenId::SettingsDetail, g}, true);
}

void SettingsScreen::onKey(uint32_t key) {
    int row = focus_ / 2, col = focus_ % 2;
    if (key == kKeyUp) { row = (row + 2) % 3; }
    else if (key == kKeyDown) { row = (row + 1) % 3; }
    else if (key == kKeyLeft) { col = (col + 1) % 2; }
    else if (key == kKeyRight) { col = (col + 1) % 2; }
    else if (key == kKeyEnter || key == ' ') {
        openGroup(focus_);
        return;
    } else if (key == kKeyEsc) {
        app_.back();
        return;
    } else if (key >= '1' && key <= '6') {
        focus_ = static_cast<int>(key - '1');
        if (view_) { lv_obj_clean(view_); build(); }
        return;
    } else {
        return;
    }
    focus_ = row * 2 + col;
    if (view_) { lv_obj_clean(view_); build(); }
}

std::string SettingsScreen::helpText() const {
    return "Settings groups: Guitar (device info, name, backups), Inputs (pins, whammy), Feel (debounce, tilt, accel filters), Lights, Modes (USB and boot modes) and App.";
}

// ---------------------------------------------------------------- Settings detail

SettingsDetailScreen::SettingsDetailScreen(App& app, int group) : Screen(app), group_(group) {}

void SettingsDetailScreen::addItem(Item it) { items_.push_back(std::move(it)); }

void SettingsDetailScreen::refresh() {
    delete list_;
    list_ = nullptr;
    if (view_) lv_obj_clean(view_);
    build();
}

void SettingsDetailScreen::build() {
    lv_obj_t* v = view_;
    items_.clear();
    lastState_ = app_.snap().state;
    ui::drawTitleBar(v, std::string("Settings - ") + groupName(group_), "", true, "violet");
    switch (group_) {
        case kGroupGuitar: buildGuitar(); break;
        case kGroupInputs: buildInputs(); break;
        case kGroupFeel: buildFeel(); break;
        case kGroupLights: buildLights(); break;
        case kGroupModes: buildModes(); break;
        default: buildApp(); break;
    }
    std::vector<ui::MenuRow> rows;
    rows.reserve(items_.size());
    for (const auto& it : items_) {
        const std::string val = it.value ? it.value() : "";
        rows.push_back({it.label, trimValue(val, 18), "", it.chevron && val.empty(), false, false});
    }
    if (focus_ >= static_cast<int>(rows.size())) focus_ = std::max(0, static_cast<int>(rows.size()) - 1);
    list_ = new ui::MenuList(v, 8, 23, 304, 100);
    list_->setRows(rows);
    list_->setFocus(focus_);
    list_->onRowChanged = [this] {
        focus_ = list_->focus();
        updateDesc();
    };
    descLbl_ = ui::label(v, "", 8, 125, 304, ui::f10(), ui::muted());
    ui::wrapLabel(descLbl_, 1);
    lv_obj_set_height(descLbl_, 21);
    updateDesc();
    ui::drawHintBar(v, {{"F/X", "Move"}, {"Z/C", "Adj"}, {"ENTER", "Open"}, {"ESC", "Back"}});
}

void SettingsDetailScreen::updateDesc() {
    if (!descLbl_) return;
    if (focus_ >= 0 && focus_ < static_cast<int>(items_.size())) ui::setText(descLbl_, items_[focus_].desc);
    else ui::setText(descLbl_, "");
}

void SettingsDetailScreen::tick() {
    if (!view_) return;
    if (app_.snap().state != lastState_) {
        lastState_ = app_.snap().state;
        refresh();
    }
}

void SettingsDetailScreen::onKey(uint32_t key) {
    if (key == kKeyEsc) {
        app_.back();
        return;
    }
    if (!list_) return;
    if (key == kKeyUp) {
        list_->move(-1);
        focus_ = list_->focus();
        updateDesc();
        return;
    }
    if (key == kKeyDown) {
        list_->move(1);
        focus_ = list_->focus();
        updateDesc();
        return;
    }
    if (focus_ < 0 || focus_ >= static_cast<int>(items_.size())) return;
    Item& it = items_[focus_];
    if (key == kKeyLeft || key == kKeyRight) {
        if (it.adjust) {
            it.adjust(key == kKeyRight ? 1 : -1);
            refresh();
        }
        return;
    }
    if (key == kKeyEnter || key == ' ') {
        if (it.action) {
            it.action();
        } else if (it.adjust) {
            it.adjust(1);
            refresh();
        }
    }
}

std::string SettingsDetailScreen::helpText() const {
    return "Use F/X (or arrow keys) to move, Z/C to adjust toggles, cycles and steppers, and ENTER to open actions or edit text. Every change is saved to the guitar automatically.";
}

void SettingsDetailScreen::buildGuitar() {
    {
        Item it;
        it.label = "Device name";
        it.kind = Kind::TextEdit;
        it.value = [this] {
            const std::string n = app_.ext().devName();
            return n.empty() ? std::string("Polybar Guitar") : n;
        };
        it.action = [this] { app_.go(Route{ScreenId::TextEdit, 0}, true); };
        it.desc = "Name shown in Live test and over USB. ENTER edits (25 printable characters).";
        addItem(it);
    }
    {
        Item it;
        it.label = "USB mode";
        it.kind = Kind::Cycle;
        it.value = [this] { return std::string(modeName(app_.cfg().usbMode())); };
        it.adjust = [this](int d) {
            int m = app_.cfg().usbMode();
            if (m >= kNumModes) m = 0;
            m = (m + d + kNumModes) % kNumModes;
            app_.cfg().setUsbMode(static_cast<uint8_t>(m));
            applyCfg(app_);
        };
        it.desc = "Reconnect to apply. Console modes hide setup: hold Plus while re-plugging.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Board";
        it.kind = Kind::Info;
        it.value = [this] { return app_.snap().info.valid ? std::string(boardName(app_.snap().info.board)) : std::string("Pico 2"); };
        it.desc = "Board reported by YAGCC INFO (RP2350 = Pico 2).";
        addItem(it);
    }
    {
        Item it;
        it.label = "Firmware";
        it.kind = Kind::Info;
        it.value = [this] { return app_.snap().info.valid ? ("YAGCC " + app_.firmwareVersionString()) : std::string("Not connected"); };
        it.desc = "Firmware running on the controller. FretForge bundles YAGCC 0.58 for Pico 2.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Target presets";
        it.kind = Kind::Action;
        it.chevron = true;
        it.value = [this] { return std::string(modeName(app_.cfg().usbMode())); };
        it.action = [this] { app_.go(Route{ScreenId::Presets, 0}, true); };
        it.desc = "One-tap USB mode for Clone Hero / YARG / Stage Tour, Fortnite Festival, PS3 and more.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Backups";
        it.kind = Kind::Action;
        it.chevron = true;
        it.value = [this] { return std::to_string(listBackups().size()) + " saved"; };
        it.action = [this] { app_.go(Route{ScreenId::Backups, 0}, true); };
        it.desc = "Save and restore local JSON backups of the guitar config and extension page.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Save settings now";
        it.kind = Kind::Action;
        it.chevron = true;
        it.action = [this] {
            if (!app_.haveConfig()) { app_.toast("No controller connected", true); return; }
            app_.applyConfig(true, true);
        };
        it.desc = "Force a SETCFG + SETEXT + SAVE to flash even though edits auto-save.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Restore guitar defaults";
        it.kind = Kind::Action;
        it.chevron = true;
        it.action = [this] {
            if (!app_.haveConfig()) { app_.toast("No controller connected", true); return; }
            app_.showDialog("Restore defaults?", "Resets all pins, tilt, lights and modes to YAGCC defaults. Backups are kept.",
                            "Restore", [&app = app_] {
                                app.device().requestDefaults();
                                app.go(Route{ScreenId::Home, 0}, false);
                                app.toast("Restoring guitar defaults...");
                            });
        };
        it.desc = "Resets the controller config to YAGCC defaults (DEFAULTS + SAVE).";
        addItem(it);
    }
}

void SettingsDetailScreen::buildInputs() {
    {
        Item it;
        it.label = "Map inputs";
        it.kind = Kind::Action;
        it.chevron = true;
        it.action = [this] {
            if (!app_.haveConfig()) { app_.toast("Connect a controller first", true); return; }
            app_.go(Route{ScreenId::Wizard, 1}, true);
        };
        it.desc = "Open the guided press-twice mapping wizard for all nine controls.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Wiring presets";
        it.kind = Kind::Action;
        it.chevron = true;
        it.action = [this] { app_.go(Route{ScreenId::Presets, 2}, true); };
        it.desc = "One-tap pin fill for a known DIY build (GP6-GP14 + ADXL345 on GP0/GP1).";
        addItem(it);
    }
    for (int f = 0; f < kNumFunctions; f++) {
        Item it;
        it.label = std::string(kSetFuncNames[f]) + " pin";
        it.kind = Kind::Cycle;
        it.value = [this, f] { return pinLabel(app_.cfg().pin(f)); };
        it.adjust = [this, f](int d) {
            auto& cfg = app_.cfg();
            const uint8_t np = cyclePin(cfg, f, 0, cfg.pin(f), d);
            cfg.setPin(f, np);
            applyCfg(app_);
        };
        it.desc = "GPIO wired to " + std::string(kSetFuncNames[f]) + ". GP0/GP1 are reserved for ADXL345 I2C.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Whammy channel";
        it.kind = Kind::Cycle;
        it.value = [this] { return whammyLabel(app_.cfg().whammyCh()); };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            const uint8_t opts[4] = {kPinNone, 0, 1, 2};
            uint8_t cur = cfg.whammyCh();
            int idx = 0;
            for (int i = 0; i < 4; i++) if (opts[i] == cur) idx = i;
            idx = (idx + d + 4) % 4;
            cfg.setWhammyCh(opts[idx]);
            applyCfg(app_);
        };
        it.desc = "Analog Hall whammy ADC channel (GP26-GP28). None on this build.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Whammy invert";
        it.kind = Kind::Toggle;
        it.value = [this] { return app_.cfg().whammyInvert() ? "ON" : "OFF"; };
        it.adjust = [this](int) {
            auto& cfg = app_.cfg();
            cfg.setWhammyInvert(!cfg.whammyInvert());
            applyCfg(app_);
        };
        it.desc = "Flip the whammy direction when the Hall sensor reads backwards.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Star = D-pad left";
        it.kind = Kind::Toggle;
        it.value = [this] { return app_.cfg().starDpadLeft() ? "ON" : "OFF"; };
        it.adjust = [this](int) {
            auto& cfg = app_.cfg();
            cfg.setStarDpadLeft(!cfg.starDpadLeft());
            applyCfg(app_);
        };
        it.desc = "Also emit D-pad Left when Star Power is pressed.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Tilt switch pin";
        it.kind = Kind::Cycle;
        it.value = [this] { return pinLabel(app_.cfg().tiltPin()); };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            cfg.setTiltPin(cyclePin(cfg, -1, 3, cfg.tiltPin(), d));
            applyCfg(app_);
        };
        it.desc = "GPIO of a ball tilt switch if fitted (not needed for the ADXL345).";
        addItem(it);
    }
}

void SettingsDetailScreen::buildFeel() {
    {
        Item it;
        it.label = "Debounce mode";
        it.kind = Kind::Cycle;
        it.value = [this] {
            const int m = app_.cfg().debounceMode();
            return std::string(m >= 0 && m < 3 ? kFeelDebounceNames[m] : "Unknown");
        };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            cfg.setDebounceMode(static_cast<uint8_t>((cfg.debounceMode() + d + 3) % 3));
            applyCfg(app_);
        };
        it.desc = "Hold after release (instant press), press delay, or both edges stable.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Debounce time";
        it.kind = Kind::Cycle;
        it.value = [this] { return debounceLabel(app_.cfg()); };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            int v = static_cast<int>(cfg.debounce100us()) + d * 5; // 0.5 ms
            v = std::max(0, std::min(200, v));
            cfg.setDebounce100us(static_cast<uint16_t>(v));
            applyCfg(app_);
        };
        it.desc = "Switch debounce window in 0.5 ms steps (default 5.0 ms).";
        addItem(it);
    }
    {
        Item it;
        it.label = "Strum guard";
        it.kind = Kind::Cycle;
        it.value = [this] { return std::to_string(app_.ext().strumGuard()) + " ms"; };
        it.adjust = [this](int d) {
            int v = static_cast<int>(app_.ext().strumGuard()) + d;
            v = std::max(0, std::min(50, v));
            app_.ext().setStrumGuard(static_cast<uint8_t>(v));
            applyCfg(app_);
        };
        it.desc = "Minimum gap between strum edges so one strum counts once.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Combined strum";
        it.kind = Kind::Toggle;
        it.value = [this] { return app_.cfg().combinedStrum() ? "ON" : "OFF"; };
        it.adjust = [this](int) {
            auto& cfg = app_.cfg();
            cfg.setCombinedStrum(!cfg.combinedStrum());
            applyCfg(app_);
        };
        it.desc = "Treat Strum Up and Strum Down as one combined strum input.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Whammy smoothing";
        it.kind = Kind::Cycle;
        it.value = [this] { return std::to_string(app_.cfg().whammySmooth()); };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            int v = static_cast<int>(cfg.whammySmooth()) + d;
            v = std::max(0, std::min(6, v));
            cfg.setWhammySmooth(static_cast<uint8_t>(v));
            applyCfg(app_);
        };
        it.desc = "Whammy averaging 0 (off) to 6 (heavy).";
        addItem(it);
    }
    {
        Item it;
        it.label = "Whammy deadzone";
        it.kind = Kind::Cycle;
        it.value = [this] { return std::to_string(app_.cfg().whammyDeadzone()) + "%"; };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            int v = static_cast<int>(cfg.whammyDeadzone()) + d;
            v = std::max(0, std::min(50, v));
            cfg.setWhammyDeadzone(static_cast<uint8_t>(v));
            applyCfg(app_);
        };
        it.desc = "Percent of whammy range ignored at rest.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Tilt sensor";
        it.kind = Kind::Cycle;
        it.value = [this] { return tiltSourceLabel(app_.cfg().tiltSensor(0).src); };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            auto ts = cfg.tiltSensor(0);
            int idx = 0;
            for (int i = 0; i < 7; i++) if (kTiltSrcVals[i] == ts.src) idx = i;
            idx = (idx + d + 7) % 7;
            const uint8_t ns = kTiltSrcVals[idx];
            if (ts.src == kPinNone && ns != kPinNone) {
                ts.target = 1; // press Star Power
                ts.threshold = 35;
                ts.min = 0; ts.max = 4095;
                cfg.setTiltFunc(1, kTiltFuncStar);
            }
            ts.src = ns;
            cfg.setTiltSensor(0, ts);
            if (ns >= kSrcAccelX && ns <= kSrcAccelZ && cfg.accelSda() == kPinNone) cfg.setAccelPins(0, 1);
            applyCfg(app_);
        };
        it.desc = "Source for tilt: ADXL345 axis (capture in the wizard) or an analog channel.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Tilt acts as";
        it.kind = Kind::Cycle;
        it.value = [this] { return std::string(kActsNames[actsAsIndex(app_.cfg())]); };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            setActsAs(cfg, (actsAsIndex(cfg) + d + 10) % 10);
            applyCfg(app_);
        };
        it.desc = "Star Power is the classic tilt action; Whammy sends tilt to the whammy axis.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Tilt threshold";
        it.kind = Kind::Cycle;
        it.value = [this] { return std::to_string(app_.cfg().tiltSensor(0).threshold) + "%"; };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            auto ts = cfg.tiltSensor(0);
            int v = static_cast<int>(ts.threshold) + d * 5;
            v = std::max(5, std::min(95, v));
            ts.threshold = static_cast<uint8_t>(v);
            cfg.setTiltSensor(0, ts);
            applyCfg(app_);
        };
        it.desc = "How far into the calibrated tilt range triggers Star Power (with hysteresis).";
        addItem(it);
    }
    {
        Item it;
        it.label = "Tilt invert";
        it.kind = Kind::Toggle;
        it.value = [this] { return app_.cfg().tiltSensor(0).invert ? "ON" : "OFF"; };
        it.adjust = [this](int) {
            auto& cfg = app_.cfg();
            auto ts = cfg.tiltSensor(0);
            ts.invert = ts.invert ? 0 : 1;
            cfg.setTiltSensor(0, ts);
            applyCfg(app_);
        };
        it.desc = "Invert the tilt reading if level reads high and tilted reads low.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Tilt switch acts as";
        it.kind = Kind::Cycle;
        it.value = [this] { return std::string(kSwitchFuncNames[switchActsIndex(app_.cfg())]); };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            const int idx = (switchActsIndex(cfg) + d + 9) % 9;
            cfg.setTiltFunc(0, kSwitchFuncVals[idx]);
            applyCfg(app_);
        };
        it.desc = "Function pressed by a ball tilt switch (when fitted).";
        addItem(it);
    }
    if (app_.advancedUnlocked()) {
        Item gate;
        gate.label = "Accel gravity gate";
        gate.kind = Kind::Cycle;
        gate.value = [this] { return std::to_string(app_.cfg().accelGate()); };
        gate.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            int v = static_cast<int>(cfg.accelGate()) + d * 5;
            v = std::max(0, std::min(100, v));
            cfg.setAccelGate(static_cast<uint8_t>(v));
            applyCfg(app_);
        };
        gate.desc = "Drop accel samples more than this far from 1 g (0 = off).";
        addItem(gate);

        Item med;
        med.label = "Accel median";
        med.kind = Kind::Cycle;
        med.value = [this] {
            const uint8_t m = app_.cfg().accelMedian();
            return m == 0 ? std::string("Off") : std::to_string(m);
        };
        med.adjust = [this](int d) {
            const uint8_t opts[5] = {0, 3, 5, 7, 9};
            auto& cfg = app_.cfg();
            int idx = 0;
            for (int i = 0; i < 5; i++) if (opts[i] == cfg.accelMedian()) idx = i;
            idx = (idx + d + 5) % 5;
            cfg.setAccelMedian(opts[idx]);
            applyCfg(app_);
        };
        med.desc = "Median window for accelerometer samples (3 by default).";
        addItem(med);

        Item lp;
        lp.label = "Accel low-pass";
        lp.kind = Kind::Cycle;
        lp.value = [this] { return std::to_string(app_.cfg().accelLowpass()) + " Hz"; };
        lp.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            int v = static_cast<int>(cfg.accelLowpass()) + d * 5;
            v = std::max(0, std::min(100, v));
            cfg.setAccelLowpass(static_cast<uint8_t>(v));
            applyCfg(app_);
        };
        lp.desc = "Butterworth low-pass cutoff in Hz for the accelerometer (0 = off).";
        addItem(lp);

        Item sleep;
        sleep.label = "Idle sleep";
        sleep.kind = Kind::Cycle;
        sleep.value = [this] {
            const int m = app_.cfg().sleepMin();
            return m == 0 ? std::string("Never") : (std::to_string(m) + " min");
        };
        sleep.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            int v = static_cast<int>(cfg.sleepMin()) + d;
            v = std::max(0, std::min(30, v));
            cfg.setSleepMin(static_cast<uint8_t>(v));
            applyCfg(app_);
        };
        sleep.desc = "Minutes of inactivity before the guitar sleeps (0 = never).";
        addItem(sleep);
    }
}

void SettingsDetailScreen::buildLights() {
    {
        Item it;
        it.label = "Light presets";
        it.kind = Kind::Action;
        it.chevron = true;
        it.action = [this] { app_.go(Route{ScreenId::Presets, 1}, true); };
        it.desc = "Polybar Classic, Guitar Hero Classic, Rock Band, Neon, Stealth and Mono White.";
        addItem(it);
    }
    {
        Item it;
        it.label = "LEDs enabled";
        it.kind = Kind::Toggle;
        it.value = [this] { return app_.cfg().rgbEnabled() ? "ON" : "OFF"; };
        it.adjust = [this](int) {
            auto& cfg = app_.cfg();
            cfg.setRgbEnabled(!cfg.rgbEnabled());
            applyCfg(app_);
        };
        it.desc = "Enable the addressable LED engine (needs a data pin to light up).";
        addItem(it);
    }
    {
        Item it;
        it.label = "Data pin";
        it.kind = Kind::Cycle;
        it.value = [this] { return pinLabel(app_.cfg().rgbPin()); };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            cfg.setRgbPin(cyclePin(cfg, -1, 1, cfg.rgbPin(), d));
            applyCfg(app_);
        };
        it.desc = "GPIO driving the WS2812 / SK6812 / APA102 data line.";
        addItem(it);
    }
    {
        Item it;
        it.label = "LED type";
        it.kind = Kind::Cycle;
        it.value = [this] {
            const uint8_t t = app_.cfg().ledType();
            return std::string(t < 3 ? kLedTypeNames[t] : "Unknown");
        };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            cfg.setLedType(static_cast<uint8_t>((cfg.ledType() + d + 3) % 3));
            applyCfg(app_);
        };
        it.desc = "Chip type on the LED chain.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Color order";
        it.kind = Kind::Cycle;
        it.value = [this] {
            const uint8_t o = app_.cfg().ledOrder();
            return std::string(o < 6 ? kLedOrderNames[o] : "GRB");
        };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            cfg.setLedOrder(static_cast<uint8_t>((cfg.ledOrder() + d + 6) % 6));
            applyCfg(app_);
        };
        it.desc = "Byte order on the LED data wire (most strips are GRB).";
        addItem(it);
    }
    {
        Item it;
        it.label = "Clock pin (APA102)";
        it.kind = Kind::Cycle;
        it.value = [this] { return pinLabel(app_.cfg().ledClkPin()); };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            cfg.setLedClkPin(cyclePin(cfg, -1, 2, cfg.ledClkPin(), d));
            applyCfg(app_);
        };
        it.desc = "Clock GPIO for APA102 / SK9822 chains; unused for WS2812/SK6812.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Fret LED count";
        it.kind = Kind::Toggle;
        it.value = [this] { return std::to_string(app_.cfg().fretLeds()); };
        it.adjust = [this](int) {
            auto& cfg = app_.cfg();
            cfg.setFretLeds(cfg.fretLeds() == 1 ? 2 : 1);
            applyCfg(app_);
        };
        it.desc = "LEDs under each fret: 1 or 2.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Strum LEDs";
        it.kind = Kind::Cycle;
        it.value = [this] { return std::to_string(app_.cfg().strumLeds()); };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            int v = static_cast<int>(cfg.strumLeds()) + d;
            v = std::max(0, std::min(8, v));
            cfg.setStrumLeds(static_cast<uint8_t>(v));
            applyCfg(app_);
        };
        it.desc = "Number of strum-bar LEDs in the chain (0-8).";
        addItem(it);
    }
    {
        Item it;
        it.label = "Brightness";
        it.kind = Kind::Cycle;
        it.value = [this] { return std::to_string(app_.cfg().rgbBrightness()) + " /255"; };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            int v = static_cast<int>(cfg.rgbBrightness()) + d * 16;
            v = std::max(0, std::min(255, v));
            cfg.setRgbBrightness(static_cast<uint8_t>(v));
            applyCfg(app_);
        };
        it.desc = "Global LED brightness (0 = dark, 255 = full).";
        addItem(it);
    }
    const char* fretNames[5] = {"Green color", "Red color", "Yellow color", "Blue color", "Orange color"};
    for (int f = 0; f < kNumFrets; f++) {
        Item it;
        it.label = fretNames[f];
        it.kind = Kind::Cycle;
        it.value = [this, f] {
            const int idx = paletteIndexFor(app_.cfg().fretColorComp(f, 0), app_.cfg().fretColorComp(f, 1),
                                            app_.cfg().fretColorComp(f, 2));
            if (idx >= 0) return std::string(kSetPalette[idx].name);
            char buf[12];
            std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", app_.cfg().fretColorComp(f, 0),
                          app_.cfg().fretColorComp(f, 1), app_.cfg().fretColorComp(f, 2));
            return std::string(buf);
        };
        it.adjust = [this, f](int d) {
            auto& cfg = app_.cfg();
            int idx = paletteIndexFor(cfg.fretColorComp(f, 0), cfg.fretColorComp(f, 1), cfg.fretColorComp(f, 2));
            if (idx < 0) idx = 0;
            idx = (idx + d + 10) % 10;
            cfg.setFretColorAll(f, kSetPalette[idx].r, kSetPalette[idx].g, kSetPalette[idx].b);
            applyCfg(app_);
        };
        it.desc = "Idle and pressed color for this fret LED.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Star color";
        it.kind = Kind::Cycle;
        it.value = [this] {
            const auto& cfg = app_.cfg();
            const int idx = paletteIndexFor(cfg.starColor(0), cfg.starColor(1), cfg.starColor(2));
            return idx >= 0 ? std::string(kSetPalette[idx].name) : std::string("Custom");
        };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            int idx = paletteIndexFor(cfg.starColor(0), cfg.starColor(1), cfg.starColor(2));
            if (idx < 0) idx = 0;
            idx = (idx + d + 10) % 10;
            cfg.setStarColor(kSetPalette[idx].r, kSetPalette[idx].g, kSetPalette[idx].b);
            applyCfg(app_);
        };
        it.desc = "Color used while Star Power is active.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Star effect";
        it.kind = Kind::Cycle;
        it.value = [this] {
            const uint8_t v = app_.cfg().starAnim();
            return std::string(v < 7 ? kStarAnimNames[v] : "Pulse");
        };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            cfg.setStarAnim(static_cast<uint8_t>((cfg.starAnim() + d + 7) % 7));
            applyCfg(app_);
        };
        it.desc = "Animation while Star Power is held.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Star press flash";
        it.kind = Kind::Toggle;
        it.value = [this] { return (app_.cfg().ledFlags() & 2) ? "ON" : "OFF"; };
        it.adjust = [this](int) {
            auto& cfg = app_.cfg();
            cfg.setLedFlags(static_cast<uint8_t>(cfg.ledFlags() ^ 0x02));
            applyCfg(app_);
        };
        it.desc = "White flash when the player presses Star Power (LEDF_STAR_FLASH).";
        addItem(it);
    }
}

void SettingsDetailScreen::buildModes() {
    {
        Item it;
        it.label = "Target presets";
        it.kind = Kind::Action;
        it.chevron = true;
        it.value = [this] { return std::string(modeName(app_.cfg().usbMode())); };
        it.action = [this] { app_.go(Route{ScreenId::Presets, 0}, true); };
        it.desc = "One-tap USB mode: Clone Hero/YARG/Stage Tour, Fortnite Festival, PS3, Xbox 360, Auto.";
        addItem(it);
    }
    {
        Item it;
        it.label = "USB mode";
        it.kind = Kind::Cycle;
        it.value = [this] { return std::string(modeName(app_.cfg().usbMode())); };
        it.adjust = [this](int d) {
            int m = app_.cfg().usbMode();
            if (m >= kNumModes) m = 0;
            m = (m + d + kNumModes) % kNumModes;
            app_.cfg().setUsbMode(static_cast<uint8_t>(m));
            applyCfg(app_);
        };
        it.desc = "Default USB mode when nothing is held at plug-in. Reconnect to apply.";
        addItem(it);
    }
    {
        Item it;
        it.label = "XInput type";
        it.kind = Kind::Cycle;
        it.value = [this] { return app_.cfg().xinputType() == 0 ? "Guitar Hero" : "Rock Band"; };
        it.adjust = [this](int d) {
            auto& cfg = app_.cfg();
            cfg.setXinputType(static_cast<uint8_t>((cfg.xinputType() + d + 2) % 2));
            applyCfg(app_);
        };
        it.desc = "XInput guitar flavour reported to the host.";
        addItem(it);
    }
    const char* fretNames[5] = {"Green", "Red", "Yellow", "Blue", "Orange"};
    for (int f = 0; f < kNumFrets; f++) {
        Item it;
        it.label = std::string("Boot mode - ") + fretNames[f];
        it.kind = Kind::Cycle;
        it.value = [this, f] { return modeValue(app_.cfg().bootMode(f)); };
        it.adjust = [this, f](int d) {
            auto& cfg = app_.cfg();
            const uint8_t cur = cfg.bootMode(f);
            int idx = 0;
            if (cur == kPinNone || cur >= kNumModes) idx = 0;
            else idx = cur + 1; // 0 = default, 1..13 = mode 0..12
            idx = (idx + d + (kNumModes + 1)) % (kNumModes + 1);
            const uint8_t nv = idx == 0 ? kPinNone : static_cast<uint8_t>(idx - 1);
            cfg.setBootMode(f, nv);
            applyCfg(app_);
        };
        it.desc = "Mode selected when holding this fret while plugging the guitar in.";
        addItem(it);
    }
}

void SettingsDetailScreen::buildApp() {
    {
        Item it;
        it.label = "Color-blind fret labels";
        it.kind = Kind::Toggle;
        it.value = [this] { return app_.settings().colorBlindLabels ? "ON" : "OFF"; };
        it.adjust = [this](int) {
            app_.settingsMut().colorBlindLabels = !app_.settings().colorBlindLabels;
            app_.saveSettings();
        };
        it.desc = "Show G R Y B O letters on fret LEDs in Live test.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Show advanced options";
        it.kind = Kind::Toggle;
        it.value = [this] { return app_.settings().showAdvanced ? "ON" : "OFF"; };
        it.adjust = [this](int) {
            app_.settingsMut().showAdvanced = !app_.settings().showAdvanced;
            app_.saveSettings();
        };
        it.desc = "Reveal accelerometer filters and idle sleep in Settings > Feel.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Replay welcome tour";
        it.kind = Kind::Action;
        it.chevron = true;
        it.action = [this] {
            app_.settingsMut().firstRunDone = false;
            app_.saveSettings();
            app_.go(Route{ScreenId::Welcome, 0}, false);
        };
        it.desc = "Show the first-run walkthrough again.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Guide";
        it.kind = Kind::Action;
        it.chevron = true;
        it.action = [this] { app_.go(Route{ScreenId::Guide, 0}, true); };
        it.desc = "Wiring, BOOTSEL flashing and USB mode cheat sheet.";
        addItem(it);
    }
    {
        Item it;
        it.label = "About FretForge";
        it.kind = Kind::Action;
        it.chevron = true;
        it.action = [this] { app_.go(Route{ScreenId::About, 0}, true); };
        it.desc = "Version, licenses and credits.";
        addItem(it);
    }
    {
        Item it;
        it.label = "Reset app settings";
        it.kind = Kind::Action;
        it.chevron = true;
        it.action = [this] {
            app_.showDialog("Reset app settings?", "Clears local preferences (tour, labels, advanced options). The guitar config is untouched.",
                            "Reset", [&app = app_] {
                                app.settingsMut() = AppSettings{};
                                app.saveSettings();
                                app.rebuild();
                                app.toast("App settings reset");
                            });
        };
        it.desc = "Reset only FretForge local settings; the controller config is not changed.";
        addItem(it);
    }
}

} // namespace ff
