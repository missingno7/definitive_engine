#pragma once
#include <algorithm>
#include <functional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace def {
// Sheet coordinates are logical pixels, before replacement scaling.
// The caller identifies the last visible writer of each destination pixel.
struct TileGrid {
    int columns, rows, side;
    int factor(int w, int h, int max_scale) const {
        if (columns <= 0 || rows <= 0 || side <= 0 || w < 1 || h < 1 || w > 8192 || h > 8192 ||
            w / side < columns || h / side < rows)
            return 0;
        int n = w / (columns * side);
        return n >= 2 && n <= std::min(max_scale, 8) && w == columns * side * n && h == rows * side * n ? n
                                                                                                        : 0;
    }
};

// A negative source address retains the game pixel. map() returns
// tile * side * side + local_y * side + local_x for a visible tile.
// resolve() can look up the current palette or return a true-color texel.
template <class Pixel, class Source, class Map, class Resolve>
void expand_tiles(TileGrid grid, int scale, int w, int h, std::span<const Pixel> original,
                  std::span<const Source> sheet, Map map, Resolve resolve, std::vector<Pixel>& output) {
    if (scale < 2 || scale > 8 || w < 1 || h < 1 || w > 8192 / scale || h > 8192 / scale || grid.side < 1 ||
        grid.side > 8192 / scale || grid.columns < 1 || grid.rows < 1 ||
        grid.columns > 8192 / scale / grid.side || grid.rows > 8192 / scale / grid.side ||
        original.size() != std::size_t(w) * h)
        throw std::invalid_argument("invalid tile dimensions");
    const int unit = grid.side, area = unit * unit;
    const int pitch = grid.columns * unit * scale;
    if (sheet.size() != std::size_t(pitch) * grid.rows * unit * scale)
        throw std::invalid_argument("invalid tile sheet");
    auto overlaps = [&](auto input) {
        std::less<const void*> before;
        return !output.empty() && before(input.data(), output.data() + output.size()) &&
               before(output.data(), input.data() + input.size());
    };
    if (overlaps(original) || overlaps(sheet))
        throw std::invalid_argument("tile buffers overlap");
    output.resize(original.size() * scale * scale);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            int addr = map(x, y);
            if (addr >= grid.columns * grid.rows * area)
                throw std::out_of_range("tile address");
            int tile = std::max(addr, 0) / area;
            int sx = (tile % grid.columns * unit + addr % unit) * scale;
            int sy = (tile / grid.columns * unit + addr / unit % unit) * scale;
            for (int j = 0; j < scale; ++j) {
                auto* dst = output.data() + ((y * scale + j) * w + x) * scale;
                if (addr < 0)
                    std::fill_n(dst, scale, original[y * w + x]);
                else
                    for (int k = 0; k < scale; ++k)
                        dst[k] = resolve(sheet[(sy + j) * pitch + sx + k]);
            }
        }
}

// A loaded replacement binds a sheet to its logical grid. A rejected reload
// leaves the last good sheet available. Visibility and palette remain live.
template <class Texel> class TileReplacement {
public:
    bool load(TileGrid grid, int max_scale, int w, int h, std::vector<Texel> pixels) {
        const int density = grid.factor(w, h, max_scale);
        if (!density || pixels.size() != std::size_t(w) * h)
            return false;
        grid_ = grid;
        scale_ = density;
        sheet_ = std::move(pixels);
        return true;
    }

    int scale() const { return scale_; }

    template <class Pixel, class Map, class Resolve>
    void render(int w, int h, const std::vector<Pixel>& original, Map map, Resolve resolve,
                std::vector<Pixel>& output) const {
        if (sheet_.empty())
            throw std::logic_error("missing art sheet");
        expand_tiles<Pixel, Texel>(grid_, scale_, w, h, original, sheet_, map, resolve, output);
    }

private:
    TileGrid grid_{};
    int scale_ = 1;
    std::vector<Texel> sheet_;
};
} // namespace def
