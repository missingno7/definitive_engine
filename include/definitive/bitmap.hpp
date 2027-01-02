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

// Where an image stands in a picture for art of another density. All of it is in pixels of the picture.
struct ArtPlace {
    int x, y, width, height;            // the part that is seen
    int art_width, art_height;          // of the whole image
    int from_x = 0, from_y = 0;         // the corner of the part in it
    bool mirror = false;                // the whole image, before the part is taken
};

// Calls put(offset in the picture, column, row) with the nearest pixel of the image for each pixel of the place, cut at the
// edges of the picture and of the art. Parts that meet in the art meet in the picture, at any two densities.
template <class Put>
void place_art(int picture_width, int picture_height, const ArtPlace& at, int image_width, int image_height, Put put) {
    if (at.art_width <= 0 || at.art_height <= 0 || image_width <= 0 || image_height <= 0) return;
    using Wide = std::int64_t;
    const auto left = std::max<Wide>({0, -Wide(at.x), -Wide(at.from_x)});
    const auto top = std::max<Wide>({0, -Wide(at.y), -Wide(at.from_y)});
    const auto right = std::min<Wide>({at.width, Wide(picture_width) - at.x, Wide(at.art_width) - at.from_x});
    const auto bottom = std::min<Wide>({at.height, Wide(picture_height) - at.y, Wide(at.art_height) - at.from_y});
    if (left >= right || top >= bottom) return;
    // The middle of a pixel, in halves of one.
    const Wide step = 2 * Wide(image_width), whole = 2 * Wide(at.art_width);
    const Wide start = (2 * (at.from_x + left) + 1) * image_width;
    const auto columns = step / whole, fraction = step % whole;
    for (auto j = top; j < bottom; ++j) {
        const int row = int((2 * (at.from_y + j) + 1) * image_height / (2 * Wide(at.art_height)));
        auto offset = std::size_t(at.y + j) * std::size_t(picture_width) + std::size_t(at.x + left);
        auto column = start / whole;
        for (auto rest = start % whole, i = left; i < right; ++i, ++offset) {
            put(offset, at.mirror ? image_width - 1 - int(column) : int(column), row);
            column += columns;
            rest += fraction;
            if (rest >= whole) {
                ++column;
                rest -= whole;
            }
        }
    }
}
} // namespace def
