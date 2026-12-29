#include "scr.hpp"
#include <utility>

namespace vlak {
def::Image decode(def::ByteView bytes, Kind kind) {
    // Vlak upstream SCR, plane-major. The title is a 256x16 strip.
    const int width = kind == Kind::tile ? 16 : 256;
    const int stride = width / 8;
    const int plane_size = stride * 16;
    if (bytes.size() != std::size_t(4 * plane_size))
        throw std::invalid_argument("wrong Vlak SCR size for selected kind");

    std::vector<std::uint8_t> indices(width * 16);
    for (int p = 0; p < 4; ++p) {
        for (int row = 0; row < 16; ++row) {
            for (int x = 0; x < width; x += 16) {
                auto word = def::be16(bytes, p * plane_size + row * stride + x / 8);
                for (int bit = 0; bit < 16; ++bit)
                    indices[row * width + x + bit] |= ((word >> (15 - bit)) & 1) << p;
            }
        }
    }
    // SCR stores no palette. Use a conventional EGA preview, opaque index zero.
    std::vector<def::Color> palette;
    for (int i = 0; i < 16; ++i) {
        auto channel = [i](int bit) { return std::uint8_t((i & bit ? 170 : 0) + (i & 8 ? 85 : 0)); };
        palette.push_back({channel(4), i == 6 ? std::uint8_t(85) : channel(2), channel(1)});
    }
    return {width, 16, std::move(indices), std::move(palette)};
}
} // namespace vlak
