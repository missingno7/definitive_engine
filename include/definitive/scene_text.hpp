#pragma once
#include "scene.hpp"
#include <string>

namespace def {
// A fixed-advance line at its published top-left. The game retains its glyph
// mapping and native draw order. A palette index is present for uniform ink.
struct SceneText {
    std::string text;
    std::string_view role;
    Point2 origin;
    int advance = 0;
    std::optional<unsigned> ink{};
    std::string_view font{};
    std::vector<std::uint32_t> glyphs{};
    // A byte boundary in UTF-8. An absent value reveals the entire run.
    std::optional<std::size_t> revealed_bytes{};
    std::optional<unsigned> paper{};
    std::optional<LogicalSize> bounds{};
    bool operator==(const SceneText&) const = default;
};

// CP437 as drawn by the text-mode font, including its pictorial control slots.
inline char32_t cp437_character(std::uint8_t byte) {
    constexpr std::u32string_view pictorial =
        U" \u263a\u263b\u2665\u2666\u2663\u2660\u2022\u25d8\u25cb\u25d9\u2642\u2640\u266a\u266b\u263c"
        U"\u25ba\u25c4\u2195\u203c\u00b6\u00a7\u25ac\u21a8\u2191\u2193\u2192\u2190\u221f\u2194\u25b2\u25bc";
    constexpr std::u32string_view extended =
        U"\u00c7\u00fc\u00e9\u00e2\u00e4\u00e0\u00e5\u00e7\u00ea\u00eb\u00e8\u00ef\u00ee\u00ec\u00c4\u00c5"
        U"\u00c9\u00e6\u00c6\u00f4\u00f6\u00f2\u00fb\u00f9\u00ff\u00d6\u00dc\u00a2\u00a3\u00a5\u20a7\u0192"
        U"\u00e1\u00ed\u00f3\u00fa\u00f1\u00d1\u00aa\u00ba\u00bf\u2310\u00ac\u00bd\u00bc\u00a1\u00ab\u00bb"
        U"\u2591\u2592\u2593\u2502\u2524\u2561\u2562\u2556\u2555\u2563\u2551\u2557\u255d\u255c\u255b\u2510"
        U"\u2514\u2534\u252c\u251c\u2500\u253c\u255e\u255f\u255a\u2554\u2569\u2566\u2560\u2550\u256c\u2567"
        U"\u2568\u2564\u2565\u2559\u2558\u2552\u2553\u256b\u256a\u2518\u250c\u2588\u2584\u258c\u2590\u2580"
        U"\u03b1\u00df\u0393\u03c0\u03a3\u03c3\u00b5\u03c4\u03a6\u0398\u03a9\u03b4\u221e\u03c6\u03b5\u2229"
        U"\u2261\u00b1\u2265\u2264\u2320\u2321\u00f7\u2248\u00b0\u2219\u00b7\u221a\u207f\u00b2\u25a0\u00a0";
    if (byte < 32) return pictorial[byte];
    if (byte == 127) return U'\u2302';
    return byte < 128 ? char32_t(byte) : extended[byte - 128];
}

// Keep the native glyph ID even if its Unicode projection is unknown.
inline void append_scene_glyph(SceneText& run, std::uint32_t glyph, char32_t character) {
    if (character > 0x10ffff || (character >= 0xd800 && character <= 0xdfff))
        character = U'\ufffd';
    run.glyphs.push_back(glyph);
    auto byte = [&](unsigned value) { run.text.push_back(static_cast<char>(value)); };
    if (character < 0x80) byte(character);
    else {
        if (character < 0x800) byte(0xc0 | (character >> 6));
        else {
            if (character < 0x10000) byte(0xe0 | (character >> 12));
            else {
                byte(0xf0 | (character >> 18));
                byte(0x80 | ((character >> 12) & 63));
            }
            byte(0x80 | ((character >> 6) & 63));
        }
        byte(0x80 | (character & 63));
    }
}

inline SceneText& scene_text_run(std::vector<SceneText>& runs, std::string_view role, std::string_view font,
                                Point2 at, int advance, std::optional<unsigned> ink = {},
                                std::optional<unsigned> paper = {}) {
    if (!runs.empty()) {
        auto& last = runs.back();
        if (last.role == role && last.font == font && last.advance == advance && last.ink == ink &&
            last.paper == paper && !last.revealed_bytes && !last.bounds && last.origin.y == at.y &&
            last.origin.x + advance * double(last.glyphs.size()) == at.x)
            return last;
    }
    return runs.emplace_back(SceneText{{}, role, at, advance, ink, font, {}, {}, paper});
}
}
