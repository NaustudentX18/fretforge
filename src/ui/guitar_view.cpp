#include "guitar_view.h"

#include "theme.h"

#include <algorithm>
#include <string>

namespace ui {
namespace {
const char* kFretLetters[5] = {"G", "R", "Y", "B", "O"};

void setPressedStyle(lv_obj_t* obj, lv_color_t base, bool pressed, int inactivePercent = 26) {
    lv_obj_set_style_bg_color(obj, pressed ? base : dimColor(base, inactivePercent), 0);
    lv_obj_set_style_border_color(obj, pressed ? base : border(), 0);
    lv_obj_set_style_border_width(obj, pressed ? 1 : 1, 0);
    lv_obj_set_style_border_opa(obj, pressed ? LV_OPA_COVER : LV_OPA_COVER, 0);
}
} // namespace

void GuitarView::build(lv_obj_t* parent, int x, int y, int w, int h, bool colorBlindLabels) {
    w_ = w; h_ = h; colorBlind_ = colorBlindLabels;
    root_ = box(parent, x, y, w, h, surface(), 6, true, border());
    const int pad = 4;
    const int colW = (w - pad * 2) / 5;
    const int barH = std::max(32, static_cast<int>(h * 0.38));
    for (int i = 0; i < 5; i++) {
        lv_obj_t* bar = lv_obj_create(root_);
        lv_obj_remove_style_all(bar);
        lv_obj_set_pos(bar, pad + i * colW, pad);
        lv_obj_set_size(bar, colW - 3, barH);
        lv_obj_set_style_radius(bar, 4, 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(bar, 1, 0);
        lv_obj_set_style_border_opa(bar, LV_OPA_COVER, 0);
        lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
        frets_[i] = bar;
        const std::string letter = colorBlindLabels ? kFretLetters[i] : "";
        lv_obj_t* l = label(bar, letter, 0, barH - 17, colW - 3, f12(), text(), LV_TEXT_ALIGN_CENTER);
        fretLabels_[i] = l;
    }
    const int y2 = pad + barH + 5;
    const int half = (w - pad * 2 - 4) / 2;
    const int ctlH = 21;
    strumUp_ = box(root_, pad, y2, half, ctlH, surface2(), 4, true);
    strumDown_ = box(root_, pad + half + 4, y2, half, ctlH, surface2(), 4, true);
    label(strumUp_, "STRUM UP", 0, 5, half, f10(), muted(), LV_TEXT_ALIGN_CENTER);
    label(strumDown_, "STRUM DOWN", 0, 5, half, f10(), muted(), LV_TEXT_ALIGN_CENTER);

    const int y3 = y2 + ctlH + 4;
    const int smallW = (w - pad * 2 - 4) / 2;
    star_ = box(root_, pad, y3, smallW, ctlH, surface2(), 4, true);
    plus_ = box(root_, pad + smallW + 4, y3, smallW, ctlH, surface2(), 4, true);
    label(star_, "STAR - SEL", 0, 5, smallW, f10(), muted(), LV_TEXT_ALIGN_CENTER);
    label(plus_, "PLUS - START", 0, 5, smallW, f10(), muted(), LV_TEXT_ALIGN_CENTER);

    const int y4 = y3 + ctlH + 5;
    const int lblW = 78;
    tiltLabel_ = label(root_, "TILT off", pad, y4 + 1, lblW, f10(), muted(), LV_TEXT_ALIGN_LEFT);
    tiltTrackW_ = std::max(10, w - pad * 2 - lblW - 4);
    tiltTrack_ = box(root_, pad + lblW + 4, y4 + 5, tiltTrackW_, 6, surface2(), 3, true, border());
    tiltFill_ = box(tiltTrack_, 0, 0, 0, 6, dimColor(accent(), 50), 3);
}

void GuitarView::update(const ff::MainConfig& cfg, const ff::StatusSnapshot* st) {
    if (!root_) return;
    const bool live = st && st->valid;
    for (int i = 0; i < 5; i++) {
        const uint8_t pin = cfg.pin(i);
        const bool pressed = live && pin < ff::kNumDigitalPins && ff::pinPressed(*st, pin);
        setPressedStyle(frets_[i], fretColor(i), pressed);
        if (fretLabels_[i]) {
            lv_obj_set_style_text_color(fretLabels_[i], text(), 0);
        }
    }
    auto ctlPressed = [&](int func) {
        const uint8_t pin = cfg.pin(func);
        return live && pin < ff::kNumDigitalPins && ff::pinPressed(*st, pin);
    };
    setPressedStyle(strumUp_, accent(), ctlPressed(ff::kStrumUp), 55);
    setPressedStyle(strumDown_, accent(), ctlPressed(ff::kStrumDown), 55);
    setPressedStyle(star_, violet(), ctlPressed(ff::kStar), 55);
    setPressedStyle(plus_, violet(), ctlPressed(ff::kPlus), 55);

    const auto ts = cfg.tiltSensor(0);
    if (ts.src == ff::kPinNone) {
        setText(tiltLabel_, "TILT off");
        lv_obj_set_style_text_color(tiltLabel_, muted(), 0);
        lv_obj_set_width(tiltFill_, 0);
        return;
    }
    const int pct = live ? ff::tiltValuePercent(*st, ts.src, ts.invert, ts.min, ts.max) : -1;
    if (pct < 0) {
        setText(tiltLabel_, "TILT --");
        lv_obj_set_style_text_color(tiltLabel_, warning(), 0);
        lv_obj_set_width(tiltFill_, 0);
        return;
    }
    const bool active = pct >= ts.threshold;
    setText(tiltLabel_, "TILT " + std::to_string(pct) + "%");
    lv_obj_set_style_text_color(tiltLabel_, active ? accent() : muted(), 0);
    const int fillW = tiltTrackW_ * std::min(100, pct) / 100;
    lv_obj_set_width(tiltFill_, fillW);
    lv_obj_set_style_bg_color(tiltFill_, active ? accent() : dimColor(violet(), 65), 0);
}

} // namespace ui
