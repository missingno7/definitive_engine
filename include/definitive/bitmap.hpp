#pragma once
#include "bytes.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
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

struct IndexSurface {
    std::span<std::uint8_t> pixels;
    int width, height;
};

struct IndexView {
    ByteView pixels;
    int width, height;
    int stride = width;
};

enum class IndexBlend { Copy, Xor, Mask };

struct StampInk {
    std::optional<std::uint8_t> transparent{};
    bool mirror = false;
    std::optional<std::uint8_t> silhouette{};
    std::uint8_t write_mask = 0xff;
    IndexBlend blend = IndexBlend::Copy;
    ByteView mask{}; // AND mask, with the same stride as the source.
};

// Clip after mirroring. Source storage and mask must be disjoint from the destination.
void stamp(IndexSurface, int x, int y, IndexView, StampInk = {});
} // namespace def
