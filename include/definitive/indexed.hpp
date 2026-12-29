#pragma once
#include "bytes.hpp"
#include "media.hpp"

namespace def {
// Expand a borrowed, tightly packed index buffer. Palette and output must be disjoint.
void resolve_indexed(ByteView indices, std::span<const Color> palette, std::span<Color> output);

// Persistent indexed layer for ordered tile, strip and bitmap text updates.
class Indexed {
public:
    Indexed(int w, int h);
    int width() const { return w_; }
    int height() const { return h_; }
    ByteView pixels() const { return data_; }
    void blit(int x, int y, int w, int h, ByteView source, int stride);
    void glyph(int x, int y, unsigned code, std::uint8_t ink, bool xor_ink = false);
    void resolve(std::span<const Color> palette, std::span<Color> output) const;

private:
    int w_, h_;
    std::vector<std::uint8_t> data_;
};
std::span<const Color, 16> ega_palette();
} // namespace def
