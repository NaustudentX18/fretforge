#include "theme.h"

#include <algorithm>

namespace ui {

lv_color_t bg() { return lv_color_hex(0x0B0F17); }
lv_color_t bar() { return lv_color_hex(0x0E1522); }
lv_color_t surface() { return lv_color_hex(0x141C29); }
lv_color_t surface2() { return lv_color_hex(0x1D2839); }
lv_color_t border() { return lv_color_hex(0x2B3A52); }
lv_color_t text() { return lv_color_hex(0xF3F6FB); }
lv_color_t muted() { return lv_color_hex(0x9AA8BD); }
lv_color_t accent() { return lv_color_hex(0x3DE0A5); }
lv_color_t accentDim() { return lv_color_hex(0x1E7A5C); }
lv_color_t violet() { return lv_color_hex(0x8B7CFF); }
lv_color_t warning() { return lv_color_hex(0xFFB224); }
lv_color_t danger() { return lv_color_hex(0xFF5C5C); }

lv_color_t fretColor(int idx) {
    switch (idx) {
        case 0: return lv_color_hex(0x2FB84D);
        case 1: return lv_color_hex(0xE5484D);
        case 2: return lv_color_hex(0xE8B100);
        case 3: return lv_color_hex(0x3D7BF0);
        case 4: return lv_color_hex(0xF0821E);
        default: return accent();
    }
}

lv_color_t dimColor(lv_color_t c, int percentOnDark) {
    return lv_color_mix(c, bg(), static_cast<uint8_t>(std::max(0, std::min(100, percentOnDark))));
}

const lv_font_t* f10() { return &lv_font_montserrat_10; }
const lv_font_t* f12() { return &lv_font_montserrat_12; }
const lv_font_t* f14() { return &lv_font_montserrat_14; }
const lv_font_t* f16() { return &lv_font_montserrat_16; }

lv_obj_t* box(lv_obj_t* parent, int x, int y, int w, int h, lv_color_t color, int radius, bool borderOn,
              lv_color_t borderColor) {
    lv_obj_t* o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_set_style_bg_color(o, color, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    if (borderOn) {
        lv_obj_set_style_border_width(o, 1, 0);
        lv_obj_set_style_border_color(o, borderColor, 0);
        lv_obj_set_style_border_opa(o, LV_OPA_COVER, 0);
    }
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
    return o;
}

lv_obj_t* label(lv_obj_t* parent, const std::string& txt, int x, int y, int w, const lv_font_t* font,
                lv_color_t color, lv_text_align_t align) {
    lv_obj_t* l = lv_label_create(parent);
    lv_obj_remove_style_all(l);
    lv_label_set_text(l, txt.c_str());
    lv_obj_set_pos(l, x, y);
    if (w > 0) {
        lv_obj_set_width(l, w);
        lv_label_set_long_mode(l, LV_LABEL_LONG_CLIP);
    }
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color, 0);
    lv_obj_set_style_text_align(l, align, 0);
    return l;
}

void setText(lv_obj_t* lbl, const std::string& txt) {
    if (lbl) lv_label_set_text(lbl, txt.c_str());
}

lv_obj_t* button(lv_obj_t* parent, int x, int y, int w, int h, const std::string& caption, bool focused,
                 bool disabled, lv_color_t tone) {
    lv_obj_t* b = box(parent, x, y, w, h, focused ? surface2() : surface(), 6, true,
                      focused ? tone : border());
    if (focused && !disabled) lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_t* l = label(b, caption, 0, std::max(1, (h - 14) / 2), w, f12(),
                        disabled ? muted() : (focused ? text() : muted()), LV_TEXT_ALIGN_CENTER);
    (void)l;
    return b;
}

void wrapLabel(lv_obj_t* lbl, int lineSpace) {
    if (!lbl) return;
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_line_space(lbl, lineSpace, 0);
}

void styleFocus(lv_obj_t* obj, bool focused) {
    if (!obj) return;
    if (focused) {
        lv_obj_set_style_bg_color(obj, surface2(), 0);
        lv_obj_set_style_border_width(obj, 1, 0);
        lv_obj_set_style_border_color(obj, accent(), 0);
        lv_obj_set_style_border_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_border_side(obj, LV_BORDER_SIDE_LEFT, 0);
        lv_obj_set_style_border_width(obj, 2, 0);
    } else {
        lv_obj_set_style_bg_color(obj, surface(), 0);
        lv_obj_set_style_border_width(obj, 1, 0);
        lv_obj_set_style_border_color(obj, border(), 0);
        lv_obj_set_style_border_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_border_side(obj, LV_BORDER_SIDE_FULL, 0);
        lv_obj_set_style_border_width(obj, 1, 0);
    }
}

lv_obj_t* drawTitleBar(lv_obj_t* parent, const std::string& title, const std::string& badge, bool back,
                       const std::string& badgeColorId) {
    lv_obj_t* barObj = box(parent, 0, 0, kW, kTitleH, bar());
    lv_obj_t* bottomLine = box(parent, 0, kTitleH - 1, kW, 1, border());
    (void)bottomLine;
    if (back) {
        label(barObj, "<", 4, 1, 12, f12(), accent(), LV_TEXT_ALIGN_LEFT);
    }
    lv_obj_t* t = label(barObj, title, back ? 15 : 6, 2, 210, f14(), text(), LV_TEXT_ALIGN_LEFT);
    (void)t;
    lv_obj_t* b = nullptr;
    if (!badge.empty()) {
        lv_color_t col = muted();
        if (badgeColorId == "ok") col = accent();
        else if (badgeColorId == "warn") col = warning();
        else if (badgeColorId == "danger") col = danger();
        else if (badgeColorId == "violet") col = violet();
        const int bw = static_cast<int>(badge.size()) * 6 + 14;
        lv_obj_t* pill = box(barObj, kW - bw - 5, 2, bw, 16, surface(), 4, true, border());
        b = label(pill, badge, 0, 2, bw, f10(), col, LV_TEXT_ALIGN_CENTER);
        (void)b;
    }
    return b;
}

void drawHintBar(lv_obj_t* parent, const std::vector<Hint>& hints) {
    lv_obj_t* barObj = box(parent, 0, kHintY, kW, kHintH, bar());
    box(parent, 0, kHintY, kW, 1, border());
    int x = 4;
    for (const auto& h : hints) {
        if (h.key.empty()) continue;
        const int kw = static_cast<int>(h.key.size()) * 6 + 7;
        const int aw = static_cast<int>(h.action.size()) * 6;
        if (x + kw + 3 + aw > kW - 2) break;
        lv_obj_t* cap = box(barObj, x, 3, kw, 14, surface2(), 3, true, border());
        label(cap, h.key, 0, 2, kw, f10(), accent(), LV_TEXT_ALIGN_CENTER);
        x += kw + 3;
        label(barObj, h.action, x, 4, aw + 2, f10(), muted(), LV_TEXT_ALIGN_LEFT);
        x += aw + 8;
    }
}

// ---------------------------------------------------------------- MenuList

MenuList::MenuList(lv_obj_t* parent, int x, int y, int w, int h) : parent_(parent), x_(x), y_(y), w_(w), h_(h) {
    container_ = lv_obj_create(parent_);
    lv_obj_remove_style_all(container_);
    lv_obj_set_pos(container_, x_, y_);
    lv_obj_set_size(container_, w_, h_);
    lv_obj_clear_flag(container_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(container_, LV_OBJ_FLAG_CLICKABLE);
}

MenuList::~MenuList() = default;

void MenuList::setRows(std::vector<MenuRow> rows) {
    rows_ = std::move(rows);
    if (focus_ >= static_cast<int>(rows_.size())) focus_ = std::max(0, static_cast<int>(rows_.size()) - 1);
    redraw();
}

void MenuList::setFocus(int idx) {
    if (rows_.empty()) { focus_ = 0; return; }
    focus_ = std::max(0, std::min(static_cast<int>(rows_.size()) - 1, idx));
    redraw();
}

void MenuList::move(int delta) {
    if (rows_.empty()) return;
    int nf = focus_ + delta;
    while (nf < 0) nf = static_cast<int>(rows_.size()) - 1; // wrap? no: clamp
    nf = std::max(0, std::min(static_cast<int>(rows_.size()) - 1, nf));
    if (nf != focus_) {
        focus_ = nf;
        redraw();
        if (onRowChanged) onRowChanged();
    }
}

void MenuList::redraw() {
    if (!container_) return;
    lv_obj_clean(container_);
    rowObjs_.clear();
    const int visible = std::max(1, h_ / rowH_);
    if (focus_ < top_) top_ = focus_;
    if (focus_ >= top_ + visible) top_ = focus_ - visible + 1;
    top_ = std::max(0, std::min(top_, std::max(0, static_cast<int>(rows_.size()) - visible)));
    const int count = static_cast<int>(rows_.size());
    for (int i = top_; i < count && i < top_ + visible; i++) {
        const int y = (i - top_) * rowH_;
        const MenuRow& r = rows_[i];
        lv_obj_t* row = lv_obj_create(container_);
        lv_obj_remove_style_all(row);
        lv_obj_set_pos(row, 0, y);
        lv_obj_set_size(row, w_, rowH_ - 2);
        lv_obj_set_style_radius(row, 4, 0);
        lv_obj_set_style_bg_color(row, surface(), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);
        const bool focused = (i == focus_);
        styleFocus(row, focused);
        const int labelW = (r.value.empty() && !r.chevron) ? w_ - 16 : w_ - 96;
        lv_obj_t* lab = label(row, r.label, 8, 4, labelW, f12(), r.disabled ? muted() : (focused ? text() : text()));
        if (r.danger && focused) lv_obj_set_style_text_color(lab, danger(), 0);
        if (r.disabled) lv_obj_set_style_text_color(lab, muted(), 0);
        if (!r.value.empty()) {
            lv_obj_t* val = label(row, r.value, w_ - 122, 4, 112, f10(), focused ? accent() : muted(),
                                  LV_TEXT_ALIGN_RIGHT);
            (void)val;
        } else if (r.chevron) {
            label(row, ">", w_ - 14, 3, 10, f12(), focused ? accent() : muted(), LV_TEXT_ALIGN_RIGHT);
        }
        rowObjs_.push_back(row);
    }
    if (count > visible) {
        const int barH = std::max(6, h_ * visible / count);
        const int barY = top_ * (h_ - barH) / std::max(1, count - visible);
        box(container_, w_ - 2, barY, 2, barH, accentDim(), 1);
    }
}

} // namespace ui
