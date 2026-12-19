#pragma once
#include <cstdint>

namespace ff {
// Semantic key codes: printable ASCII uses its own value; special keys start at 0x100.
enum KeyCode : uint32_t {
    kKeyEsc = 0x100,
    kKeyEnter,
    kKeyUp,
    kKeyDown,
    kKeyLeft,
    kKeyRight,
    kKeyBackspace,
    kKeyDelete,
    kKeyTab,
    kKeyHelp,
    kKeyPrintScreen,
};
} // namespace ff
