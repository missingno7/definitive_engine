#pragma once
#include "media.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace def {
using Palette = std::array<Color, 256>;
using XrgbTable = std::array<std::uint32_t, 256>;

// Both conventions occur in reference renderers and can differ by one.
enum class Expansion { RepeatBits, ScaleFloor };
constexpr std::uint8_t expand6(std::uint8_t c, Expansion method = Expansion::RepeatBits) {
    return std::uint8_t(method == Expansion::RepeatBits ? (c << 2) | (c >> 4) : c * 255 / 63);
}
constexpr Color rgb6(std::uint8_t r, std::uint8_t g, std::uint8_t b, Expansion method) {
    return {expand6(r, method), expand6(g, method), expand6(b, method)};
}

constexpr std::uint32_t xrgb(Color c) {
    return 0xff000000u | (std::uint32_t(c.r) << 16) | (std::uint32_t(c.g) << 8) | c.b;
}

// Straight alpha over a pixel of an opaque picture.
inline std::uint32_t over_xrgb(Color color, std::uint32_t below) {
    return xrgb(over(color, {std::uint8_t(below >> 16), std::uint8_t(below >> 8), std::uint8_t(below)}));
}

// Fade expanded colors. Round each channel only once. Palette alpha is a
// cutout flag and stays discrete until the destination publication.
inline Color fade_color(Color a, Color b, double fraction) {
    if (!std::isfinite(fraction))
        throw std::invalid_argument("invalid fade fraction");
    if (fraction <= 0)
        return a;
    if (fraction >= 1)
        return b;
    auto mix = [fraction](int x, int y) {
        return std::uint8_t(std::floor(x + (y - x) * fraction + 0.5));
    };
    return {mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), a.a};
}

inline XrgbTable xrgb_table(const Palette& colors) {
    XrgbTable table;
    std::transform(colors.begin(), colors.end(), table.begin(), xrgb);
    return table;
}

inline Palette fade_palette(const Palette& from, const Palette& to, double fraction) {
    Palette result;
    for (std::size_t i = 0; i < result.size(); ++i)
        result[i] = fade_color(from[i], to[i], fraction);
    return result;
}

// Sample from a known phase, independent of how often the scene is presented.
// Positive steps move the first color towards higher indices.
inline void cycle_colors(std::span<Color> range, std::int64_t steps) {
    if (range.empty())
        return;
    if (range.size() > 256)
        throw std::invalid_argument("invalid palette range");
    auto count = static_cast<std::int64_t>(range.size());
    auto shift = (steps % count + count) % count;
    std::rotate(range.begin(), range.end() - static_cast<std::ptrdiff_t>(shift), range.end());
}
} // namespace def
