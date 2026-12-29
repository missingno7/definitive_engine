#pragma once
#include "bitmap.hpp"

namespace def {
// Plane 0 is the least significant bit. Each row is MSB first, with optional
// padding at the right. All rows of a plane precede the next plane.
std::vector<std::uint8_t> unpack_planes(ByteView data, int width, int height, int planes, int stride);
// For images split across input files. Each plane has stride * height bytes.
IndexedBitmap planar_bitmap(std::span<const ByteView> planes, int width, int height, int stride);
IndexedBitmap planar_bitmap(ByteView data, int width, int height, int planes, int stride);
// Each scanline contains one row from each plane, in bit order.
// The stride includes padding for one plane, not the entire scanline.
IndexedBitmap row_planar_bitmap(ByteView data, int width, int height, int planes, int stride);

void unpack_planes_into(ByteView data, int width, int height, int planes, int stride,
                        std::span<std::uint8_t> pixels);

// Each tile stores all its planes before the next tile begins.
template <int Side> IndexedTiles<Side> planar_tiles(ByteView data, int planes) {
    if (planes < 1 || planes > 8)
        throw std::invalid_argument("invalid plane count");
    constexpr int stride = (Side + 7) / 8;
    const std::size_t bytes = std::size_t(stride) * Side * planes;
    if (data.empty() || data.size() % bytes)
        throw std::invalid_argument("incomplete tile sheet");
    IndexedTiles<Side> sheet;
    sheet.tiles.resize(data.size() / bytes);
    for (auto& tile : sheet.tiles) {
        unpack_planes_into(data.first(bytes), Side, Side, planes, stride, tile.pixels);
        data = data.subspan(bytes);
    }
    return sheet;
}
} // namespace def
