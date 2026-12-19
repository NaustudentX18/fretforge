#pragma once
#include "app/app.h"
#include "keys.h"
#include "theme.h"
#include "guitar_view.h"

namespace ff {

class LiveTestScreen : public Screen {
public:
    explicit LiveTestScreen(App& app) : Screen(app) {}
    void build() override;
    void tick() override;
    void onKey(uint32_t key) override;
    std::string helpText() const override;

private:
    ui::GuitarView guitar_;
    lv_obj_t* modeLbl_ = nullptr;
    lv_obj_t* heldLbl_ = nullptr;
    lv_obj_t* tiltLbl_ = nullptr;
    lv_obj_t* accelLbl_ = nullptr;
    DeviceState lastState_ = DeviceState::Disconnected;
};

} // namespace ff
