#include <algorithm>
#include <definitive/light.hpp>
#include <iostream>

#define CHECK(expr)                                                                                          \
    do {                                                                                                     \
        if (!(expr)) {                                                                                       \
            std::cerr << __LINE__ << ": " #expr "\n";                                                        \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (0)

using namespace def;

int main() {
    LightMap map;
    const LightMap::View view{100, 40, 160, 80};
    const auto open = [](double, double) { return false; };
    const auto at = [&](std::span<const Color> colors, double x, double y) {
        const int column = int((x - view.left - map.offset_x()) / map.cell());
        const int row = int((y - view.top - map.offset_y()) / map.cell());
        return colors[std::size_t(row) * map.columns() + column];
    };
    // Without lamps and walls a room is lit evenly and the air does not shine.
    map.spread(view, {128, 64, 255}, {}, open);
    CHECK(map.offset_x() <= 0 && map.offset_x() + map.columns() * map.cell() >= view.width);
    CHECK(map.offset_y() <= 0 && map.offset_y() + map.rows() * map.cell() >= view.height);
    for (const auto color : map.shade()) CHECK((color == Color{128, 64, 255}));
    for (const auto color : map.haze()) CHECK((color == Color{0, 0, 0}));

    // A wall is darker inside than at its edge, and a lamp behind it gives less than one in the open.
    const auto right = [](double x, double) { return x >= 200; };
    const Lamp lamp{180, 80, 64, {255, 128, 0, 200}};
    map.spread(view, {100, 100, 100}, {&lamp, 1}, right);
    CHECK(at(map.shade(), 202, 110).g < at(map.shade(), 150, 110).g);
    CHECK(at(map.shade(), 250, 110).g < at(map.shade(), 210, 110).g);
    CHECK(at(map.shade(), 210, 80).r < at(map.shade(), 150, 80).r);
    CHECK(at(map.haze(), 178, 78).r > at(map.haze(), 178, 78).g && at(map.haze(), 178, 78).b == 0);

    // The shadow of a wall between two open places.
    const auto post = [](double x, double) { return x >= 190 && x < 206; };
    map.spread(view, {0, 0, 0}, {&lamp, 1}, post);
    const auto behind = at(map.shade(), 214, 80);
    map.spread(view, {0, 0, 0}, {&lamp, 1}, open);
    CHECK(behind.r < at(map.shade(), 214, 80).r && behind.r > 0);

    // Light stays in the world when the camera moves by less than a cell, and lamps beside the view count.
    const std::vector<Color> before(map.shade().begin(), map.shade().end());
    map.spread({101.5, 41.25, 160, 80}, {0, 0, 0}, {&lamp, 1}, open);
    CHECK(std::ranges::equal(before, map.shade()) && map.offset_x() == -5.5);
    const Lamp beside{80, 80, 64, {255, 255, 255, 255}};
    map.spread(view, {0, 0, 0}, {&beside, 1}, open);
    CHECK(at(map.shade(), 104, 80).r > 0 && at(map.shade(), 200, 80).r == 0);
    const Lamp far{1e300, -1e300, 64, {255, 255, 255, 255}};
    map.spread(view, {10, 10, 10}, {&far, 1}, open);
    CHECK((at(map.shade(), 180, 80) == Color{10, 10, 10}));
    bool invalid_view = false;
    try {
        map.spread({1e20, 0, 100, 100}, {}, {}, open);
    } catch (const std::invalid_argument&) {
        invalid_view = true;
    }
    CHECK(invalid_view);
    map.spread({-4.25, -2.5, 1, 1}, {20, 40, 60}, {}, open);
    CHECK(map.offset_x() == -3.75 - 4. && map.offset_y() == -5.5);
    CHECK(std::ranges::all_of(map.shade(), [](Color c) { return c == Color{20, 40, 60}; }));
    CHECK(std::ranges::all_of(map.haze(), [](Color c) { return c == Color{0, 0, 0}; }));

    // A flicker never makes a lamp stronger, and its end is dark.
    const PackLight torch{8, 4, 64, 50, {255, 200, 100, 200}};
    for (int i = 0; i < 100; ++i) {
        const auto now = pack_lamp(torch, 16, 32, i * .037, 7);
        CHECK(now.x == 24 && now.y == 36 && now.reach == 64 && now.color.a <= 200 && now.color.a >= 99);
    }
    CHECK(pack_lamp(torch, 0, 0, 1, 7, 0).color.a == 0);

    for (const auto& wrong : {Lamp{0, 0, 0, {}}, Lamp{NAN, 0, 8, {}}, Lamp{0, 0, 1e9, {}}}) {
        bool refused = false;
        try {
            map.spread(view, {}, {&wrong, 1}, open);
        } catch (const std::invalid_argument&) {
            refused = true;
        }
        CHECK(refused);
    }
    return 0;
}
