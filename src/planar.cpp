#include <definitive/planar.hpp>

namespace def {
std::vector<std::uint8_t> unpack_planes(ByteView data, int width, int height, int planes, int stride) {
    if (width <= 0 || width > 8192 || height <= 0 || height > 8192 || planes < 1 || planes > 8 ||
        stride < (width + 7) / 8 || stride > 8192)
        throw std::invalid_argument("invalid planar dimensions or stride");
    if (data.size() != std::size_t(stride) * height * planes)
        throw std::invalid_argument("incorrect plane data length");
    std::vector<std::uint8_t> out(width * height);
    for (int p = 0; p < planes; ++p) {
        for (int y = 0; y < height; ++y) {
            auto row = data.subspan((p * height + y) * stride, stride);
            for (int x = 0; x < width; ++x)
                out[y * width + x] |= ((row[x / 8] >> (7 - x % 8)) & 1) << p;
        }
    }
    return out;
}
} // namespace def
