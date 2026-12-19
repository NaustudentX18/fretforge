#pragma once
#include "app/app.h"
#include "keys.h"
#include "theme.h"

#include <string>
#include <vector>

namespace ff {

// One-tap presets: USB target, LED look, and DIY wiring.
// arg: 0 = target/USB mode presets, 1 = light presets, 2 = wiring presets.
class PresetsScreen : public Screen {
public:
    PresetsScreen(App& app, int kind);
    ~PresetsScreen() override { delete list_; }
    void build() override;
    void onKey(uint32_t key) override;
    std::string helpText() const override;

private:
    struct Row {
        std::string name;
        std::string desc;
        std::string value;
    };
    void collect();
    void apply(int idx);

    int kind_ = 0;
    int focus_ = 0;
    std::vector<Row> rows_;
    ui::MenuList* list_ = nullptr;
    lv_obj_t* descLbl_ = nullptr;
};

} // namespace ff
