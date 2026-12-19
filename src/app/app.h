#pragma once
#include "device_service.h"
#include "protocol.h"
#include "storage.h"
#include "theme.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

struct SDL_Window;
struct SDL_Renderer;
struct SDL_Texture;
union SDL_Event;

namespace ff {

class App;
class EvdevInput;

enum class ScreenId {
    Welcome,
    Home,
    Wizard,
    LiveTest,
    Settings,
    SettingsDetail,
    TextEdit,
    Backups,
    Presets,
    Guide,
    Advanced,
    Diagnostics,
    About,
};

struct Route {
    ScreenId id = ScreenId::Home;
    int arg = 0;
};

enum SettingsGroup {
    kGroupGuitar = 0,
    kGroupInputs,
    kGroupFeel,
    kGroupLights,
    kGroupModes,
    kGroupApp,
    kGroupCount,
};

const char* groupName(int g);

class Screen {
public:
    explicit Screen(App& app) : app_(app) {}
    virtual ~Screen() = default;
    virtual void build() = 0;
    virtual void tick() {}
    virtual void onKey(uint32_t key) = 0;
    virtual bool isTextInput() const { return false; }
    virtual std::string helpText() const { return ""; }
    lv_obj_t* view_ = nullptr;
protected:
    App& app_;
};

class App {
public:
    App();
    ~App();
    int run();
    void requestQuit() { quitRequested_ = true; }

    // shared state
    const DeviceSnapshot& snap() const { return snap_; }
    const AppSettings& settings() const { return settings_; }
    AppSettings& settingsMut() { return settings_; }
    MainConfig& cfg() { return cfg_; }
    ExtConfig& ext() { return ext_; }
    bool haveConfig() const { return cfgLoaded_; }
    DeviceService& device() { return *device_; }
    int wizardStep() const { return wizardStep_; }
    bool advancedUnlocked() const { return settings_.showAdvanced; }

    // actions
    void applyConfig(bool save = true, bool toastOnSave = true);
    void startFlash();
    void showDialog(const std::string& title, const std::string& message, const std::string& confirmLabel,
                    std::function<void()> onConfirm);
    void toast(const std::string& msg, bool error = false);
    void go(Route r, bool push = true);
    void back();
    void rebuild();
    void setWizardStep(int s);
    void saveSettings();
    void openWizardFromHome();
    int nextSetupStep() const;
    std::string firmwarePath() const;
    std::string firmwareId() const { return firmwareId_; }
    void setFirmwareId(const std::string& id, bool userChosen = true);
    std::string inputPath() const;
    std::string boardString() const;
    std::string firmwareVersionString() const;

    // input entry
    void onKeyDown(uint32_t rawKey);
    void onKeyUp(uint32_t rawKey);
    void handleTick();

    // screenshot/debug
    void prepareView(const std::string& view);

private:
    void initDisplay();
    void initOverlays();
    void buildScreen();
    void syncDeviceState();
    void renderDialog();
    void renderHelp();
    void renderToast();
    void dialogKey(uint32_t key);
    void toastOn(const std::string& msg, bool error = false);
    void takeScreenshot();
    void handleRawEvent(const SDL_Event& ev);

    std::unique_ptr<DeviceService> device_;
    DeviceSnapshot snap_;
    MainConfig cfg_;
    ExtConfig ext_;
    bool cfgLoaded_ = false;
    uint64_t cfgSeq_ = 0;
    AppSettings settings_;
    Route current_;
    std::vector<Route> backStack_;
    std::unique_ptr<Screen> screen_;
    int wizardStep_ = 0;
    int wizardEntryStep_ = 0;
    std::string firmwareId_ = "pico2";
    bool firmwareUserChosen_ = false;

    // modal state
    struct DialogState {
        bool active = false;
        std::string title, message, confirmLabel;
        int focus = 0; // 0 cancel, 1 confirm
        std::function<void()> onConfirm;
    } dialog_;
    bool helpActive_ = false;
    std::string toastMsg_;
    bool toastError_ = false;
    uint32_t toastUntil_ = 0;

    // display/input
    lv_display_t* display_ = nullptr;
    lv_obj_t* screenHost_ = nullptr;
    lv_obj_t* dialogRoot_ = nullptr;
    lv_obj_t* helpRoot_ = nullptr;
    lv_obj_t* toastRoot_ = nullptr;
    std::unique_ptr<EvdevInput> evdev_;
    bool escDown_ = false;
    uint64_t escDownMs_ = 0;
    bool quitRequested_ = false;
    bool screenshotMode_ = false;
    std::string screenshotPath_;
    uint32_t lastTickMs_ = 0;
#if USE_DESKTOP
    SDL_Window* sdlWindow_ = nullptr;
    SDL_Renderer* sdlRenderer_ = nullptr;
    SDL_Texture* sdlTexture_ = nullptr;
    std::vector<uint8_t> drawBuf_;
#endif
};

} // namespace ff
