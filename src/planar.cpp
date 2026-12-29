#include <algorithm>
#include <definitive/planar.hpp>
#include <functional>

namespace def {
namespace {
std::size_t plane_size(int width, int height, std::size_t planes, int stride) {
    if (width <= 0 || width > 8192 || height <= 0 || height > 8192 || planes < 1 || planes > 8 ||
        stride < (width + 7) / 8 || stride > 8192)
        throw std::invalid_argument("invalid planar dimensions or stride");
    return std::size_t(stride) * height;
}

void decode(std::span<const ByteView> planes, int width, int height, int stride,
            std::span<std::uint8_t> out) {
    std::fill(out.begin(), out.end(), 0);
    for (std::size_t bit = 0; bit < planes.size(); ++bit)
        for (int y = 0; y < height; ++y) {
            const auto* row = planes[bit].data() + y * stride;
            for (int x = 0; x < width; ++x)
                out[y * width + x] |= ((row[x / 8] >> (7 - x % 8)) & 1) << bit;
        }
}

struct Planes {
    std::array<ByteView, 8> views;
    Planes(ByteView data, int width, int height, int count, int stride) {
        const auto size = plane_size(width, height, count, stride);
        if (data.size() != size * count)
            throw std::invalid_argument("incorrect plane data length");
        for (int i = 0; i < count; ++i)
            views[i] = data.subspan(i * size, size);
    }
};
} // namespace

void unpack_planes_into(ByteView data, int width, int height, int planes, int stride,
                        std::span<std::uint8_t> pixels) {
    const Planes src(data, width, height, planes, stride);
    const std::less<const void*> before;
    if (pixels.size() != std::size_t(width) * height || (before(data.data(), pixels.data() + pixels.size()) &&
                                                         before(pixels.data(), data.data() + data.size())))
        throw std::invalid_argument("invalid planar output buffer");
    decode(std::span(src.views).first(planes), width, height, stride, pixels);
}

IndexedBitmap planar_bitmap(std::span<const ByteView> planes, int width, int height, int stride) {
    const auto size = plane_size(width, height, planes.size(), stride);
    for (auto plane : planes)
        if (plane.size() != size)
            throw std::invalid_argument("incorrect plane data length");
    IndexedBitmap image{width, height, std::vector<std::uint8_t>(width * height)};
    decode(planes, width, height, stride, image.pixels);
    return image;
}

IndexedBitmap planar_bitmap(ByteView data, int width, int height, int planes, int stride) {
    const Planes src(data, width, height, planes, stride);
    return planar_bitmap(std::span(src.views).first(planes), width, height, stride);
}

std::vector<std::uint8_t> unpack_planes(ByteView data, int width, int height, int planes, int stride) {
    return planar_bitmap(data, width, height, planes, stride).pixels;
}

IndexedBitmap row_planar_bitmap(ByteView data, int width, int height, int planes, int stride) {
    const auto size = plane_size(width, height, planes, stride);
    if (data.size() != size * planes)
        throw std::invalid_argument("incorrect row-planar data length");
    std::array<ByteView, 8> views;
    for (int bit = 0; bit < planes; ++bit)
        views[bit] = data.subspan(bit * stride);
    IndexedBitmap image{width, height, std::vector<std::uint8_t>(width * height)};
    decode(std::span(views).first(planes), width, height, planes * stride, image.pixels);
    return image;
}
} // namespace def
