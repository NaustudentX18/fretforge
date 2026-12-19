#include "app.h"

#include "screen_factory.h"
#include "input.h"
#include "firmware.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <thread>

#if USE_DESKTOP
#include <SDL.h>
#else
#include "src/drivers/display/fb/lv_linux_fbdev.h"
#include <csignal>
#include <unistd.h>
#endif

#ifndef APP_FRAMEBUFFER_DEVICE
#define APP_FRAMEBUFFER_DEVICE "/dev/fb0"
#endif

namespace ff {
namespace {

uint32_t tickMs() {
    using namespace std::chrono;
    static const auto start = steady_clock::now();
    return static_cast<uint32_t>(duration_cast<milliseconds>(steady_clock::now() - start).count());
}

uint64_t nowMs64() {
    using namespace std::chrono;
    return static_cast<uint64_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

#if !USE_DESKTOP
volatile sig_atomic_t gSignal = 0;
void sigHandler(int) { gSignal = 1; }
#endif

void splitComma(const std::string& s, std::vector<std::string>& out) {
    size_t pos = 0;
    while (pos <= s.size()) {
        size_t c = s.find(',', pos);
        if (c == std::string::npos) c = s.size();
        std::string item = s.substr(pos, c - pos);
        if (!item.empty()) out.push_back(item);
        pos = c + 1;
    }
}

} // namespace

const char* groupName(int g) {
    switch (g) {
        case kGroupGuitar: return "Guitar";
        case kGroupInputs: return "Inputs";
        case kGroupFeel: return "Feel";
        case kGroupLights: return "Lights";
        case kGroupModes: return "Modes";
        case kGroupApp: return "App";
        default: return "Settings";
    }
}

App::App() = default;
App::~App() {
    if (device_) device_->stop();
#if USE_DESKTOP
    if (sdlTexture_) SDL_DestroyTexture(sdlTexture_);
    if (sdlRenderer_) SDL_DestroyRenderer(sdlRenderer_);
    if (sdlWindow_) SDL_DestroyWindow(sdlWindow_);
#endif
}

void App::initDisplay() {
    lv_tick_set_cb(tickMs);
#if USE_DESKTOP
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS);
    sdlWindow_ = SDL_CreateWindow("FretForge", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, ui::kW,
                                  ui::kH, 0);
    sdlRenderer_ = SDL_CreateRenderer(sdlWindow_, -1, SDL_RENDERER_SOFTWARE);
    if (!sdlRenderer_) sdlRenderer_ = SDL_CreateRenderer(sdlWindow_, -1, 0);
    sdlTexture_ = SDL_CreateTexture(sdlRenderer_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                    ui::kW, ui::kH);
    display_ = lv_display_create(ui::kW, ui::kH);
    lv_display_set_color_format(display_, LV_COLOR_FORMAT_ARGB8888);
    drawBuf_.assign(static_cast<size_t>(ui::kW) * ui::kH * 4, 0);
    lv_display_set_buffers(display_, drawBuf_.data(), nullptr, static_cast<uint32_t>(drawBuf_.size()),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display_, [](lv_display_t* d, const lv_area_t* area, uint8_t* px_map) {
        App* app = static_cast<App*>(lv_display_get_user_data(d));
        if (app && app->sdlRenderer_ && app->sdlTexture_) {
            const int w = area->x2 - area->x1 + 1;
            const int h = area->y2 - area->y1 + 1;
            SDL_Rect r{area->x1, area->y1, w, h};
            SDL_UpdateTexture(app->sdlTexture_, &r, px_map, w * 4);
            SDL_RenderClear(app->sdlRenderer_);
            SDL_RenderCopy(app->sdlRenderer_, app->sdlTexture_, nullptr, nullptr);
            SDL_RenderPresent(app->sdlRenderer_);
        }
        lv_display_flush_ready(d);
    });
    lv_display_set_user_data(display_, this);
#else
    const char* fbEnv = std::getenv("LV_LINUX_FBDEV_DEVICE");
    const char* fbPath = (fbEnv && *fbEnv) ? fbEnv : APP_FRAMEBUFFER_DEVICE;
    display_ = lv_linux_fbdev_create();
    if (display_) {
        if (lv_linux_fbdev_set_file(display_, fbPath) != LV_RESULT_OK) {
            fprintf(stderr, "FretForge: cannot open framebuffer %s\n", fbPath);
        }
    }
#endif
}

void App::initOverlays() {
    lv_obj_t* screen = lv_screen_active();
    screenHost_ = lv_obj_create(screen);
    lv_obj_remove_style_all(screenHost_);
    lv_obj_set_pos(screenHost_, 0, 0);
    lv_obj_set_size(screenHost_, ui::kW, ui::kH);
    lv_obj_clear_flag(screenHost_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screenHost_, ui::bg(), 0);
    lv_obj_set_style_bg_opa(screenHost_, LV_OPA_COVER, 0);
    // Overlays are siblings created after screenHost_ on the active screen so
    // they draw above every screen and are included in LVGL snapshots.
    auto makeLayer = [&](lv_obj_t*& root) {
        root = lv_obj_create(screen);
        lv_obj_remove_style_all(root);
        lv_obj_set_pos(root, 0, 0);
        lv_obj_set_size(root, ui::kW, ui::kH);
        lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(root, LV_OBJ_FLAG_CLICKABLE);
    };
    makeLayer(dialogRoot_);
    makeLayer(helpRoot_);
    makeLayer(toastRoot_);
}

void App::syncDeviceState() {
    if (!device_) return;
    DeviceSnapshot s = device_->snapshot();
    if (!firmwareUserChosen_ && s.info.valid) {
        const std::string want = firmwareIdForBoard(s.info.board);
        if (want != firmwareId_) {
            firmwareId_ = want;
            if (s.has_config && snap_.info.board != s.info.board) cfgSeq_ = ~cfgSeq_; // force a rebuild on board flip
        }
    }
    const bool newCfg = s.has_config && s.config_seq != cfgSeq_;
    snap_ = std::move(s);
    if (newCfg) {
        cfg_ = snap_.main_cfg;
        ext_ = snap_.ext_cfg;
        cfgSeq_ = snap_.config_seq;
        cfgLoaded_ = true;
    }
}

void App::buildScreen() {
    if (!screenHost_) return;
    lv_obj_clean(screenHost_);
    screen_ = makeScreen(*this, current_);
    if (screen_) {
        screen_->view_ = screenHost_;
        screen_->build();
    }
    renderDialog();
    renderHelp();
    renderToast();
}

void App::rebuild() { buildScreen(); }

void App::go(Route r, bool push) {
    if (push) backStack_.push_back(current_);
    current_ = r;
    if (r.id == ScreenId::Wizard) {
        wizardStep_ = r.arg;
        wizardEntryStep_ = r.arg;
    }
    buildScreen();
}

void App::back() {
    if (current_.id == ScreenId::Wizard && wizardStep_ > wizardEntryStep_) {
        setWizardStep(wizardStep_ - 1);
        return;
    }
    if (!backStack_.empty()) {
        Route r = backStack_.back();
        backStack_.pop_back();
        current_ = r;
        if (r.id == ScreenId::Wizard) {
            wizardStep_ = r.arg;
            wizardEntryStep_ = r.arg;
        }
        buildScreen();
        return;
    }
    if (current_.id != ScreenId::Home) {
        current_ = Route{ScreenId::Home, 0};
        buildScreen();
    }
}

void App::setWizardStep(int s) {
    wizardStep_ = std::max(0, std::min(5, s));
    if (current_.id == ScreenId::Wizard) {
        current_.arg = wizardStep_;
        rebuild();
    }
}

void App::applyConfig(bool save, bool toastOnSave) {
    if (!cfgLoaded_) return;
    cfg_.seal();
    ext_.seal();
    device_->applyConfig(cfg_, ext_, save);
    if (save && toastOnSave) toastOn("Saved to guitar");
}

void App::startFlash() {
    const std::string path = firmwarePath();
    if (path.empty()) {
        toastOn("Bundled firmware not found", true);
        return;
    }
    device_->requestFlash(path, true);
}

std::string App::firmwarePath() const {
    const auto list = listFirmware();
    const FirmwareFile* f = findFirmware(list, firmwareId_);
    if (!f || !f->exists) {
        // fall back to the default Pico 2 image so a missing entry cannot brick the flow
        f = findFirmware(list, "pico2");
    }
    return (f && f->exists) ? f->path : std::string();
}

void App::setFirmwareId(const std::string& id, bool userChosen) {
    firmwareId_ = id;
    if (userChosen) firmwareUserChosen_ = true;
}

std::string App::inputPath() const {
#if USE_DESKTOP
    return "SDL keyboard";
#else
    return (evdev_ && evdev_->isOpen()) ? evdev_->path() : std::string("(not open)");
#endif
}

std::string App::boardString() const {
    if (!snap_.info.valid) return "Pico 2";
    return boardName(snap_.info.board);
}

std::string App::firmwareVersionString() const {
    if (!snap_.info.valid) return "-";
    return std::to_string(snap_.info.major) + "." + std::to_string(snap_.info.minor);
}

void App::saveSettings() { saveAppSettings(settings_); }

int App::nextSetupStep() const {
    if (snap_.state != DeviceState::Ready || !cfgLoaded_) return 0;
    for (int f = 0; f < kNumFunctions; f++) {
        if (cfg_.pin(f) == kPinNone) return 1;
    }
    const auto ts = cfg_.tiltSensor(0);
    if (ts.src == kPinNone) return 2;
    if (cfg_.hasLeds() && !cfg_.rgbEnabled()) return 3;
    return 4;
}

void App::openWizardFromHome() {
    go(Route{ScreenId::Wizard, nextSetupStep()}, true);
}

void App::toastOn(const std::string& msg, bool error) {
    toastMsg_ = msg;
    toastError_ = error;
    toastUntil_ = lv_tick_get() + 2200;
    renderToast();
}

void App::toast(const std::string& msg, bool error) { toastOn(msg, error); }

void App::renderToast() {
    if (!toastRoot_) return;
    lv_obj_clean(toastRoot_);
    if (toastMsg_.empty() || static_cast<int32_t>(toastUntil_ - lv_tick_get()) <= 0) return;
    const int tw = std::min(300, static_cast<int>(toastMsg_.size()) * 6 + 18);
    lv_obj_t* box = ui::box(toastRoot_, (ui::kW - tw) / 2, 127, tw, 19, ui::surface2(), 5, true,
                            toastError_ ? ui::danger() : ui::accent());
    lv_obj_t* l = ui::label(box, toastMsg_, 0, 4, tw, ui::f10(), toastError_ ? ui::danger() : ui::text(),
                            LV_TEXT_ALIGN_CENTER);
    (void)l;
}

void App::showDialog(const std::string& title, const std::string& message, const std::string& confirmLabel,
                     std::function<void()> onConfirm) {
    dialog_.active = true;
    dialog_.title = title;
    dialog_.message = message;
    dialog_.confirmLabel = confirmLabel;
    dialog_.onConfirm = std::move(onConfirm);
    dialog_.focus = 0;
    renderDialog();
}

void App::renderDialog() {
    if (!dialogRoot_) return;
    lv_obj_clean(dialogRoot_);
    if (!dialog_.active) return;
    lv_obj_t* shade = ui::box(dialogRoot_, 0, 0, ui::kW, ui::kH, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(shade, LV_OPA_70, 0);
    lv_obj_t* panel = ui::box(dialogRoot_, 18, 26, ui::kW - 36, 118, ui::surface(), 8, true, ui::accent());
    ui::label(panel, dialog_.title, 10, 8, ui::kW - 56, ui::f14(), ui::text(), LV_TEXT_ALIGN_LEFT);
    lv_obj_t* msg = ui::label(panel, dialog_.message, 10, 30, ui::kW - 56, ui::f10(), ui::muted(),
                              LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(msg, LV_LABEL_LONG_WRAP);
    lv_obj_set_height(msg, 44);
    const int bw = 92;
    lv_obj_t* cancel = ui::box(panel, 34, 84, bw, 24, ui::surface2(), 5, true,
                               dialog_.focus == 0 ? ui::accent() : ui::border());
    ui::label(cancel, "Cancel", 0, 6, bw, ui::f12(), dialog_.focus == 0 ? ui::text() : ui::muted(),
              LV_TEXT_ALIGN_CENTER);
    lv_obj_t* confirm = ui::box(panel, ui::kW - 36 - 34 - bw, 84, bw, 24, ui::surface2(), 5, true,
                                dialog_.focus == 1 ? ui::accent() : ui::border());
    ui::label(confirm, dialog_.confirmLabel, 0, 6, bw, ui::f12(), dialog_.focus == 1 ? ui::text() : ui::muted(),
              LV_TEXT_ALIGN_CENTER);
}

void App::dialogKey(uint32_t key) {
    if (key == kKeyLeft || key == kKeyRight || key == kKeyTab || key == 'z' || key == 'Z' || key == 'c' ||
        key == 'C') {
        dialog_.focus = dialog_.focus ? 0 : 1;
        renderDialog();
    } else if (key == kKeyEnter || key == ' ') {
        if (dialog_.focus == 1) {
            auto cb = dialog_.onConfirm;
            dialog_.active = false;
            dialog_.onConfirm = nullptr;
            renderDialog();
            if (cb) cb();
        } else {
            dialog_.active = false;
            renderDialog();
        }
    }
}

void App::renderHelp() {
    if (!helpRoot_) return;
    lv_obj_clean(helpRoot_);
    if (!helpActive_) return;
    ui::box(helpRoot_, 0, 0, ui::kW, ui::kH, lv_color_black(), 0);
    lv_obj_t* shade = lv_obj_get_child(helpRoot_, 0);
    lv_obj_set_style_bg_opa(shade, LV_OPA_70, 0);
    ui::box(helpRoot_, 8, 10, ui::kW - 16, ui::kH - 20, ui::surface(), 8, true, ui::accent());
    ui::label(helpRoot_, "Help", 18, 16, 120, ui::f14(), ui::text(), LV_TEXT_ALIGN_LEFT);
    std::string text = screen_ ? screen_->helpText() : "";
    if (!text.empty()) text += "\n";
    text += "F/X move   Z/C adjust\nENTER select   ESC back\nHold ESC exit   Fn+J screenshot";
    lv_obj_t* l = ui::label(helpRoot_, text, 18, 36, ui::kW - 36, ui::f10(), ui::muted(), LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_height(l, ui::kH - 48);
    ui::label(helpRoot_, "Press H or ENTER to close", 18, ui::kH - 28, ui::kW - 36, ui::f10(), ui::accent(),
              LV_TEXT_ALIGN_RIGHT);
}

void App::takeScreenshot() {
    std::string dir = "/tmp";
    if (const char* h = std::getenv("HOME"); h && *h) {
        dir = std::string(h) + "/Pictures/Screenshots";
    }
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    const uint64_t t = nowMs64();
    const std::string path = dir + "/fretforge_" + std::to_string(t) + ".png";
    std::string err;
    if (captureScreenPng(path, &err)) toast("Saved screenshot: " + std::filesystem::path(path).filename().string());
    else toast("Screenshot failed: " + err, true);
}

void App::onKeyDown(uint32_t rawKey) {
    if (rawKey == kKeyEsc) {
        escDown_ = true;
        escDownMs_ = nowMs64();
        return;
    }
    if (rawKey == kKeyPrintScreen) {
        takeScreenshot();
        return;
    }
    if (dialog_.active) {
        dialogKey(rawKey);
        return;
    }
    if (helpActive_) {
        helpActive_ = false;
        renderHelp();
        return;
    }
    if (rawKey == kKeyHelp) {
        helpActive_ = true;
        renderHelp();
        return;
    }
    uint32_t key = rawKey;
    if (!screen_->isTextInput()) {
        if (rawKey == 'f' || rawKey == 'F' || rawKey == kKeyUp) key = kKeyUp;
        else if (rawKey == 'x' || rawKey == 'X' || rawKey == kKeyDown) key = kKeyDown;
        else if (rawKey == 'z' || rawKey == 'Z' || rawKey == kKeyLeft) key = kKeyLeft;
        else if (rawKey == 'c' || rawKey == 'C' || rawKey == kKeyRight) key = kKeyRight;
        else if (rawKey == 'h' || rawKey == 'H') {
            helpActive_ = true;
            renderHelp();
            return;
        }
    }
    if (screen_) screen_->onKey(key);
}

void App::onKeyUp(uint32_t rawKey) {
    if (rawKey != kKeyEsc || !escDown_) return;
    escDown_ = false;
    const uint64_t held = nowMs64() - escDownMs_;
    if (held >= 700) {
        requestQuit();
        return;
    }
    if (dialog_.active) {
        dialog_.active = false;
        dialog_.onConfirm = nullptr;
        renderDialog();
        return;
    }
    if (helpActive_) {
        helpActive_ = false;
        renderHelp();
        return;
    }
    if (screen_) screen_->onKey(kKeyEsc);
}

void App::handleTick() {
    syncDeviceState();
    if (screen_) screen_->tick();
    if (!toastMsg_.empty() && static_cast<int32_t>(toastUntil_ - lv_tick_get()) <= 0) {
        toastMsg_.clear();
        renderToast();
    }
}

void App::prepareView(const std::string& view) {
    if (view == "welcome") {
        go(Route{ScreenId::Welcome, 0}, false);
    } else if (view == "home") {
        go(Route{ScreenId::Home, 0}, false);
    } else if (view == "flash") {
        go(Route{ScreenId::Wizard, 0}, false);
    } else if (view == "inputs") {
        go(Route{ScreenId::Wizard, 1}, false);
    } else if (view == "inputs_map") {
        go(Route{ScreenId::Wizard, 1}, false);
        if (screen_) screen_->onKey(kKeyEnter);
    } else if (view == "calibrate") {
        go(Route{ScreenId::Wizard, 2}, false);
    } else if (view == "lights") {
        go(Route{ScreenId::Wizard, 3}, false);
    } else if (view == "modes") {
        go(Route{ScreenId::Wizard, 4}, false);
    } else if (view == "finish") {
        go(Route{ScreenId::Wizard, 5}, false);
    } else if (view == "live") {
        go(Route{ScreenId::LiveTest, 0}, false);
    } else if (view == "settings") {
        go(Route{ScreenId::Settings, 0}, false);
    } else if (view.rfind("settings_", 0) == 0) {
        int g = kGroupGuitar;
        const std::string sub = view.substr(9);
        if (sub == "inputs") g = kGroupInputs;
        else if (sub == "feel") g = kGroupFeel;
        else if (sub == "lights") g = kGroupLights;
        else if (sub == "modes") g = kGroupModes;
        else if (sub == "app") g = kGroupApp;
        go(Route{ScreenId::SettingsDetail, g}, false);
    } else if (view == "guide") {
        go(Route{ScreenId::Guide, 0}, false);
    } else if (view == "advanced") {
        go(Route{ScreenId::Advanced, 0}, false);
    } else if (view == "diagnostics") {
        go(Route{ScreenId::Diagnostics, 0}, false);
    } else if (view == "about") {
        go(Route{ScreenId::About, 0}, false);
    } else if (view == "backups") {
        go(Route{ScreenId::Backups, 0}, false);
    } else if (view == "presets" || view == "presets_target") {
        go(Route{ScreenId::Presets, 0}, false);
    } else if (view == "presets_lights") {
        go(Route{ScreenId::Presets, 1}, false);
    } else if (view == "presets_wiring") {
        go(Route{ScreenId::Presets, 2}, false);
    } else if (view == "textedit") {
        go(Route{ScreenId::TextEdit, 0}, false);
    } else {
        go(Route{ScreenId::Home, 0}, false);
    }
}

void App::handleRawEvent(const SDL_Event& ev) {
#if USE_DESKTOP
    if (ev.type == SDL_QUIT) {
        requestQuit();
        return;
    }
    if (ev.type == SDL_KEYDOWN) {
        if (ev.key.repeat) return;
        const SDL_Keycode sym = ev.key.keysym.sym;
        const bool shift = (SDL_GetModState() & KMOD_SHIFT) != 0;
        uint32_t key = 0;
        if (sym == SDLK_ESCAPE) key = kKeyEsc;
        else if (sym == SDLK_RETURN || sym == SDLK_KP_ENTER) key = kKeyEnter;
        else if (sym == SDLK_UP) key = kKeyUp;
        else if (sym == SDLK_DOWN) key = kKeyDown;
        else if (sym == SDLK_LEFT) key = kKeyLeft;
        else if (sym == SDLK_RIGHT) key = kKeyRight;
        else if (sym == SDLK_BACKSPACE) key = kKeyBackspace;
        else if (sym == SDLK_DELETE) key = kKeyDelete;
        else if (sym == SDLK_TAB) key = kKeyTab;
        else if (sym == SDLK_PRINTSCREEN) key = kKeyPrintScreen;
        else if (sym >= SDLK_a && sym <= SDLK_z) {
            char c = static_cast<char>('a' + (sym - SDLK_a));
            key = static_cast<uint32_t>(shift ? (c - 'a' + 'A') : c);
        } else if (sym >= SDLK_0 && sym <= SDLK_9) {
            const char digit = static_cast<char>('0' + (sym - SDLK_0));
            static const char* shifted = ")!@#$%^&*(";
            key = static_cast<uint32_t>(shift ? shifted[sym - SDLK_0] : digit);
        } else if (sym == SDLK_SPACE) key = ' ';
        else if (sym == SDLK_MINUS) key = static_cast<uint32_t>(shift ? '_' : '-');
        else if (sym == SDLK_EQUALS) key = static_cast<uint32_t>(shift ? '+' : '=');
        else if (sym == SDLK_COMMA) key = static_cast<uint32_t>(shift ? '<' : ',');
        else if (sym == SDLK_PERIOD) key = static_cast<uint32_t>(shift ? '>' : '.');
        else if (sym == SDLK_SLASH) key = static_cast<uint32_t>(shift ? '?' : '/');
        else if (sym == SDLK_QUOTE) key = static_cast<uint32_t>(shift ? '"' : '\'');
        else if (sym == SDLK_SEMICOLON) key = static_cast<uint32_t>(shift ? ':' : ';');
        else if (sym == SDLK_KP_PLUS) key = '+';
        else if (sym == SDLK_KP_MINUS) key = '-';
        else if (sym == SDLK_KP_4) key = '4';
        else if (sym == SDLK_KP_5) key = '5';
        else if (sym == SDLK_KP_6) key = '6';
        else if (sym == SDLK_KP_7) key = '7';
        else if (sym == SDLK_KP_8) key = '8';
        if (key) onKeyDown(key);
    } else if (ev.type == SDL_KEYUP) {
        const SDL_Keycode sym = ev.key.keysym.sym;
        if (sym == SDLK_ESCAPE) onKeyUp(kKeyEsc);
    }
#else
    (void)ev;
#endif
}

int App::run() {
    loadAppSettings(settings_);
    lv_init();
    initDisplay();
    if (!display_) {
        fprintf(stderr, "FretForge: failed to initialize display\n");
        return 1;
    }
    initOverlays();

    const char* demoEnvC = std::getenv("FRETFORGE_DEMO");
    std::string demoEnv = demoEnvC ? demoEnvC : "";
    bool forceDemo = !demoEnv.empty() && demoEnv != "0";
    std::string demoState = "ready";
    if (demoEnv == "ready" || demoEnv == "bootrom" || demoEnv == "disconnected" || demoEnv == "unsupported")
        demoState = demoEnv;
    if (const char* ds = std::getenv("FRETFORGE_DEMO_STATE"); ds && *ds) demoState = ds;

    if (const char* shot = std::getenv("FRETFORGE_SCREENSHOT"); shot && *shot) {
        screenshotMode_ = true;
        screenshotPath_ = shot;
        forceDemo = true;
    }

#if !USE_DESKTOP
    signal(SIGINT, sigHandler);
    signal(SIGTERM, sigHandler);
    evdev_ = std::make_unique<EvdevInput>();
    std::string ierr;
    if (evdev_->open(&ierr)) appendLog("input: opened " + evdev_->path());
    else appendLog("input: open failed: " + ierr);
#endif

    device_ = std::make_unique<DeviceService>();
    device_->start(forceDemo, demoState);
    if (const char* press = std::getenv("FRETFORGE_DEMO_PRESS"); press && *press) {
        std::vector<std::string> names;
        splitComma(press, names);
        device_->demoSetPressed(names);
    }
    if (const char* tilt = std::getenv("FRETFORGE_DEMO_TILT"); tilt && *tilt && std::string(tilt) != "0") {
        device_->demoSetTilted(true);
    }

    // wait briefly for the initial device state
    for (int i = 0; i < 80; i++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        syncDeviceState();
        if (snap_.state == DeviceState::Ready && snap_.has_config) break;
        if (snap_.state == DeviceState::BootromDetected || snap_.state == DeviceState::Disconnected ||
            snap_.state == DeviceState::UnsupportedOfficial)
            break;
    }

    const char* viewEnv = std::getenv("FRETFORGE_VIEW");
    if (viewEnv && *viewEnv) {
        prepareView(viewEnv);
    } else if (!settings_.firstRunDone && !forceDemo) {
        current_ = Route{ScreenId::Welcome, 0};
        buildScreen();
    } else {
        current_ = Route{ScreenId::Home, 0};
        buildScreen();
    }
    if (!screen_) {
        current_ = Route{ScreenId::Home, 0};
        buildScreen();
    }

    if (screenshotMode_) {
        for (int i = 0; i < 25; i++) {
            handleTick();
            lv_timer_handler();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        lv_refr_now(display_);
        std::string err;
        if (!captureScreenPng(screenshotPath_, &err)) {
            fprintf(stderr, "FretForge screenshot failed: %s\n", err.c_str());
            return 1;
        }
        if (device_) device_->stop();
        return 0;
    }

    uint64_t lastTickAt = 0;
    while (!quitRequested_) {
#if !USE_DESKTOP
        if (gSignal) break;
        if (evdev_) {
            if (!evdev_->isOpen()) {
                static uint64_t lastInputRetry = 0;
                const uint64_t nowMs = nowMs64();
                if (nowMs - lastInputRetry >= 1000) {
                    lastInputRetry = nowMs;
                    std::string retryErr;
                    if (evdev_->open(&retryErr)) appendLog("input: opened " + evdev_->path());
                }
            }
            std::vector<InputEvent> events;
            evdev_->poll(events);
            for (const auto& e : events) {
                if (e.pressed) onKeyDown(e.key);
                else onKeyUp(e.key);
            }
        }
#else
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) handleRawEvent(ev);
#endif
        const uint64_t now = nowMs64();
        if (now - lastTickAt >= 25) {
            lastTickAt = now;
            handleTick();
        }
        lv_timer_handler();
#if USE_DESKTOP
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
#else
        usleep(5000);
#endif
    }
    if (device_) device_->stop();
    return 0;
}

} // namespace ff
