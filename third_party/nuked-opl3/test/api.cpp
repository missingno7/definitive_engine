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
        def::Opl3 scheduled(rate), sequential(rate), mono(rate);
        for (auto* chip : {&scheduled, &mono}) {
            chip->write_at(701, 0xb0, 0x11);
            for (const auto& reg : setup) {
                chip->write_at(5, reg[0], reg[1], def::Opl3::Write::immediate);
            }
        }
        std::array<std::int16_t, 2400> expected{}, actual{};
        sequential.render_stereo(std::span(expected).first(10));
        for (const auto& reg : setup) {
            sequential.write(reg[0], reg[1], def::Opl3::Write::immediate);
        }
        sequential.render_stereo(std::span(expected).subspan(10, (701 - 5) * 2));
        sequential.write(0xb0, 0x11);
        sequential.render_stereo(std::span(expected).subspan(701 * 2));
        scheduled.render_stereo(actual);
        if (actual != expected || scheduled.frame() != 1200 || actual == decltype(actual){}) {
            std::fputs("scheduled stereo differs from successive writes\n", stderr);
            return 1;
        }
        std::array<std::int16_t, 1200> summed{};
        mono.render_mono(summed);
        for (std::size_t i = 0; i < summed.size(); ++i) {
            if (summed[i] != (int(expected[i * 2]) + expected[i * 2 + 1]) / 2) {
                return 1;
            }
        }
        scheduled.write_at(1400, 0xb0, 0x31);
        scheduled.reset(rate);
        std::array<std::int16_t, 1500> silence{};
        scheduled.render_mono(silence);
        if (silence != decltype(silence){} || scheduled.frame() != 1500) {
            return 1;
        }
        try {
            scheduled.reset(0);
            return 1;
        } catch (const std::invalid_argument&) {
            if (scheduled.frame() != 1500) {
                return 1;
            }
        }
    }
}
