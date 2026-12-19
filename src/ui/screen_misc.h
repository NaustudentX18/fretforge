#pragma once
#include "app/app.h"
#include "keys.h"
#include "theme.h"

#include <functional>
#include <string>
#include <vector>

namespace ff {

class TextEditScreen : public Screen {
public:
    TextEditScreen(App& app, int field);
    void build() override;
    void onKey(uint32_t key) override;
    bool isTextInput() const override { return true; }
    std::string helpText() const override;
private:
    void updateText();
    int field_ = 0;
    std::string buf_;
    lv_obj_t* valueLbl_ = nullptr;
    lv_obj_t* countLbl_ = nullptr;
};

class BackupsScreen : public Screen {
public:
    explicit BackupsScreen(App& app) : Screen(app) {}
    ~BackupsScreen() override { delete list_; }
    void build() override;
    void onKey(uint32_t key) override;
    std::string helpText() const override;
private:
    void saveNow();
    void refresh();
    std::vector<BackupInfo> backups_;
    ui::MenuList* list_ = nullptr;
    lv_obj_t* descLbl_ = nullptr;
    int focus_ = 0;
};

class GuideScreen : public Screen {
public:
    explicit GuideScreen(App& app) : Screen(app) {}
    void build() override;
    void onKey(uint32_t key) override;
    std::string helpText() const override;
private:
    int page_ = 0;
};

class AdvancedScreen : public Screen {
public:
    explicit AdvancedScreen(App& app) : Screen(app) {}
    ~AdvancedScreen() override { delete list_; }
    void build() override;
    void onKey(uint32_t key) override;
    std::string helpText() const override;
private:
    struct Row {
        std::string label;
        std::string value;
        std::string desc;
        bool chevron = false;
        bool disabled = false;
        std::function<void()> action;
    };
    void refresh();
    void updateDesc();
    std::vector<Row> rows_;
    ui::MenuList* list_ = nullptr;
    lv_obj_t* descLbl_ = nullptr;
    int focus_ = 0;
};

class DiagnosticsScreen : public Screen {
public:
    explicit DiagnosticsScreen(App& app) : Screen(app) {}
    void build() override;
    void tick() override;
    void onKey(uint32_t key) override;
    std::string helpText() const override;
private:
    void updateBody();
    int page_ = 0;
    lv_obj_t* body_ = nullptr;
};

class AboutScreen : public Screen {
public:
    explicit AboutScreen(App& app) : Screen(app) {}
    void build() override;
    void onKey(uint32_t key) override;
    std::string helpText() const override;
};

} // namespace ff
