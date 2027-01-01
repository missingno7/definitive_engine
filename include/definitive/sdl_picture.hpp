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
namespace detail {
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
} // namespace detail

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
        update(w, h, SDL_PIXELFORMAT_RGBA32, pass.sampling, pixels.data());
        if (!SDL_SetTextureBlendMode(texture_.get(), SDL_BLENDMODE_BLEND))
            throw std::runtime_error(SDL_GetError());
    }

    // Opaque 0xXXRRGGBB words. Only CPU expansion filters need RGBA staging.
    // A nonzero serial must change with the source contents.
    void upload_xrgb(int w, int h, std::span<const std::uint32_t> source, Filter filter,
                     bool hd, std::uint64_t serial) {
        if (w <= 0 || h <= 0 || source.size() != std::size_t(w) * std::size_t(h))
            throw std::invalid_argument("invalid XRGB frame");
        if (serial && texture_ && serial == serial_ && filter == filter_ && hd == hd_ &&
            w == source_w_ && h == source_h_) return;
        const auto& pass = scaler(filter);
        if (hd || pass.factor == 1) {
            update(w, h, SDL_PIXELFORMAT_XRGB8888, pass.sampling, source.data());
        } else {
            converted_.resize(source.size());
            for (std::size_t i = 0; i < source.size(); ++i) {
                const auto rgb = source[i];
                converted_[i] = {std::uint8_t(rgb >> 16), std::uint8_t(rgb >> 8), std::uint8_t(rgb), 255};
            }
            upload(w, h, converted_, pass);
        }
        if (!SDL_SetTextureBlendMode(texture_.get(), SDL_BLENDMODE_NONE))
            throw std::runtime_error(SDL_GetError());
        serial_ = serial;
        filter_ = filter;
        hd_ = hd;
        source_w_ = w;
        source_h_ = h;
    }
    SDL_Texture* get() const { return texture_.get(); }
    void invalidate() { texture_.reset(); }

private:
    void update(int w, int h, SDL_PixelFormat format, Sampling mode, const void* pixels) {
        serial_ = 0;
        if (!texture_ || texture_->w != w || texture_->h != h || texture_->format != format) {
            texture_.reset(
                SDL_CreateTexture(renderer_, format, SDL_TEXTUREACCESS_STREAMING, w, h));
            if (!texture_)
                throw std::runtime_error(SDL_GetError());
        }
        auto sampling = mode == Sampling::nearest ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR;
        if (!SDL_SetTextureScaleMode(texture_.get(), sampling) ||
            !SDL_UpdateTexture(texture_.get(), nullptr, pixels, w * 4))
            throw std::runtime_error(SDL_GetError());
    }
    std::uint64_t serial_{};
    Filter filter_{};
    bool hd_{};
    int source_w_{}, source_h_{};
    std::vector<Color> converted_;
    SDL_Renderer* renderer_;
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture_{nullptr, SDL_DestroyTexture};
    std::vector<Color> scratch_;
};
} // namespace def::sdl
