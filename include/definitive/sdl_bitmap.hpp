#pragma once
#include <SDL3/SDL.h>
#include <memory>

namespace def::sdl {
using SurfacePtr = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;

inline SurfacePtr read_pixels(SDL_Renderer* renderer, const SDL_Rect* region = nullptr,
                              SDL_PixelFormat format = SDL_PIXELFORMAT_UNKNOWN) {
    SurfacePtr pixels(SDL_RenderReadPixels(renderer, region), SDL_DestroySurface);
    if (pixels && format != SDL_PIXELFORMAT_UNKNOWN)
        pixels.reset(SDL_ConvertSurface(pixels.get(), format));
    return pixels;
}

} // namespace def::sdl
