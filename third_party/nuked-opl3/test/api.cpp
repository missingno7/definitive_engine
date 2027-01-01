#include "definitive/opl3.hpp"

#include <array>
#include <cstdio>
#include <stdexcept>

int main() {
    constexpr std::array setup{
        std::array{0x20, 0x21}, std::array{0x23, 0x22}, std::array{0x40, 0x20},
        std::array{0x43, 0x00}, std::array{0x60, 0xf3}, std::array{0x63, 0xf4},
        std::array{0x80, 0x35}, std::array{0x83, 0x36}, std::array{0xa0, 0x78},
        std::array{0xb0, 0x31},
    };
    for (const auto rate : {44100, 48000}) {
        def::Opl3 chip(rate);
        std::array<std::int16_t, 2400> samples{};
        chip.render_stereo(std::span(samples).first(10));
        for (const auto& reg : setup)
            chip.write(reg[0], reg[1], def::Opl3::Write::immediate);
        chip.render_stereo(std::span(samples).subspan(10, (701 - 5) * 2));
        chip.write(0xb0, 0x11);
        chip.render_stereo(std::span(samples).subspan(701 * 2));
        if (samples == decltype(samples){}) return 1;
        chip.reset(rate);
        chip.render_stereo(samples);
        if (samples != decltype(samples){}) return 1;
        try {
            chip.reset(0);
            return 1;
        } catch (const std::invalid_argument&) {}
    }
}
