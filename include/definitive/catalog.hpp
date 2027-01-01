#pragma once

#include "bitmap.hpp"
#include "media.hpp"
#include <climits>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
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

// Ignore storage padding when building a texture. Palette alpha can mark a
// transparent index. Nonzero mask pixels leave the background visible.
Sprite indexed_sprite(const IndexedBitmap& image, int width, int height, std::span<const Color> palette,
                      const IndexedBitmap* mask = nullptr);

} // namespace def
