#pragma once

#include "overlay.hpp"
#include <SDL3/SDL.h>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>

namespace def::sdl {

// Straight-alpha ARGB in UI coordinates. The output covers the entire window,
// regardless of the viewport, filtering or density of the picture underneath.
// Keep the renderer alive until the overlay has been invalidated or destroyed.
class BitmapOverlay {
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture_{nullptr, SDL_DestroyTexture};
    std::uint64_t version_{};

public:
    void invalidate() { texture_.reset(); }

    // Versions identify content, including zero. A failed upload must be retried
    // even when the next draw has the same version and dimensions.
    bool draw(SDL_Renderer* renderer, int output_width, int output_height, const UiLayer& layer) {
        return draw_at(renderer, {0, 0, float(output_width), float(output_height)}, layer);
    }

    bool draw_at(SDL_Renderer* renderer, const SDL_FRect& destination, const UiLayer& layer) {
        const auto width = layer.width;
        const auto height = layer.height;
        const auto argb = layer.argb;
        const auto version = layer.version;
        if (width <= 0 || height <= 0 || width > std::numeric_limits<int>::max() / 4 ||
            argb.size() / static_cast<std::size_t>(width) < static_cast<std::size_t>(height))
            return SDL_SetError("Invalid bitmap overlay extent");
        if (!texture_ || texture_->w != width || texture_->h != height ||
            SDL_GetRendererFromTexture(texture_.get()) != renderer) {
            invalidate();
            texture_.reset(SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                             SDL_TEXTUREACCESS_STREAMING, width, height));
            if (!texture_) return false;
            if (!SDL_SetTextureScaleMode(texture_.get(), SDL_SCALEMODE_NEAREST) ||
                !SDL_SetTextureBlendMode(texture_.get(), SDL_BLENDMODE_BLEND)) {
                invalidate();
                return false;
            }
            version_ = version - 1;
        }
        if (version_ != version) {
            if (!SDL_UpdateTexture(texture_.get(), nullptr, argb.data(), width * 4)) {
                invalidate();
                return false;
            }
            version_ = version;
        }
        return SDL_RenderTexture(renderer, texture_.get(), nullptr, &destination);
    }
};
} // namespace def::sdl
