#include <algorithm>
#include <definitive/indexed.hpp>
#include <stdexcept>

namespace def {
namespace {
#include "font8.inc"
}
std::span<const Color, 16> ega_palette() {
    static constexpr Color palette[] = {{0, 0, 0},     {0, 0, 170},    {0, 170, 0},    {0, 170, 170},
                                        {170, 0, 0},   {170, 0, 170},  {170, 85, 0},   {170, 170, 170},
                                        {85, 85, 85},  {85, 85, 255},  {85, 255, 85},  {85, 255, 255},
                                        {255, 85, 85}, {255, 85, 255}, {255, 255, 85}, {255, 255, 255}};
    return palette;
}

Indexed::Indexed(int w, int h) : w_(w), h_(h) {
    if (w <= 0 || h <= 0 || w > 8192 || h > 8192)
        throw std::invalid_argument("invalid layer dimensions");
    data_.resize(w * h);
}

void Indexed::blit(int x, int y, int w, int h, ByteView src, int stride) {
    if (w <= 0 || h <= 0 || x < 0 || y < 0 || x > w_ - w || y > h_ - h || stride < w || stride > 8192 ||
        std::size_t(h - 1) * stride + w > src.size())
        throw std::invalid_argument("invalid indexed blit");
    for (int row = 0; row < h; ++row)
        std::copy_n(src.begin() + row * stride, w, data_.begin() + (y + row) * w_ + x);
}

void Indexed::glyph(int x, int y, unsigned code, std::uint8_t ink, bool xor_ink) {
    if (x < 0 || y < 0 || x > w_ - 8 || y > h_ - 8 || (code >= 128 && code != 219))
        throw std::invalid_argument("invalid 8x8 glyph");
    for (int j = 0; j < 8; ++j) {
        auto bits = code == 219 ? 0xff : glyphs[code][j];
        for (int i = 0; i < 8; ++i) {
            auto& dst = data_[(y + j) * w_ + x + i];
            auto c = (bits & (128 >> i)) ? ink : 0;
            dst = xor_ink ? dst ^ c : c;
        }
    }
}

void Indexed::resolve(std::span<const Color> palette, std::span<Color> out) const {
    if (out.size() != data_.size())
        throw std::invalid_argument("wrong color buffer size");
    for (std::size_t i = 0; i < out.size(); ++i) {
        if (data_[i] >= palette.size())
            throw std::invalid_argument("palette index overflow");
        out[i] = palette[data_[i]];
    }
}
} // namespace def
