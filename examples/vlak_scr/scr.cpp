#include "scr.hpp"
#include <definitive/indexed.hpp>
#include <definitive/planar.hpp>
#include <utility>

namespace vlak {
def::Image decode(def::ByteView bytes, Kind kind) {
    // Vlak upstream SCR, plane-major. The title is a 256x16 strip.
    const int width = kind == Kind::tile ? 16 : 256;
    auto indices = def::unpack_planes(bytes, width, 16, 4, width / 8);
    // SCR stores no palette. Use a conventional EGA preview, opaque index zero.
    auto palette = def::ega_palette();
    return {width, 16, std::move(indices), {palette.begin(), palette.end()}};
}
} // namespace vlak
