#include <array>
#include <definitive/clock.hpp>
#include <definitive/indexed.hpp>
#include <definitive/planar.hpp>
#include <definitive/pulse.hpp>
#include <stdexcept>

int main() {
    def::Indexed layer(8, 8);
    layer.glyph(0, 0, 219, 9);
    layer.glyph(0, 0, 'A', 7, true);
    std::array<def::Color, 64> colors{};
    layer.resolve(def::ega_palette(), colors);
    if (colors[0] != def::ega_palette()[9] || colors[3] != def::ega_palette()[14])
        return 1;
    std::array<std::uint8_t, 6> rows{1, 2, 9, 9, 3, 4};
    def::resolve_indexed(rows, def::ega_palette(), std::span(colors).first(6));
    if (colors[1] != def::ega_palette()[2] || colors[5] != def::ega_palette()[4])
        return 2;
    for (auto size : {5, 6}) {
        try {
            def::resolve_indexed(rows, def::ega_palette().first(9), std::span(colors).first(size));
            return 3;
        } catch (const std::invalid_argument&) {
        }
    }
    def::stamp(layer.surface(), 6, 6, {rows, 2, 2, 4});
    if (layer.pixels()[63] != 4 || layer.pixels()[54] != 1)
        return 1;
    def::stamp(layer.surface(), 7, 6, {rows, 2, 2, 4});
    if (layer.pixels()[55] != 1 || layer.pixels()[63] != 3 || layer.pixels()[62] != 3)
        return 1;
    def::Pulse wave;
    wave.set_frequency(12000);
    std::array<def::Stereo, 4> sound{};
    wave.render(std::span(sound).first(1), 0.25f);
    wave.render(std::span(sound).subspan(1), 0.25f);
    if (sound[0].left != 0.25f || sound[1].right != 0.25f || sound[2].left != -0.25f)
        return 1;
    wave.set_frequency(0);
    wave.render(sound, 0.5f);
    if (sound[0] != def::Stereo{})
        return 1;
    def::Clock a(60000, 1001), b(60000, 1001);
    for (int i = 0; i < 1001; ++i) {
        a.advance_ns(300000001);
        a.advance_ns(699999999);
    }
    if (a.target() != 60000 || a.target() != b.advance_ns(1001000000000ULL))
        return 1;
    def::Clock ms(1000);
    if (ms.fraction() != 0 || ms.advance_ns(500000) || ms.fraction() != 0.5 ||
        ms.advance_ns(499999) || ms.advance_ns(1) != 1 || ms.fraction() != 0 || ms.advance_ns(0) != 1)
        return 1;
    def::Clock rational(1193182, 32768);
    if (rational.advance_ns(1'000'000'000) != 36 || rational.fraction() != 13534.0 / 32768)
        return 1;
    def::Clock long_run(4000000000U);
    if (long_run.advance_ns(6000000000ULL) != 24000000000ULL)
        return 1;

    std::array<std::uint8_t, 12> padded{128, 128, 255, 1, 0, 255, 64, 128, 255, 1, 0, 255};
    auto p = def::unpack_planes(padded, 9, 2, 2, 3);
    if (p.size() != 18 || p[0] != 1 || p[1] != 2 || p[8] != 3 || p[16] != 3 || p[17] != 0)
        return 1;
    for (auto args : {std::array{9, 2, 2, 1}, std::array{8, 2, 9, 3}, std::array{9, 2, 2, 4}}) {
        try {
            def::unpack_planes(padded, args[0], args[1], args[2], args[3]);
            return 1;
        } catch (const std::invalid_argument&) {
        }
    }
}
