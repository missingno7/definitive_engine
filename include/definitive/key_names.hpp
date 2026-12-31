#pragma once
#include <algorithm>
#include <cctype>
#include <string_view>

namespace def::keyboard {
struct KeyName {
    int usage, pc_make;
    const char* sdl, *legacy, *label;
};

// USB HID usages and PC set-1 make codes. Extended PC twins share their
// unprefixed identity. The two naming conventions remain distinct on disk.
inline constexpr KeyName names[] = {
    {4, 0x1E, "A", "a", "A"}, {5, 0x30, "B", "b", "B"},
    {6, 0x2E, "C", "c", "C"}, {7, 0x20, "D", "d", "D"},
    {8, 0x12, "E", "e", "E"}, {9, 0x21, "F", "f", "F"},
    {10, 0x22, "G", "g", "G"}, {11, 0x23, "H", "h", "H"},
    {12, 0x17, "I", "i", "I"}, {13, 0x24, "J", "j", "J"},
    {14, 0x25, "K", "k", "K"}, {15, 0x26, "L", "l", "L"},
    {16, 0x32, "M", "m", "M"}, {17, 0x31, "N", "n", "N"},
    {18, 0x18, "O", "o", "O"}, {19, 0x19, "P", "p", "P"},
    {20, 0x10, "Q", "q", "Q"}, {21, 0x13, "R", "r", "R"},
    {22, 0x1F, "S", "s", "S"}, {23, 0x14, "T", "t", "T"},
    {24, 0x16, "U", "u", "U"}, {25, 0x2F, "V", "v", "V"},
    {26, 0x11, "W", "w", "W"}, {27, 0x2D, "X", "x", "X"},
    {28, 0x15, "Y", "y", "Y"}, {29, 0x2C, "Z", "z", "Z"},
    {30, 0x02, "1", "1", "1"}, {31, 0x03, "2", "2", "2"},
    {32, 0x04, "3", "3", "3"}, {33, 0x05, "4", "4", "4"},
    {34, 0x06, "5", "5", "5"}, {35, 0x07, "6", "6", "6"},
    {36, 0x08, "7", "7", "7"}, {37, 0x09, "8", "8", "8"},
    {38, 0x0A, "9", "9", "9"}, {39, 0x0B, "0", "0", "0"},
    {40, 0x1C, "Return", "enter", "Enter"}, {41, 0x01, "Escape", "esc", "Esc"},
    {42, 0x0E, "Backspace", "backspace", "Backspace"}, {43, 0x0F, "Tab", "tab", "Tab"},
    {44, 0x39, "Space", "space", "Space"}, {45, 0x0C, "-", "minus", "-"},
    {46, 0x0D, "=", "equals", "="}, {47, 0x1A, "[", "left_bracket", "["},
    {48, 0x1B, "]", "right_bracket", "]"}, {49, 0x2B, "\\", "backslash", "\\"},
    {51, 0x27, ";", "semicolon", ";"}, {52, 0x28, "'", "apostrophe", "'"},
    {53, 0x29, "`", "grave", "`"}, {54, 0x33, ",", "comma", ","},
    {55, 0x34, ".", "period", "."}, {56, 0x35, "/", "slash", "/"},
    {57, 0x3A, "CapsLock", "caps_lock", "Caps Lock"}, {58, 0x3B, "F1", "f1", "F1"},
    {59, 0x3C, "F2", "f2", "F2"}, {60, 0x3D, "F3", "f3", "F3"},
    {61, 0x3E, "F4", "f4", "F4"}, {62, 0x3F, "F5", "f5", "F5"},
    {63, 0x40, "F6", "f6", "F6"}, {64, 0x41, "F7", "f7", "F7"},
    {65, 0x42, "F8", "f8", "F8"}, {66, 0x43, "F9", "f9", "F9"},
    {67, 0x44, "F10", "f10", "F10"}, {68, 0x57, "F11", "f11", "F11"},
    {69, 0x58, "F12", "f12", "F12"}, {71, 0x46, "", "scroll_lock", "Scroll Lock"},
    {73, 0x52, "Insert", "insert", "Insert"}, {74, 0x47, "Home", "home", "Home"},
    {75, 0x49, "PageUp", "page_up", "Page Up"}, {76, 0x53, "Delete", "delete", "Delete"},
    {77, 0x4F, "End", "end", "End"}, {78, 0x51, "PageDown", "page_down", "Page Down"},
    {79, 0x4D, "Right", "right", "Right"}, {80, 0x4B, "Left", "left", "Left"},
    {81, 0x50, "Down", "down", "Down"}, {82, 0x48, "Up", "up", "Up"},
    {83, 0x45, "", "num_lock", "Num Lock"}, {84, 0x35, "Keypad /", "", ""},
    {85, 0x37, "Keypad *", "keypad_multiply", "Keypad *"}, {86, 0x4A, "Keypad -", "keypad_minus", "Keypad -"},
    {87, 0x4E, "Keypad +", "keypad_plus", "Keypad +"}, {88, 0x1C, "Keypad Enter", "", ""},
    {89, 0x4F, "Keypad 1", "", ""}, {90, 0x50, "Keypad 2", "", ""},
    {91, 0x51, "Keypad 3", "", ""}, {92, 0x4B, "Keypad 4", "", ""},
    {93, 0x4C, "Keypad 5", "keypad_5", "Keypad 5"}, {94, 0x4D, "Keypad 6", "", ""},
    {95, 0x47, "Keypad 7", "", ""}, {96, 0x48, "Keypad 8", "", ""},
    {97, 0x49, "Keypad 9", "", ""}, {98, 0x52, "Keypad 0", "", ""},
    {99, 0x53, "Keypad .", "", ""}, {100, 0x56, "", "iso_backslash", "<"},
    {224, 0x1D, "Left Ctrl", "ctrl", "Ctrl"}, {225, 0x2A, "Left Shift", "left_shift", "Left Shift"},
    {226, 0x38, "Left Alt", "alt", "Alt"}, {228, 0x1D, "Right Ctrl", "", ""},
    {229, 0x36, "Right Shift", "right_shift", "Right Shift"}, {230, 0x38, "Right Alt", "", ""},
};

inline bool same_name(std::string_view a, std::string_view b) {
    return std::ranges::equal(a, b, [](unsigned char x, unsigned char y) {
        return std::tolower(x) == std::tolower(y);
    });
}
inline const KeyName* by_usage(int usage) {
    const auto row = std::ranges::lower_bound(names, usage, {}, &KeyName::usage);
    return row != std::end(names) && row->usage == usage ? row : nullptr;
}
inline const KeyName* by_pc(int pc_make) {
    for (const auto& row : names)
        if (row.pc_make == pc_make && *row.legacy) return &row;
    return nullptr;
}
} // namespace def::keyboard
