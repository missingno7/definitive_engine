#pragma once

#include "bitmap.hpp"
#include "media.hpp"
#include <climits>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>

namespace def {

// Own imported palette-indexed images. A published entry never changes, and
// inserting another ID does not invalidate pointers returned by find().
class IndexedCatalog {
public:
    void add(std::uint64_t id, int width, int height, ByteView pixels);
    const IndexedBitmap* find(std::uint64_t id) const noexcept;
    std::size_t size() const noexcept { return images_.size(); }

private:
    std::map<std::uint64_t, IndexedBitmap> images_;
};

struct IndexSurface {
    std::span<std::uint8_t> pixels;
    int width;
    int height;
};

enum class IndexBlend { Copy, Xor, Mask };

// Ignore storage padding when building a texture. Palette alpha can mark a
// transparent index. Nonzero mask pixels leave the background visible.
Sprite indexed_sprite(const IndexedBitmap& image, int width, int height, std::span<const Color> palette,
                      const IndexedBitmap* mask = nullptr);

// Draw a bitmap at x,y. rows selects a prefix of source rows, or -1 for all
// rows. top and bottom clip destination rows before horizontal spill. With
// linear_spill, off-screen x positions address adjacent framebuffer rows,
// as in hardware routines that walk a contiguous framebuffer.
void stamp(IndexSurface destination, int x, int y, const IndexedBitmap& image,
           IndexBlend blend = IndexBlend::Copy, const IndexedBitmap* mask = nullptr, int rows = -1,
           int top = 0, int bottom = INT_MAX, bool linear_spill = false);

} // namespace def
