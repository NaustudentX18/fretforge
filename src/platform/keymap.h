#pragma once
#include "keys.h"

#include <cstdint>

namespace ff {

// Translate a Linux evdev keycode (as emitted by the Cardputer Zero
// tca8418_keypad_m5stack keymap, or a standard USB keyboard) into an
// application key. Returns 0 for unmapped/modifier keys.
uint32_t mapEvdevKey(uint16_t code, bool shift, bool capsLock);

// Apply US-shift to an unshifted printable character (custom tca8418 symbol
// codes already carry their final symbol and should not be passed here).
uint32_t shiftPrintable(uint32_t ch);

} // namespace ff
