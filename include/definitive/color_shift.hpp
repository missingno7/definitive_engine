#pragma once
#include "media.hpp"
#include <array>
#include <span>

namespace def {
// How painted art follows the palette of its game. Live art takes the palette itself. Art with colours of its own
// cannot, so the engine compares the palette it was painted for with the one on the screen and finds the change
// of light between them. Fades to any colour, flashes and grey pictures come out exactly. Another palette, such
// as a dark room, gives the nearest change of brightness and tint. Nothing has to be declared for it.
class ColorShift {
public:
    ColorShift() = default;  // leaves every colour as it is
    // Entries of both palettes belong together. Give only the entries that the art of the game uses.
    static ColorShift between(std::span<const Color> painted_for, std::span<const Color> shown);

    bool changes() const { return changes_; }
    // Alpha stays.
    Color operator()(Color color) const {
        if (!changes_)
            return color;
        const auto channel = [&](const std::array<int, 4>& row) {
            const int value = (row[0] * color.r + row[1] * color.g + row[2] * color.b + row[3] + half) >> bits;
            return std::uint8_t(value < 0 ? 0 : value > 255 ? 255 : value);
        };
        return {channel(rows_[0]), channel(rows_[1]), channel(rows_[2]), color.a};
    }
    bool operator==(const ColorShift&) const = default;

private:
    static constexpr int bits = 14, half = 1 << (bits - 1);
    std::array<std::array<int, 4>, 3> rows_{};  // red, green, blue and a constant for each channel shown
    bool changes_{};
};
} // namespace def
