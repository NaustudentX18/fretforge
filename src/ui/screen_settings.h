#pragma once
#include "app/app.h"
#include "keys.h"
#include "theme.h"

#include <functional>
#include <string>
#include <vector>

namespace ff {

class SettingsScreen : public Screen {
public:
    explicit SettingsScreen(App& app) : Screen(app) {}
    void build() override;
    void onKey(uint32_t key) override;
    std::string helpText() const override;

private:
    void openGroup(int g);
    int focus_ = 0;
};

class SettingsDetailScreen : public Screen {
public:
    SettingsDetailScreen(App& app, int group);
    ~SettingsDetailScreen() override { delete list_; }
    void build() override;
    void tick() override;
    void onKey(uint32_t key) override;
    std::string helpText() const override;

private:
    enum class Kind { Info, Adjust, Action, Toggle, Cycle, TextEdit };
    struct Item {
        std::string label;
        std::string desc;
        Kind kind = Kind::Info;
        std::function<std::string()> value;
        std::function<void(int)> adjust;
        std::function<void()> action;
        bool chevron = false;
    };

    void buildGuitar();
    void buildInputs();
    void buildFeel();
    void buildLights();
    void buildModes();
    void buildApp();
    void addItem(Item it);
    void refresh();
    void updateDesc();

    int group_ = 0;
    int focus_ = 0;
    std::vector<Item> items_;
    ui::MenuList* list_ = nullptr;
    lv_obj_t* descLbl_ = nullptr;
    DeviceState lastState_ = DeviceState::Disconnected;
};

} // namespace ff
