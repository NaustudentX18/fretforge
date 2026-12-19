#include "keymap.h"
#include "keys.h"

#include <linux/input-event-codes.h>

#include <cassert>
#include <cstdio>

using namespace ff;

static void test_letters_and_navigation() {
    // Linux keycodes are not ASCII-contiguous; ensure every letter is exact.
    const struct { uint16_t code; char ch; } letters[] = {
        {KEY_A, 'a'}, {KEY_B, 'b'}, {KEY_C, 'c'}, {KEY_D, 'd'}, {KEY_E, 'e'},
        {KEY_F, 'f'}, {KEY_G, 'g'}, {KEY_H, 'h'}, {KEY_I, 'i'}, {KEY_J, 'j'},
        {KEY_K, 'k'}, {KEY_L, 'l'}, {KEY_M, 'm'}, {KEY_N, 'n'}, {KEY_O, 'o'},
        {KEY_P, 'p'}, {KEY_Q, 'q'}, {KEY_R, 'r'}, {KEY_S, 's'}, {KEY_T, 't'},
        {KEY_U, 'u'}, {KEY_V, 'v'}, {KEY_W, 'w'}, {KEY_X, 'x'}, {KEY_Y, 'y'},
        {KEY_Z, 'z'},
    };
    for (const auto& l : letters) {
        assert(mapEvdevKey(l.code, false, false) == static_cast<uint32_t>(l.ch));
        assert(mapEvdevKey(l.code, true, false) == static_cast<uint32_t>(l.ch - 'a' + 'A'));
        assert(mapEvdevKey(l.code, false, true) == static_cast<uint32_t>(l.ch - 'a' + 'A'));
        assert(mapEvdevKey(l.code, true, true) == static_cast<uint32_t>(l.ch));
    }

    // Bare F/X/Z/C resolve to themselves (App turns them into arrows outside text editors).
    assert(mapEvdevKey(KEY_F, false, false) == 'f');
    assert(mapEvdevKey(KEY_X, false, false) == 'x');
    assert(mapEvdevKey(KEY_Z, false, false) == 'z');
    assert(mapEvdevKey(KEY_C, false, false) == 'c');
    assert(mapEvdevKey(KEY_H, false, false) == 'h');
    assert(mapEvdevKey(KEY_LEFT, false, false) == kKeyLeft);
    assert(mapEvdevKey(KEY_RIGHT, false, false) == kKeyRight);
    assert(mapEvdevKey(KEY_UP, false, false) == kKeyUp);
    assert(mapEvdevKey(KEY_DOWN, false, false) == kKeyDown);
    assert(mapEvdevKey(KEY_ENTER, false, false) == kKeyEnter);
    assert(mapEvdevKey(KEY_KPENTER, false, false) == kKeyEnter);
    assert(mapEvdevKey(KEY_ESC, false, false) == kKeyEsc);
    assert(mapEvdevKey(KEY_BACKSPACE, false, false) == kKeyBackspace);
    assert(mapEvdevKey(KEY_DELETE, false, false) == kKeyDelete);
    assert(mapEvdevKey(KEY_TAB, false, false) == kKeyTab);
    assert(mapEvdevKey(KEY_SYSRQ, false, false) == kKeyPrintScreen);
    assert(mapEvdevKey(KEY_HELP, false, false) == kKeyHelp);
    assert(mapEvdevKey(KEY_SPACE, false, false) == ' ');

    // Digits.
    assert(mapEvdevKey(KEY_1, false, false) == '1');
    assert(mapEvdevKey(KEY_9, false, false) == '9');
    assert(mapEvdevKey(KEY_0, false, false) == '0');
    assert(mapEvdevKey(KEY_5, true, false) == '%');
}

static void test_tca8418_symbols() {
    // Official tca8418_keypad_m5stack.ko 32-symbol event-code table.
    const struct { uint16_t code; char ch; } symbols[] = {
        {26, '!'}, {27, '@'}, {39, '#'}, {40, '$'}, {41, '%'}, {43, '^'},
        {51, '&'}, {52, '*'}, {53, '('}, {94, ')'}, {55, '~'}, {69, '`'},
        {70, '_'}, {71, '-'}, {72, '+'}, {73, '='}, {74, '['}, {75, ']'},
        {76, '{'}, {77, '}'}, {79, ';'}, {80, ':'}, {81, '\''}, {82, '"'},
        {83, '<'}, {85, '>'}, {86, '\\'}, {89, '|'}, {90, ','}, {91, '.'},
        {92, '/'}, {93, '?'},
    };
    for (const auto& s : symbols) {
        assert(mapEvdevKey(s.code, false, false) == static_cast<uint32_t>(s.ch));
        // Symbol-layer codes already carry their shifted symbol.
        assert(mapEvdevKey(s.code, true, false) == static_cast<uint32_t>(s.ch));
    }
    // Unmapped/modifier keys yield 0.
    assert(mapEvdevKey(KEY_LEFTSHIFT, false, false) == 0);
    assert(mapEvdevKey(KEY_F1, false, false) == 0);
}

int main() {
    test_letters_and_navigation();
    test_tca8418_symbols();
    std::printf("test_keymap: all tests passed\n");
    return 0;
}
