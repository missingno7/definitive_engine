#include <definitive/palette.hpp>
#include <definitive/indexed.hpp>
#include <limits>

using namespace def;
int main() {
    if (over_xrgb({255, 0, 128, 0}, 0xff102030) != 0xff102030 || over_xrgb({1, 2, 3}, 0xff102030) != 0xff010203 ||
        over_xrgb({255, 0, 128, 128}, 0) != 0xff800040) return 90;
    for (int c = 0; c < 64; ++c) {
        if (expand6(std::uint8_t(c)) != 4 * c + c / 16 ||
            expand6(std::uint8_t(c), Expansion::ScaleFloor) != (c * 255) / 63)
            return 1;
    }
    Palette a{}, b{};
    a[7] = {0, 255, 0, 0};
    b[7] = {255, 0, 33};
    if (fade_palette(a, b, -1) != a || fade_palette(a, b, 2) != b ||
        fade_palette(a, b, 0.5)[7] != Color{128, 128, 17, 0})
        return 2;
    if (xrgb_table(b)[7] != 0xffff0021u)
        return 3;
    a[8] = {17, 11, 45};
    a[9] = {25, 77, 18};
    auto sampled = a;
    auto band = std::span(sampled).subspan(7, 3);
    cycle_colors(band, 10);
    if (sampled[7] != a[9] || sampled[8] != a[7] || sampled[9] != a[8])
        return 4;
    std::array<std::uint8_t, 3> indices{7, 8, 9};
    std::array<Color, 3> shown{};
    resolve_indexed(indices, sampled, shown);
    if (shown[0] != a[9] || shown[1] != a[7])
        return 5;
    cycle_colors(band, -1);
    if (sampled != a)
        return 6;
    try {
        fade_color({}, {}, std::numeric_limits<double>::quiet_NaN());
        return 7;
    } catch (const std::invalid_argument&) {
    }
}
