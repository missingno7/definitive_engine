#pragma once
#include "bitmap.hpp"
#include "media.hpp"
#include "tiles.hpp"
#include <SDL3/SDL.h>
#include <memory>
#include <utility>

namespace def::sdl {
using SurfacePtr = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;

// Preserve palette indices exactly. The game can change its palette every frame.
inline IndexedBitmap indexed_sheet(const char* path, TileGrid grid, int max_scale) {
    SurfacePtr src(SDL_LoadBMP(path), SDL_DestroySurface);
    if (!src || src->format != SDL_PIXELFORMAT_INDEX8 || !grid.factor(src->w, src->h, max_scale))
        return {};
    IndexedBitmap image{src->w, src->h, std::vector<std::uint8_t>(src->w * src->h)};
    for (int y = 0; y < src->h; ++y)
        std::copy_n(static_cast<const std::uint8_t*>(src->pixels) + y * src->pitch, src->w,
                    image.pixels.data() + y * src->w);
    return image;
}

struct OpaqueBitmap {
    int width = 0, height = 0;
    std::vector<Color> pixels;
};

// SDL_ConvertSurface also resolves a BMP's embedded palette, if present.
inline OpaqueBitmap opaque_sheet(const char* path, TileGrid grid, int max_scale) {
    static_assert(sizeof(Color) == 4);
    SurfacePtr src(SDL_LoadBMP(path), SDL_DestroySurface);
    if (!src || !grid.factor(src->w, src->h, max_scale))
        return {};
    SurfacePtr rgba(SDL_ConvertSurface(src.get(), SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    if (!rgba)
        return {};
    OpaqueBitmap image{src->w, src->h, std::vector<Color>(src->w * src->h)};
    for (int y = 0; y < src->h; ++y) {
        const auto* row = static_cast<const std::uint8_t*>(rgba->pixels) + y * rgba->pitch;
        for (int x = 0; x < src->w; ++x)
            image.pixels[y * src->w + x] = {row[x * 4], row[x * 4 + 1], row[x * 4 + 2], 255};
    }
    return image;
}

inline std::shared_ptr<const Image> cutout_bitmap(const char* path, int width, int height, Color key) {
    auto source = opaque_sheet(path, {width, height, 1}, 8);
    if (!source.width)
        return {};
    for (auto& pixel : source.pixels)
        if (pixel.r == key.r && pixel.g == key.g && pixel.b == key.b)
            pixel.a = 0;
    return std::make_shared<Image>(source.width, source.height, std::move(source.pixels));
}
} // namespace def::sdl
