#pragma once
#include "bytes.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace def {
// Palette indices in top-down rows. The draw pass supplies the palette and
// decides whether a particular index is transparent.
struct IndexedBitmap {
    int width = 0, height = 0;
    std::vector<std::uint8_t> pixels;

    std::uint8_t at(int x, int y) const { return pixels[std::size_t(y) * width + x]; }
};

// Keep fixed-size tiles contiguous, including when a level owns thousands of them.
template <int Side> struct IndexedTile {
    static_assert(Side > 0 && Side <= 8192);
    std::array<std::uint8_t, Side * Side> pixels{};
    bool operator==(const IndexedTile&) const = default;
};

template <int Side> struct IndexedTiles {
    std::vector<IndexedTile<Side>> tiles;
};

// Render a pixel-sized view of a tile map into a tightly packed indexed image.
// The lookup returns a pointer to a tile in top-down row order. It is called
// once per tile that intersects both the map and viewport. Missing tiles and
// pixels outside the map stay palette index zero.
template <int Side, class Lookup>
IndexedBitmap tile_region(int columns, int rows, int world_x, int world_y, int width, int height,
                          Lookup&& lookup) {
    static_assert(Side > 0 && Side <= 8192);
    if (columns <= 0 || rows <= 0 || columns > 8192 || rows > 8192 || width <= 0 || height <= 0 ||
        width > 8192 || height > 8192)
        throw std::invalid_argument("invalid indexed tile region dimensions");

    IndexedBitmap output{width, height, std::vector<std::uint8_t>(std::size_t(width) * height)};
    const auto left = std::max<std::int64_t>(0, world_x);
    const auto top = std::max<std::int64_t>(0, world_y);
    const auto right = std::min<std::int64_t>(std::int64_t(columns) * Side,
                                               std::int64_t(world_x) + width);
    const auto bottom = std::min<std::int64_t>(std::int64_t(rows) * Side,
                                                std::int64_t(world_y) + height);
    if (left >= right || top >= bottom)
        return output;

    const int first_column = int(left / Side);
    const int last_column = int((right - 1) / Side);
    const int first_row = int(top / Side);
    const int last_row = int((bottom - 1) / Side);
    for (int row = first_row; row <= last_row; ++row) {
        const auto tile_top = std::int64_t(row) * Side;
        const int source_y = int(std::max(top, tile_top) - tile_top);
        const int source_bottom = int(std::min(bottom, tile_top + Side) - tile_top);
        for (int column = first_column; column <= last_column; ++column) {
            const auto tile_left = std::int64_t(column) * Side;
            const int source_x = int(std::max(left, tile_left) - tile_left);
            const int source_right = int(std::min(right, tile_left + Side) - tile_left);
            const IndexedTile<Side>* tile = lookup(column, row);
            if (!tile)
                continue;
            const int destination_x = int(tile_left + source_x - world_x);
            const int destination_y = int(tile_top + source_y - world_y);
            for (int y = source_y; y < source_bottom; ++y) {
                const auto* source = tile->pixels.data() + y * Side + source_x;
                auto* destination = output.pixels.data() + (destination_y + y - source_y) * width + destination_x;
                std::copy_n(source, source_right - source_x, destination);
            }
        }
    }
    return output;
}

// Copy an opaque source rectangle, clipping it to a tightly packed destination.
// The two buffers must be disjoint.
void copy_indexed(std::span<std::uint8_t> dest, int width, int height, int x, int y, ByteView source,
                  int columns, int rows, int stride);
} // namespace def
