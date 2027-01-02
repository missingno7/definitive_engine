#include <definitive/screen_effects.hpp>
#include <iostream>

#define CHECK(expr)                                                                                          \
    do {                                                                                                     \
        if (!(expr)) {                                                                                       \
            std::cerr << __LINE__ << ": " #expr "\n";                                                        \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (0)

using namespace def;
namespace {
constexpr std::uint32_t red = 0xffff0000, black = 0xff000000, blue = 0xff0000ff;
template<class Call>
bool refuses(const Call& call) {
    try {
        call();
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}
} // namespace

int main() {
    // Every mix is the rounded one in each channel, and its ends are exact.
    for (int a = 0; a < 256; a += 5)
        for (int b = 0; b < 256; b += 3)
            for (int part = 0; part <= 256; part += 32) {
                const auto grey = [](int v) { return 0xff000000u | std::uint32_t(v) * 0x010101u; };
                CHECK(detail::mix_xrgb(grey(a), grey(b), part) == grey((a * (256 - part) + b * part + 128) >> 8));
            }

    // The same circle at every density: its area grows with the square, its edge is one pixel of the picture wide.
    for (const int density : {1, 2, 4, 8}) {
        ScreenSize size{64, 48};
        std::vector<std::uint32_t> picture(size.pixels(), red), spare;
        enlarge_screen(picture, size, density, spare);
        CHECK(size.density == density && picture.size() == size.pixels());
        mask_screen(std::span(picture), size, inside_circle(32, 24, 17.5), black);
        double area = 0;
        std::size_t edge = 0;
        for (const auto pixel : picture) {
            area += (pixel >> 16 & 255) / 255.;
            edge += pixel != red && pixel != black;
        }
        area /= density * density;
        CHECK(std::abs(area - 3.14159265 * 17.5 * 17.5) < 2);
        CHECK(edge > 0 && edge < std::size_t(2 * 3.15 * 18.5 * density * 1.5));
        CHECK(picture.front() == black && picture[(24 * 64 * density + 32) * std::size_t(density)] == red);
    }
    // A whole step of a wipe is exact: the edge lies between two pixels.
    {
        ScreenSize size{8, 4, 2};
        std::vector<std::uint32_t> picture(size.pixels(), red), other(size.pixels(), blue);
        mask_screen(std::span(picture), size, inside_box(2, 0, 6, 4), [&](std::size_t at) { return other[at]; });
        for (std::size_t i = 0; i < picture.size(); ++i) {
            const int x = int(i % 16);
            CHECK(picture[i] == (x >= 4 && x < 12 ? red : blue));
        }
    }
    // Art that is denser than asked stays.
    {
        ScreenSize size{2, 1, 4};
        std::vector<std::uint32_t> picture(size.pixels(), red), spare;
        enlarge_screen(picture, size, 2, spare);
        CHECK(size.density == 4 && picture.size() == 32);
    }
    {
        std::vector<std::uint32_t> old{red, black}, next{blue, blue};
        auto half = old;
        blend_screens(half, next, .5);
        CHECK(half[0] == 0xff800080 && half[1] == 0xff000080);
        auto none = old, all = old;
        blend_screens(none, next, 0);
        blend_screens(all, next, 1);
        CHECK(none == old && all == next);
        CHECK(refuses([&] { blend_screens(none, std::span(next).first(1), 0); }));
    }
    // A picture that leaves to the left by half a pixel of the game. Marks are copied as they are.
    {
        const ScreenSize size{3, 1, 2};
        const std::vector<std::uint16_t> source{1, 2, 3, 4, 5, 6, 1, 2, 3, 4, 5, 6};
        std::vector<std::uint16_t> out(source.size());
        const auto read = read_screen(std::span(source), size, std::uint16_t(9));
        const auto half = [](double x, double y) { return std::optional(Point2{x + .5, y}); };
        bend_screen(std::span(out), size, {0, 0, 3, 1}, half, read);
        CHECK((out == std::vector<std::uint16_t>{2, 3, 4, 5, 6, 9, 2, 3, 4, 5, 6, 9}));
        // Only the part, also if it reaches over the edge, and only where there is a place to see.
        auto some = source;
        bend_screen(std::span(some), size, {1, -4, 9, 9}, half, read);
        CHECK((some == std::vector<std::uint16_t>{1, 2, 4, 5, 6, 9, 1, 2, 4, 5, 6, 9}));
        some = source;
        bend_screen(std::span(some), size, {0, 0, 3, 1},
                    [](double x, double) { return x < 1 ? std::optional(Point2{2, 0}) : std::nullopt; }, read);
        CHECK((some == std::vector<std::uint16_t>{5, 5, 3, 4, 5, 6, 5, 5, 3, 4, 5, 6}));
        CHECK(refuses([&] { read_screen(std::span(source).first(3), size, std::uint16_t(0)); }));
        CHECK(refuses([&] { bend_screen(std::span(out).first(3), size, {0, 0, 3, 1}, half, read); }));
    }
    return 0;
}
