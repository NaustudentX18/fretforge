#pragma once
#include "lvgl.h"

#include <functional>
#include <string>
#include <vector>

namespace ui {

constexpr int kW = 320;
constexpr int kH = 170;
constexpr int kTitleH = 20;
constexpr int kHintH = 20;
constexpr int kContentY = kTitleH;
constexpr int kContentH = kH - kTitleH - kHintH;
constexpr int kHintY = kH - kHintH;

lv_color_t bg();
lv_color_t bar();
lv_color_t surface();
lv_color_t surface2();
lv_color_t border();
lv_color_t text();
lv_color_t muted();
lv_color_t accent();
lv_color_t accentDim();
lv_color_t violet();
lv_color_t warning();
lv_color_t danger();
lv_color_t fretColor(int idx);
lv_color_t dimColor(lv_color_t c, int percentOnDark = 35);

const lv_font_t* f10();
const lv_font_t* f12();
const lv_font_t* f14();
const lv_font_t* f16();

struct Hint {
    std::string key;
    std::string action;
};

lv_obj_t* box(lv_obj_t* parent, int x, int y, int w, int h, lv_color_t color, int radius = 5,
              bool borderOn = false, lv_color_t borderColor = border());
lv_obj_t* label(lv_obj_t* parent, const std::string& txt, int x, int y, int w, const lv_font_t* font,
                lv_color_t color, lv_text_align_t align = LV_TEXT_ALIGN_LEFT);
void setText(lv_obj_t* lbl, const std::string& txt);
void styleFocus(lv_obj_t* obj, bool focused);

lv_obj_t* button(lv_obj_t* parent, int x, int y, int w, int h, const std::string& text, bool focused,
                 bool disabled = false, lv_color_t tone = accent());
void wrapLabel(lv_obj_t* lbl, int lineSpace = 2);

// Draw the standard 20px title bar. Returns the right status label (or nullptr).
lv_obj_t* drawTitleBar(lv_obj_t* parent, const std::string& title, const std::string& badge = "",
                       bool back = true, const std::string& badgeColorId = "");
void drawHintBar(lv_obj_t* parent, const std::vector<Hint>& hints);

// A reusable vertical menu list with focus highlight and scroll window.
struct MenuRow {
    std::string label;
    std::string value;
    std::string sub;
    bool chevron = false;
    bool danger = false;
    bool disabled = false;
};

class MenuList {
public:
    MenuList(lv_obj_t* parent, int x, int y, int w, int h);
    ~MenuList();
    void setRows(std::vector<MenuRow> rows);
    void setFocus(int idx);
    int focus() const { return focus_; }
    void move(int delta);
    void redraw();
    int count() const { return static_cast<int>(rows_.size()); }
    const MenuRow* row(int i) const { return i >= 0 && i < static_cast<int>(rows_.size()) ? &rows_[i] : nullptr; }
    std::function<void()> onRowChanged; // optional hook

private:
    lv_obj_t* parent_ = nullptr;
    lv_obj_t* container_ = nullptr;
    int x_, y_, w_, h_;
    int rowH_ = 23;
    int focus_ = 0;
    int top_ = 0;
    std::vector<MenuRow> rows_;
    std::vector<lv_obj_t*> rowObjs_;
};

} // namespace ui
