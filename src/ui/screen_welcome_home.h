#pragma once
#include "app/app.h"
#include "theme.h"

#include <string>

namespace ff {

class WelcomeScreen : public Screen {
public:
    explicit WelcomeScreen(App& app) : Screen(app) {}
    void build() override;
    void onKey(uint32_t key) override;
    std::string helpText() const override;
private:
    int page_ = 0;
};

class HomeScreen : public Screen {
public:
    explicit HomeScreen(App& app) : Screen(app) {}
    ~HomeScreen() override { delete list_; }
    void build() override;
    void tick() override;
    void onKey(uint32_t key) override;
    std::string helpText() const override;
private:
    void openRow(int idx);
    int focus_ = 0;
    ui::MenuList* list_ = nullptr;
    lv_obj_t* heroTitle_ = nullptr;
    lv_obj_t* heroSub_ = nullptr;
    lv_obj_t* heroMeta_ = nullptr;
    lv_obj_t* badgeLbl_ = nullptr;
    lv_obj_t* progressFill_ = nullptr;
    int progressW_ = 0;
    DeviceState lastState_ = DeviceState::Disconnected;
    uint32_t lastSerial_ = 999999;
    std::string lastFingerprint_;
};

} // namespace ff
