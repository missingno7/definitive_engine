#pragma once

#include <string>

namespace def::detail {
inline void append_utf8(std::string& text, char32_t character) {
    if (character > 0x10ffff || (character >= 0xd800 && character <= 0xdfff))
        character = U'\ufffd';
    const auto byte = [&](unsigned value) { text.push_back(static_cast<char>(value)); };
    if (character < 0x80) {
        byte(character);
        return;
    }
    if (character < 0x800) {
        byte(0xc0 | (character >> 6));
    } else {
        if (character < 0x10000) {
            byte(0xe0 | (character >> 12));
        } else {
            byte(0xf0 | (character >> 18));
            byte(0x80 | ((character >> 12) & 63));
        }
        byte(0x80 | ((character >> 6) & 63));
    }
    byte(0x80 | (character & 63));
}
}
