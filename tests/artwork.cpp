#include <definitive/catalog.hpp>
#include <definitive/palette.hpp>
#include <limits>

using namespace def;

int main() {
    // Both rows have storage padding outside the logical bounds.
    IndexedBitmap pixels{3, 2, {0, 1, 99, 1, 2, 99}};
    IndexedBitmap stencil{4, 2, {0, 1, 0, 0, 0, 0, 0, 0}};
    std::array<Color, 3> original{{{255, 0, 0, 0}, {0, 255, 0}, {0, 0, 255}}};
    auto sprite = indexed_sprite(pixels, 2, 2, original, &stencil);
    auto indices = sprite.image->indices();
    if (indices.size() != 4 || indices[0] || indices[1] != 1 || indices[2] != 1 || indices[3] != 2)
        return 1;
    // Hidden and clear pixels are not placed, and the others come with their color and index.
    std::array<Color, 16> placed{};
    std::array<int, 16> index{};
    place_art(4, 4, {0, 0, 4, 4, 4, 4}, *sprite.image, [&](std::size_t at, Color color, int i) { placed[at] = color; index[at] = i; });
    if (index != std::array{0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 2, 2, 1, 1, 2, 2} || placed[8] != original[1] || placed[15] != original[2])
        return 9;
    constexpr int low = std::numeric_limits<int>::min(), high = std::numeric_limits<int>::max();
    int calls = 0;
    place_art(1, 1, {low, 0, high, 1, high, 1}, 1, 1, [&](auto, int, int) { ++calls; });
    place_art(1, 1, {0, 0, 1, 1, 1, 1}, high, high, [&](auto offset, int x, int y) {
        if (offset == 0 && x == high / 2 && y == high / 2) ++calls;
    });
    if (calls != 1) return 11;
    std::array<int, 4> downsampled{};
    place_art(4, 1, {0, 0, 4, 1, 4, 1, 0, 0, true}, 11, 1,
              [&](auto offset, int x, int) { downsampled[offset] = x; });
    if (downsampled != std::array{9, 6, 4, 1}) return 12;
    if (over({200, 100, 0, 51}, {0, 0, 100}) != Color{40, 20, 80} || over({1, 2, 3, 40}, {9, 9, 9, 0}) != Color{1, 2, 3, 40})
        return 10;
    std::array<Color, 3> live{{{90, 90, 90}, {10, 20, 30}, {30, 20, 10}}};
    std::array<Draw, 1> items{{{sprite, 0, 0}}};
    std::array<Color, 4> canvas{};
    draw(canvas, 2, 2, 1, items, live);
    if (canvas != std::array<Color, 4>{{{}, {}, live[1], live[2]}})
        return 2;
    cycle_colors(std::span(live).subspan(1), 1);
    draw(canvas, 2, 2, 1, items, live);
    if (canvas[2] != live[1] || canvas[3] != live[2] || sprite.image->pixel(0, 1) != original[1])
        return 3;
    try {
        Image(2, 1, {0, 0}, {Color{}}, {1});
        return 4;
    } catch (const std::invalid_argument&) {
    }

}
