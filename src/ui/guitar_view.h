#pragma once
#include "protocol.h"
#include "lvgl.h"

namespace ui {

class GuitarView {
public:
    void build(lv_obj_t* parent, int x, int y, int w, int h, bool colorBlindLabels);
    void update(const ff::MainConfig& cfg, const ff::StatusSnapshot* st);
    lv_obj_t* root() const { return root_; }

private:
    lv_obj_t* root_ = nullptr;
    lv_obj_t* frets_[5] = {};
    lv_obj_t* fretLabels_[5] = {};
    lv_obj_t* strumUp_ = nullptr;
    lv_obj_t* strumDown_ = nullptr;
    lv_obj_t* star_ = nullptr;
    lv_obj_t* plus_ = nullptr;
    lv_obj_t* tiltTrack_ = nullptr;
    lv_obj_t* tiltFill_ = nullptr;
    lv_obj_t* tiltLabel_ = nullptr;
    int w_ = 0, h_ = 0;
    int tiltTrackW_ = 0;
    bool colorBlind_ = true;
};

} // namespace ui
