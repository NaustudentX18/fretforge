// FretForge - one-tap presets for USB target, LED look and DIY wiring.
// Pure C++17 (no LVGL/USB); host-testable.
#pragma once

#include "protocol.h"

#include <vector>

namespace ff {

// ---------------------------------------------------------------- target / USB mode
struct TargetPreset {
    const char* id;
    const char* name;
    const char* desc;
    uint8_t usbMode;
    uint8_t xinputType; // XI_GUITAR_HERO (0) or XI_ROCK_BAND (1)
    bool starDpadLeft;
};

const std::vector<TargetPreset>& targetPresets();
void applyTargetPreset(MainConfig& c, const TargetPreset& p);

// ---------------------------------------------------------------- lights
struct LightPreset {
    const char* id;
    const char* name;
    const char* desc;
    uint8_t fretColor[5][3];
    uint8_t starColor[3];
    uint8_t starAnim; // STAR_*
    uint8_t brightness; // 0..255
    uint8_t fretIdle;   // IDLE_*
    uint8_t fretPress;  // PRESS_*
    uint8_t strumIdle;
    uint8_t strumPress;
    uint8_t level;      // idle level 0..100
    uint8_t speed;      // 1..10
    uint8_t fade;       // 1..10
    bool starFlash;
};

const std::vector<LightPreset>& lightPresets();
void applyLightPreset(MainConfig& c, const LightPreset& p);

// ---------------------------------------------------------------- wiring
struct WiringPreset {
    const char* id;
    const char* name;
    const char* desc;
};

const std::vector<WiringPreset>& wiringPresets();
void applyWiringPreset(MainConfig& c, ExtConfig& e, const WiringPreset& p);

} // namespace ff
