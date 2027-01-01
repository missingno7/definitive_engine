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

void stamp(IndexSurface dst, int x, int y, IndexView src, StampInk ink) {
    const auto [pixels, w, h, stride] = src;
    const auto [output, width, height] = dst;
    if (width <= 0 || height <= 0 || width > 8192 || height > 8192 ||
        output.size() != std::size_t(width) * height || w <= 0 || h <= 0 || h > 8192 ||
        stride < w || stride > 8192)
        throw std::invalid_argument("invalid indexed stamp dimensions");
    const auto required = std::size_t(h - 1) * stride + w;
    if (required > pixels.size() ||
        (ink.blend == IndexBlend::Mask ? required > ink.mask.size() : !ink.mask.empty()))
        throw std::invalid_argument("invalid indexed stamp storage");

    const bool plain = ink.blend == IndexBlend::Copy && !ink.transparent && !ink.silhouette &&
                       !ink.mirror && ink.write_mask == 255;
    const bool outside = x <= -w || y <= -h || x >= width || y >= height;
    if (plain && outside) return;
    const auto overlaps = [&](ByteView bytes) {
        const std::less<const void*> before;
        return !bytes.empty() && before(bytes.data(), output.data() + output.size()) &&
               before(output.data(), bytes.data() + bytes.size());
    };
    if (overlaps(pixels) || overlaps(ink.mask)) throw std::invalid_argument("overlapping indexed stamp");
    if (outside) return;

    const int left = std::max(0, -x), right = std::min(w, width - x);
    const auto rows = [&](auto draw) {
        for (int row = std::max(0, -y); row < std::min(h, height - y); ++row)
            draw(pixels.data() + row * stride, output.data() + (y + row) * width + (x + left), row);
    };
    if (plain) {
        rows([&](auto source, auto dest, int) { std::copy_n(source + left, right - left, dest); });
        return;
    }
    const auto apply = [&](auto join) {
        rows([&](auto source, auto dest, int row) {
            for (int col = left; col < right; ++col, ++dest) {
                const int from = ink.mirror ? w - 1 - col : col;
                const auto index = source[from];
                if (ink.transparent == index) continue;
                const auto value = ink.silhouette.value_or(index);
                auto result = join(*dest, value, row * stride + from);
                *dest = std::uint8_t((*dest & ~ink.write_mask) | (result & ink.write_mask));
            }
        });
    };
    switch (ink.blend) {
    case IndexBlend::Copy: apply([](auto, auto value, int) { return value; }); break;
    case IndexBlend::Xor: apply([](auto original, auto value, int) { return original ^ value; }); break;
    case IndexBlend::Mask: apply([&](auto original, auto value, int i) { return (original & ink.mask[i]) | value; }); break;
    default: throw std::invalid_argument("invalid indexed blend mode");
    }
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
