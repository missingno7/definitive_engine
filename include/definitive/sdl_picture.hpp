#pragma once
#include "scaler.hpp"
#include <SDL3/SDL.h>
#include <memory>
#include <stdexcept>

namespace def::sdl {
inline bool fixed_display() {
    auto driver = SDL_GetCurrentVideoDriver();
    return driver && (std::string_view(driver) == "kmsdrm" || std::string_view(driver) == "android");
}
// Derived from pre2_definitive's screen_mode. A direct-display host has to
// choose a mode explicitly or SDL may select the nearest small window size.
inline void configure_display(SDL_Window* window) {
    if (!fixed_display() || std::string_view(SDL_GetCurrentVideoDriver()) != "kmsdrm")
        return;
    auto id = SDL_GetDisplayForWindow(window);
    auto desktop = SDL_GetDesktopDisplayMode(id);
    if (!desktop)
        return;
    auto selected = *desktop;
    if (selected.refresh_rate > 0 && selected.refresh_rate < 50) {
        int count = 0;
        auto modes = SDL_GetFullscreenDisplayModes(id, &count);
        for (int i = 0; modes && i < count; ++i) {
            auto& m = *modes[i];
            double ratio = double(m.w) * desktop->h / (double(m.h) * desktop->w);
            if (m.refresh_rate >= 50 && ratio > 0.99 && ratio < 1.01) {
                selected = m;
                break;
            }
        }
        SDL_free(modes);
    }
    if (SDL_SetWindowFullscreenMode(window, &selected))
        SDL_Log("Display %dx%d %.1f Hz", selected.w, selected.h, double(selected.refresh_rate));
}
// Upload only on content or filter changes. Both original and HD art draw
// into the caller's logical destination, independently of texture dimensions.
class Picture {
public:
    explicit Picture(SDL_Renderer* renderer) : renderer_(renderer) {}
    void upload(int w, int h, std::span<const Color> source, const Scaler& filter, bool hd = false) {
        static_assert(sizeof(Color) == 4);
        const Scaler pass = hd ? Scaler{"HD", 1, filter.sampling} : filter;
        auto pixels = prepare(pass, w, h, source, scratch_);
        w *= pass.factor;
        h *= pass.factor;
        if (!texture_ || texture_->w != w || texture_->h != h) {
            texture_.reset(
                SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, w, h));
            if (!texture_)
                throw std::runtime_error(SDL_GetError());
        }
        auto sampling = pass.sampling == Sampling::nearest ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR;
        if (!SDL_SetTextureScaleMode(texture_.get(), sampling) ||
            !SDL_UpdateTexture(texture_.get(), nullptr, pixels.data(), w * 4))
            throw std::runtime_error(SDL_GetError());
    }
    SDL_Texture* get() const { return texture_.get(); }
    void invalidate() { texture_.reset(); }

private:
    SDL_Renderer* renderer_;
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture_{nullptr, SDL_DestroyTexture};
    std::vector<Color> scratch_;
};
} // namespace def::sdl
