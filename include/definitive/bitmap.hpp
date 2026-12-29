#pragma once
#include "bytes.hpp"
#include <array>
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

// Copy an opaque source rectangle, clipping it to a tightly packed destination.
// The two buffers must be disjoint.
void copy_indexed(std::span<std::uint8_t> dest, int width, int height, int x, int y, ByteView source,
                  int columns, int rows, int stride);
} // namespace def
