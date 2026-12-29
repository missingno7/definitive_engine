#pragma once
#include "media.hpp"
#include <array>
#include <optional>
#include <string_view>

namespace def {
enum class Sampling { nearest, linear };
enum class Filter : std::uint8_t { Nearest, Linear, PixelArt, Contour };
// Persistent keys follow Filter order. Older clients also saved the display label.
inline constexpr const char* filter_keys[] = {"nearest", "linear", "pixel-art", "contour"};
std::optional<Filter> parse_filter(std::string_view text);
using Expand = void (*)(int width, int height, std::span<const Color> source, std::span<Color> destination);
// Each pass receives an immutable, complete source and writes a factor-times
// larger image. Coordinates, framing and game state belong to the caller.
struct Scaler {
    std::string_view name;
    int factor;
    Sampling sampling;
    Expand expand = nullptr;
    std::string_view description = {};
};
std::span<const Scaler> scalers();
const Scaler& scaler(Filter filter);
std::span<const Color> prepare(const Scaler& scaler, int w, int h, std::span<const Color> pixels,
                               std::vector<Color>& scratch);
} // namespace def
