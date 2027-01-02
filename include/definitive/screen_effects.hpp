#pragma once
#include "overlay.hpp"
#include "palette.hpp"
#include "scene.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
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
inline void check_screen(const ScreenSize& size, std::size_t pixels) {
    if (size.width < 1 || size.height < 1 || size.density < 1 || size.density > 16 || pixels != size.pixels())
        throw std::invalid_argument("invalid screen size");
}
inline std::uint32_t mix_xrgb(std::uint32_t below, std::uint32_t above, int part) {
    const auto two = [&](std::uint32_t mask) {
        const auto a = std::uint64_t(below & mask), b = std::uint64_t(above & mask);
        return std::uint32_t((a * std::uint32_t(256 - part) + b * std::uint32_t(part) + (mask & 0x00808080u)) >> 8) & mask;
    };
    return 0xff000000u | two(0x00ff00ffu) | two(0x0000ff00u);
}
// Calls row(y, place of its first pixel) and visits the places in the middle of the pixels.
template<class Visit>
void visit_screen(const ScreenSize& size, const Visit& visit) {
    const int columns = size.width * size.density, rows = size.height * size.density;
    const double step = 1. / size.density;
    std::size_t at = 0;
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < columns; ++x) visit(at++, (x + .5) * step, (y + .5) * step);
}
} // namespace detail

// Repeat each pixel, so that shapes can be finer than the art. Does nothing to a picture that is dense enough.
// Keep `spare` between pictures, then a running effect allocates nothing.
template<class Pixel>
void enlarge_screen(std::vector<Pixel>& picture, ScreenSize& size, int density, std::vector<Pixel>& spare) {
    detail::check_screen(size, picture.size());
    const int times = density / size.density;
    if (times <= 1)
        return;
    const int from_columns = size.width * size.density, from_rows = size.height * size.density;
    const int columns = from_columns * times;
    spare.resize(std::size_t(columns) * from_rows * times);
    for (int y = 0; y < from_rows; ++y) {
        const auto row = spare.begin() + std::ptrdiff_t(y) * times * columns;
        for (int x = 0; x < from_columns; ++x)
            std::fill_n(row + x * times, times, picture[std::size_t(y) * from_columns + x]);
        for (int copy = 1; copy < times; ++copy) std::copy_n(row, columns, row + std::ptrdiff_t(copy) * columns);
    }
    picture.swap(spare);
    size.density *= times;
}

// `inside(x, y)` tells how many pixels of the game a place lies inside of the part that stays, negative for outside.
// The edge is as wide as one pixel of the picture. Outside, `behind(index)` is seen: a colour or another picture.
template<class Inside, class Behind>
void mask_screen(std::span<std::uint32_t> picture, const ScreenSize& size, const Inside& inside, const Behind& behind) {
    detail::check_screen(size, picture.size());
    detail::visit_screen(size, [&](std::size_t at, double x, double y) {
        const double part = inside(x, y) * size.density + .5;
        if (part >= 1)
            return;
        picture[at] = detail::mix_xrgb(behind(at), picture[at], part <= 0 ? 0 : int(part * 256));
    });
}
template<class Inside>
void mask_screen(std::span<std::uint32_t> picture, const ScreenSize& size, const Inside& inside, std::uint32_t colour) {
    mask_screen(picture, size, inside, [colour](std::size_t) { return colour; });
}

// The shapes that more than one transition uses. Others are a line in the game.
inline auto inside_circle(double x, double y, double radius) {
    return [=](double px, double py) { return radius - std::hypot(px - x, py - y); };
}
inline auto inside_box(double left, double top, double right, double bottom) {
    return [=](double x, double y) { return std::min({x - left, right - x, y - top, bottom - y}); };
}

// A dissolve of old hardware scatters pixels because it cannot mix colours. This is what it means. 0 leaves the picture.
inline void blend_screens(std::span<std::uint32_t> picture, std::span<const std::uint32_t> next, double part) {
    if (picture.size() != next.size() || !std::isfinite(part))
        throw std::invalid_argument("invalid blend of screens");
    const int weight = int(std::lround(std::clamp(part, 0., 1.) * 256));
    for (std::size_t i = 0; i < picture.size(); ++i) picture[i] = detail::mix_xrgb(picture[i], next[i], weight);
}

// `from(x, y)` gives the place that is seen at (x, y): a lens, a wave, a roll, larger blocks, a panel that turns.
// Without one the picture stays. `read(place)` gives the pixel there, from any source of any size, a colour or the
// game's own mark, so nothing is mixed or copied first. Only `part` is visited, in pixels of the game.
template<class Pixel, class From, class Read>
void bend_screen(std::span<Pixel> picture, const ScreenSize& size, const Box& part, const From& from, const Read& read) {
    detail::check_screen(size, picture.size());
    const int left = std::max(part.x, 0) * size.density, right = std::min(part.x + part.w, size.width) * size.density;
    const int top = std::max(part.y, 0) * size.density, bottom = std::min(part.y + part.h, size.height) * size.density;
    const double step = 1. / size.density;
    for (int row = top; row < bottom; ++row) {
        auto* line = picture.data() + std::size_t(row) * size.width * size.density;
        for (int column = left; column < right; ++column)
            if (const std::optional<Point2> place = from((column + .5) * step, (row + .5) * step))
                line[column] = read(*place);
    }
}

// Reads a picture of the same kind. Places outside of it are `outside`.
template<class Pixel>
auto read_screen(std::span<const Pixel> source, const ScreenSize& size, Pixel outside) {
    detail::check_screen(size, source.size());
    return [=](Point2 place) {
        const double column = std::floor(place.x * size.density), row = std::floor(place.y * size.density);
        const int columns = size.width * size.density, rows = size.height * size.density;
        return column >= 0 && column < columns && row >= 0 && row < rows
                   ? source[std::size_t(row) * columns + std::size_t(column)] : outside;
    };
}
} // namespace def
