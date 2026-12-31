#include <algorithm>
#include <definitive/bitmap.hpp>
#include <definitive/indexed.hpp>
#include <definitive/ui_canvas.hpp>
#include <functional>
#include <stdexcept>

namespace def {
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

void copy_indexed(std::span<std::uint8_t> dst, int width, int height, int x, int y, ByteView src, int w,
                  int h, int stride) {
    if (width <= 0 || height <= 0 || width > 8192 || height > 8192 ||
        dst.size() != std::size_t(width) * height || w <= 0 || h <= 0 || h > 8192 || stride < w ||
        stride > 8192 || std::size_t(h - 1) * stride + w > src.size())
        throw std::invalid_argument("invalid indexed blit");
    if (x <= -w || y <= -h || x >= width || y >= height)
        return;
    std::less<const void*> before;
    if (before(src.data(), dst.data() + dst.size()) && before(dst.data(), src.data() + src.size()))
        throw std::invalid_argument("overlapping indexed blit");
    const int left = std::max(0, -x), right = std::min(w, width - x);
    for (int row = std::max(0, -y); row < std::min(h, height - y); ++row)
        std::copy_n(src.data() + row * stride + left, right - left,
                    dst.data() + (y + row) * width + (x + left));
}

void Indexed::blit(int x, int y, int w, int h, ByteView src, int stride) {
    if (w <= 0 || h <= 0 || x < 0 || y < 0 || x > w_ - w || y > h_ - h)
        throw std::invalid_argument("blit outside layer");
    copy_indexed(data_, w_, h_, x, y, src, w, h, stride);
}

void Indexed::glyph(int x, int y, unsigned code, std::uint8_t ink, bool xor_ink) {
    if (x < 0 || y < 0 || x > w_ - 8 || y > h_ - 8 || (code >= 128 && code != 219))
        throw std::invalid_argument("invalid 8x8 glyph");
    for (int j = 0; j < 8; ++j) {
        auto bits = code == 219 ? 0xff : font8[code][j];
        for (int i = 0; i < 8; ++i) {
            auto& dst = data_[(y + j) * w_ + x + i];
            auto c = (bits & (128 >> i)) ? ink : 0;
            dst = xor_ink ? dst ^ c : c;
        }
    }
}

void Indexed::resolve(std::span<const Color> palette, std::span<Color> out) const {
    resolve_indexed(data_, palette, out);
}

void resolve_indexed(ByteView indices, std::span<const Color> palette, std::span<Color> out) {
    if (out.size() != indices.size())
        throw std::invalid_argument("wrong color buffer size");
    for (std::size_t i = 0; i < out.size(); ++i) {
        if (indices[i] >= palette.size())
            throw std::invalid_argument("palette index overflow");
        out[i] = palette[indices[i]];
    }
}
} // namespace def
