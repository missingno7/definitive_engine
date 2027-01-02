#include <algorithm>
#include <cmath>
#include <definitive/color_shift.hpp>
#include <iostream>
#include <random>
#include <vector>

#define CHECK(expr)                                                                                          \
    do {                                                                                                     \
        if (!(expr)) {                                                                                       \
            std::cerr << __LINE__ << ": " #expr "\n";                                                        \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (0)

using namespace def;

int main() {
    // A game's palette of sixteen colours.
    const std::vector<Color> base{{0, 0, 0},     {224, 160, 128}, {160, 96, 64},  {128, 64, 32},
                                  {96, 96, 144}, {160, 0, 32},    {16, 16, 0},    {224, 192, 32},
                                  {96, 112, 176}, {96, 144, 176}, {160, 192, 224}, {208, 128, 80},
                                  {0, 96, 80},   {0, 144, 112},   {80, 208, 176}, {240, 240, 224}};
    std::mt19937 random(5);
    const auto any = [&] { return Color{std::uint8_t(random()), std::uint8_t(random()), std::uint8_t(random()), std::uint8_t(random())}; };
    // Painted colours are others than those of the palette, and change as it does.
    const auto follows = [&](const auto& change, int tolerance) {
        auto shown = base;
        for (auto& color : shown) color = change(color);
        const auto shift = ColorShift::between(base, shown);
        for (int i = 0; i < 2000; ++i) {
            const auto color = any(), expected = change(color), got = shift(color);
            if (got.a != color.a || std::abs(got.r - expected.r) > tolerance || std::abs(got.g - expected.g) > tolerance ||
                std::abs(got.b - expected.b) > tolerance)
                return false;
        }
        return true;
    };
    const auto towards = [](Color target, double part) {
        return [=](Color c) {
            const auto mix = [part](int a, int b) { return std::uint8_t(std::lround(a + (b - a) * part)); };
            return Color{mix(c.r, target.r), mix(c.g, target.g), mix(c.b, target.b), c.a};
        };
    };
    CHECK(!ColorShift::between(base, base).changes() && !ColorShift{}.changes());
    for (const double part : {.1, .5, .9, 1.}) {
        CHECK(follows(towards({0, 0, 0}, part), 2));
        CHECK(follows(towards({255, 255, 255}, part), 2));
        CHECK(follows(towards({200, 30, 10}, part), 2));
    }
    CHECK(follows([](Color c) {
        const auto grey = std::uint8_t((c.r + c.g + c.b) / 3);
        return Color{grey, grey, grey, c.a};
    }, 3));
    // All black is black, whatever was painted.
    const std::vector<Color> black(base.size());
    CHECK((ColorShift::between(base, black)({255, 255, 255, 9}) == Color{0, 0, 0, 9}));
    // Two colours cannot tell every channel. What they do not say is dimmed like the rest.
    const std::vector<Color> few{{0, 0, 0}, {200, 200, 200}}, dim{{0, 0, 0}, {100, 100, 100}};
    const auto half = ColorShift::between(few, dim)({240, 20, 0});
    CHECK(half.r > 100 && half.r < 130 && half.g < 40 && half.b < 25);
    const std::vector<Color> flat{Color{31, 77, 201}, Color{31, 77, 201}};
    const auto fully = ColorShift::between(few, flat);
    CHECK((fully({255, 0, 0, 9}) == Color{31, 77, 201, 9}));
    CHECK((fully({0, 0, 0, 57}) == Color{31, 77, 201, 57}));
    CHECK((ColorShift::between(flat, flat)({5, 76, 182, 0}) == Color{5, 76, 182, 0}));
    const std::vector<Color> duplicated{{0, 0, 0}, {200, 200, 200}, {0, 0, 0}, {200, 200, 200}};
    const std::vector<Color> duplicated_dim{{0, 0, 0}, {100, 100, 100}, {0, 0, 0}, {100, 100, 100}};
    CHECK(ColorShift::between(few, dim) == ColorShift::between(duplicated, duplicated_dim));
    const std::array black_only{Color{0, 0, 0}};
    const std::array tint_only{Color{15, 30, 60}};
    CHECK((ColorShift::between(black_only, tint_only)({255, 1, 200, 71}) == Color{15, 30, 60, 71}));
    const std::array single{Color{200, 200, 200}};
    const std::array dark{Color{100, 100, 100}};
    CHECK((ColorShift::between(single, dark)({12, 72, 152, 71}) == Color{6, 36, 76, 71}));
    CHECK(ColorShift::between({}, {}).changes() == false);
    bool refused = false;
    try {
        ColorShift::between(base, few);
    } catch (const std::invalid_argument&) {
        refused = true;
    }
    CHECK(refused);
    return 0;
}
