#include "keymap.h"

#include <linux/input-event-codes.h>

namespace ff {

uint32_t shiftPrintable(uint32_t ch) {
    if (ch >= 'a' && ch <= 'z') return ch - 'a' + 'A';
    switch (ch) {
        case '`': return '~';
        case '1': return '!';
        case '2': return '@';
        case '3': return '#';
        case '4': return '$';
        case '5': return '%';
        case '6': return '^';
        case '7': return '&';
        case '8': return '*';
        case '9': return '(';
        case '0': return ')';
        case '-': return '_';
        case '=': return '+';
        case '[': return '{';
        case ']': return '}';
        case '\\': return '|';
        case ';': return ':';
        case '\'': return '"';
        case ',': return '<';
        case '.': return '>';
        case '/': return '?';
        default: return ch;
    }
}

namespace {

// Cardputer Zero tca8418_keypad_m5stack.ko symbol-layer event codes.
// These overlap normal punctuation and keypad keycodes, so they must be
// decoded before the standard Linux tables.
uint32_t mapTca8418Symbol(uint16_t code) {
    switch (code) {
        case 26: return '!';
        case 27: return '@';
        case 39: return '#';
        case 40: return '$';
        case 41: return '%';
        case 43: return '^';
        case 51: return '&';
        case 52: return '*';
        case 53: return '(';
        case 94: return ')';
        case 55: return '~';
        case 69: return '`';
        case 70: return '_';
        case 71: return '-';
        case 72: return '+';
        case 73: return '=';
        case 74: return '[';
        case 75: return ']';
        case 76: return '{';
        case 77: return '}';
        case 79: return ';';
        case 80: return ':';
        case 81: return '\'';
        case 82: return '"';
        case 83: return '<';
        case 85: return '>';
        case 86: return '\\';
        case 89: return '|';
        case 90: return ',';
        case 91: return '.';
        case 92: return '/';
        case 93: return '?';
        default: return 0;
    }
}

} // namespace

uint32_t mapEvdevKey(uint16_t code, bool shift, bool capsLock) {
    if (const uint32_t sym = mapTca8418Symbol(code)) return sym;

    uint32_t special = 0;
    switch (code) {
        case KEY_ESC: special = kKeyEsc; break;
        case KEY_ENTER:
        case KEY_KPENTER: special = kKeyEnter; break;
        case KEY_UP: special = kKeyUp; break;
        case KEY_DOWN: special = kKeyDown; break;
        case KEY_LEFT: special = kKeyLeft; break;
        case KEY_RIGHT: special = kKeyRight; break;
        case KEY_BACKSPACE: special = kKeyBackspace; break;
        case KEY_DELETE: special = kKeyDelete; break;
        case KEY_TAB: special = kKeyTab; break;
        case KEY_SYSRQ: special = kKeyPrintScreen; break;
        case KEY_HELP: special = kKeyHelp; break;
        case KEY_SPACE: special = ' '; break;
        default: break;
    }
    if (special) return special;

    // Letters: Linux keycodes are scattered, never assume ASCII ordering.
    uint32_t lower = 0;
    switch (code) {
        case KEY_A: lower = 'a'; break;
        case KEY_B: lower = 'b'; break;
        case KEY_C: lower = 'c'; break;
        case KEY_D: lower = 'd'; break;
        case KEY_E: lower = 'e'; break;
        case KEY_F: lower = 'f'; break;
        case KEY_G: lower = 'g'; break;
        case KEY_H: lower = 'h'; break;
        case KEY_I: lower = 'i'; break;
        case KEY_J: lower = 'j'; break;
        case KEY_K: lower = 'k'; break;
        case KEY_L: lower = 'l'; break;
        case KEY_M: lower = 'm'; break;
        case KEY_N: lower = 'n'; break;
        case KEY_O: lower = 'o'; break;
        case KEY_P: lower = 'p'; break;
        case KEY_Q: lower = 'q'; break;
        case KEY_R: lower = 'r'; break;
        case KEY_S: lower = 's'; break;
        case KEY_T: lower = 't'; break;
        case KEY_U: lower = 'u'; break;
        case KEY_V: lower = 'v'; break;
        case KEY_W: lower = 'w'; break;
        case KEY_X: lower = 'x'; break;
        case KEY_Y: lower = 'y'; break;
        case KEY_Z: lower = 'z'; break;
        default: break;
    }
    if (lower) {
        if (shift != capsLock) return lower - 'a' + 'A';
        return lower;
    }

    // Digits.
    uint32_t digit = 0;
    if (code >= KEY_1 && code <= KEY_9) digit = static_cast<uint32_t>('1' + (code - KEY_1));
    else if (code == KEY_0) digit = '0';
    else if (code >= KEY_KP1 && code <= KEY_KP9) digit = static_cast<uint32_t>('1' + (code - KEY_KP1));
    else if (code == KEY_KP0) digit = '0';
    if (digit) return shift ? shiftPrintable(digit) : digit;

    // Standard US punctuation for non-tca8418 keyboards. Many of these
    // keycodes are shadowed by the Cardputer symbol table above.
    uint32_t punct = 0;
    switch (code) {
        case KEY_MINUS: punct = '-'; break;
        case KEY_EQUAL: punct = '='; break;
        case KEY_LEFTBRACE: punct = '['; break;
        case KEY_RIGHTBRACE: punct = ']'; break;
        case KEY_BACKSLASH: punct = '\\'; break;
        case KEY_SEMICOLON: punct = ';'; break;
        case KEY_APOSTROPHE: punct = '\''; break;
        case KEY_GRAVE: punct = '`'; break;
        case KEY_COMMA: punct = ','; break;
        case KEY_DOT: punct = '.'; break;
        case KEY_SLASH: punct = '/'; break;
        case KEY_KPDOT: punct = '.'; break;
        case KEY_KPMINUS: punct = '-'; break;
        case KEY_KPPLUS: punct = '+'; break;
        case KEY_KPASTERISK: punct = '*'; break;
        case KEY_KPSLASH: punct = '/'; break;
        default: break;
    }
    if (punct) return shift ? shiftPrintable(punct) : punct;
    return 0;
}

} // namespace ff
