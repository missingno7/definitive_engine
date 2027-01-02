#pragma once
#include "overlay.hpp"
#include "palette.hpp"
#include "scene.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

// What a transition means, drawn for the screen of today. A game says how far its effect has come, between two of its
// steps too, and describes it in its own pixels. These functions draw it at the density of the picture, over original
// and replacement art alike. The exact picture of the original stays with the game.
//
// Three things cover the transitions of our games. The light changes: fade_palette for live colours, ColorShift for
// painted ones. A shape decides which of two pictures is seen: mask_screen and blend_screens. Places move:
// bend_screen. Each game keeps its own shapes, its timing and everything that its rules read.
namespace def {
struct ScreenSize {
    int width{}, height{};  // in the pixels of the game
    int density = 1;        // pixels of the picture for each of them, in both directions
    std::size_t pixels() const { return std::size_t(width) * density * height * density; }
    bool operator==(const ScreenSize&) const = default;
};

namespace detail {
inline void check_screen_dimensions(const ScreenSize& size) {
    constexpr int limit = std::numeric_limits<int>::max();
    if (size.width < 1 || size.height < 1 || size.density < 1 || size.density > 16 ||
        size.width > limit / size.density || size.height > limit / size.density)
        throw std::invalid_argument("invalid screen size");
}
inline void check_screen(const ScreenSize& size, std::size_t pixels) {
    check_screen_dimensions(size);
    const auto columns = std::size_t(size.width) * size.density;
    if (pixels / columns != std::size_t(size.height) * size.density || pixels % columns != 0)
        throw std::invalid_argument("invalid screen size");
}
inline std::uint32_t mix_xrgb(std::uint32_t below, std::uint32_t above, int part) {
    const auto two = [&](std::uint32_t mask) {
        const auto a = below & mask, b = above & mask;
        // The rounded, weighted sum fits in 32 bits. Unsigned subtraction
        // also handles a falling channel without a separate multiply.
        return (((a << 8) + (b - a) * std::uint32_t(part) + (mask & 0x00808080u)) >> 8) & mask;
    };
    return 0xff000000u | two(0x00ff00ffu) | two(0x0000ff00u);
}
// Visit the centers of the output pixels in logical coordinates.
template<class Visit>
void visit_screen(const ScreenSize& size, const Visit& visit) {
    const int columns = size.width * size.density, rows = size.height * size.density;
    const double step = 1. / size.density;
    std::size_t at = 0;
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < columns; ++x) visit(at++, (x + .5) * step, (y + .5) * step);
}
} // namespace detail

// Repeat whole source pixels until the picture reaches at least the requested density.
// Keep `spare` between pictures, then a running effect allocates nothing.
template<class Pixel>
void enlarge_screen(std::vector<Pixel>& picture, ScreenSize& size, int density, std::vector<Pixel>& spare) {
    detail::check_screen(size, picture.size());
    if (density < 1 || density > 16)
        throw std::invalid_argument("invalid target density");
    if (density <= size.density)
        return;
    const int times = (density + size.density - 1) / size.density;
    const ScreenSize expanded{size.width, size.height, size.density * times};
    detail::check_screen_dimensions(expanded);
    if (&picture == &spare)
        throw std::invalid_argument("screen and spare share storage");
    const int from_columns = size.width * size.density, from_rows = size.height * size.density;
    const int columns = size.width * expanded.density;
    if (spare.max_size() / std::size_t(columns) < std::size_t(from_rows) * times)
        throw std::length_error("expanded screen exceeds buffer limit");
    spare.resize(std::size_t(columns) * from_rows * times);
    for (int y = 0; y < from_rows; ++y) {
        const auto row = spare.begin() + std::ptrdiff_t(y) * times * columns;
        for (int x = 0; x < from_columns; ++x)
            std::fill_n(row + x * times, times, picture[std::size_t(y) * from_columns + x]);
        for (int copy = 1; copy < times; ++copy) std::copy_n(row, columns, row + std::ptrdiff_t(copy) * columns);
    }
    picture.swap(spare);
    size = expanded;
}

// `inside(x, y)` tells how many pixels of the game a place lies inside of the part that stays, negative for outside.
// The edge is as wide as one pixel of the picture. Outside, `behind(index)` is seen: a colour or another picture.
template<class Inside, class Behind>
void mask_screen(std::span<std::uint32_t> picture, const ScreenSize& size, const Inside& inside, const Behind& behind) {
    detail::check_screen(size, picture.size());
    detail::visit_screen(size, [&](std::size_t at, double x, double y) {
        const double part = inside(x, y) * size.density + .5;
        if (!(part < 1))
            return;
        picture[at] = part <= 0 ? behind(at) : detail::mix_xrgb(behind(at), picture[at], int(part * 256));
    });
}
template<class Inside>
void mask_screen(std::span<std::uint32_t> picture, const ScreenSize& size, const Inside& inside, std::uint32_t colour) {
    mask_screen(picture, size, inside, [colour](std::size_t) { return colour; });
}

inline auto inside_box(double left, double top, double right, double bottom) {
    return [=](double x, double y) { return std::min({x - left, right - x, y - top, bottom - y}); };
}

// A dissolved fraction between the two pictures. The endpoints preserve the source words.
inline void blend_screens(std::span<std::uint32_t> picture, std::span<const std::uint32_t> next, double part) {
    if (picture.size() != next.size() || !std::isfinite(part))
        throw std::invalid_argument("invalid blend of screens");
    const int weight = int(std::lround(std::clamp(part, 0., 1.) * 256));
    if (!weight || picture.empty()) return;
    if (weight == 256) {
        std::memmove(picture.data(), next.data(), picture.size_bytes());
        return;
    }
    for (std::size_t i = 0; i < picture.size(); ++i) picture[i] = detail::mix_xrgb(picture[i], next[i], weight);
}

// `from(x, y)` gives the place that is seen at (x, y): a lens, a wave, a roll, larger blocks, a panel that turns.
// Without one the picture stays. `read(place)` gives the pixel there, from any source of any size, a colour or the
// game's own mark, so nothing is mixed or copied first. Only `part` is visited, in pixels of the game.
template<class Pixel, class From, class Read>
void bend_screen(std::span<Pixel> picture, const ScreenSize& size, const Box& part, const From& from, const Read& read) {
    detail::check_screen(size, picture.size());
    const auto edge = [&](std::int64_t value, int extent) {
        return int(std::clamp<std::int64_t>(value, 0, extent)) * size.density;
    };
    const int left = edge(part.x, size.width), right = edge(std::int64_t(part.x) + part.w, size.width);
    const int top = edge(part.y, size.height), bottom = edge(std::int64_t(part.y) + part.h, size.height);
    if (left >= right || top >= bottom) return;
    const double step = 1. / size.density;
    for (int row = top; row < bottom; ++row) {
        auto* line = picture.data() + std::size_t(row) * size.width * size.density;
        for (int column = left; column < right; ++column)
            if (const std::optional<Point2> place = from((column + .5) * step, (row + .5) * step))
                line[column] = read(*place);
    }
}

} // namespace def
