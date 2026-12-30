#pragma once

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <vector>

namespace def::sdl {

// A row map has one entry per logical output row. Each entry selects a source
// row, while -1 leaves that output row transparent. Build maps from the game's
// logical dimensions and reuse them at any render-target resolution.
using VerticalRowMap = std::vector<int>;

inline VerticalRowMap centered_squeeze_rows(int logical_height, int shown_rows) {
    if (logical_height <= 0 || shown_rows < 0 || shown_rows > logical_height)
        throw std::invalid_argument("invalid squeeze height");
    VerticalRowMap rows(static_cast<std::size_t>(logical_height), -1);
    const int top = (logical_height - shown_rows) / 2;
    for (int y = 0; y < shown_rows; ++y)
        rows[static_cast<std::size_t>(top + y)] = int((std::int64_t(y) * logical_height) / shown_rows);
    return rows;
}

// Owns one frozen full-resolution scene. Render the complete game scene,
// including its game HUD and HD replacements, to this target before presenting
// a transition. System UI is drawn afterward to remain undistorted.
class FrozenScene {
public:
    FrozenScene(SDL_Renderer* renderer, int width, int height)
        : renderer_(renderer), width_(width), height_(height),
          texture_(
              SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, width, height),
              SDL_DestroyTexture) {
        if (!renderer || width <= 0 || height <= 0 || !texture_)
            throw std::runtime_error(SDL_GetError());
        if (!SDL_SetTextureBlendMode(texture_.get(), SDL_BLENDMODE_NONE) ||
            !SDL_SetTextureScaleMode(texture_.get(), SDL_SCALEMODE_NEAREST))
            throw std::runtime_error(SDL_GetError());
    }

    SDL_Texture* target() const { return texture_.get(); }
    int width() const { return width_; }
    int height() const { return height_; }

    // Present all rows, or an exact logical row map, into destination. A
    // partially visible map preserves source detail by sampling the original
    // frozen texture directly rather than repeatedly resizing prior frames.
    void draw(SDL_Renderer* renderer, SDL_FRect destination, std::span<const int> row_map = {}) const {
        if (!renderer || destination.w <= 0 || destination.h <= 0)
            throw std::invalid_argument("invalid frozen-scene destination");
        if (row_map.empty()) {
            if (!SDL_RenderTexture(renderer, texture_.get(), nullptr, &destination))
                throw std::runtime_error(SDL_GetError());
            return;
        }
        {
            for (std::size_t y = 0; y < row_map.size(); ++y) {
                const int source_y = row_map[y];
                if (source_y < -1 || source_y >= static_cast<int>(row_map.size()))
                    throw std::invalid_argument("invalid frozen-scene row map");
            }
        }
        const int logical_height = static_cast<int>(row_map.size());
        for (int y = 0; y < logical_height; ++y) {
            const int mapped = row_map[static_cast<std::size_t>(y)];
            if (mapped < 0)
                continue;
            const int source_top = static_cast<int>((std::int64_t(mapped) * height_) / logical_height);
            const int source_bottom = static_cast<int>((std::int64_t(mapped + 1) * height_) / logical_height);
            SDL_FRect source{0, float(source_top), float(width_),
                             float(std::max(1, source_bottom - source_top))};
            const float top = std::round(destination.h * y / logical_height);
            const float bottom = std::round(destination.h * (y + 1) / logical_height);
            if (bottom <= top)
                continue;
            SDL_FRect dest{destination.x, destination.y + top, destination.w, bottom - top};
            if (!SDL_RenderTexture(renderer, texture_.get(), &source, &dest))
                throw std::runtime_error(SDL_GetError());
        }
    }

    // Enhanced mode scales the frozen full-resolution image continuously and
    // samples it linearly. The destination remains the whole output viewport.
    void squeeze(SDL_Renderer* renderer, SDL_FRect destination, double fraction) const {
        if (!renderer || destination.w <= 0 || destination.h <= 0 || !std::isfinite(fraction) ||
            fraction < 0 || fraction > 1)
            throw std::invalid_argument("invalid squeeze parameters");
        SDL_ScaleMode previous{};
        if (!SDL_GetTextureScaleMode(texture_.get(), &previous) ||
            !SDL_SetTextureScaleMode(texture_.get(), SDL_SCALEMODE_LINEAR))
            throw std::runtime_error(SDL_GetError());
        const float h = destination.h * static_cast<float>(fraction);
        SDL_FRect output{destination.x, destination.y + (destination.h - h) * 0.5f, destination.w, h};
        const bool ok = h == 0 || SDL_RenderTexture(renderer, texture_.get(), nullptr, &output);
        const bool restored = SDL_SetTextureScaleMode(texture_.get(), previous);
        if (!ok || !restored)
            throw std::runtime_error(SDL_GetError());
    }

    template <class DrawScene> void capture(DrawScene&& draw_scene) {
        SDL_Texture* previous = SDL_GetRenderTarget(renderer_);
        SDL_Rect viewport{};
        const bool viewport_set = SDL_RenderViewportSet(renderer_);
        if (viewport_set && !SDL_GetRenderViewport(renderer_, &viewport))
            throw std::runtime_error(SDL_GetError());
        const bool clip_enabled = SDL_RenderClipEnabled(renderer_);
        SDL_Rect clip{};
        if (clip_enabled && !SDL_GetRenderClipRect(renderer_, &clip))
            throw std::runtime_error(SDL_GetError());
        float scale_x{}, scale_y{};
        if (!SDL_GetRenderScale(renderer_, &scale_x, &scale_y))
            throw std::runtime_error(SDL_GetError());
        auto restore = [&] {
            if (!SDL_SetRenderTarget(renderer_, previous) ||
                !SDL_SetRenderViewport(renderer_, viewport_set ? &viewport : nullptr) ||
                !SDL_SetRenderScale(renderer_, scale_x, scale_y) ||
                !SDL_SetRenderClipRect(renderer_, clip_enabled ? &clip : nullptr))
                throw std::runtime_error(SDL_GetError());
        };
        if (!SDL_SetRenderTarget(renderer_, texture_.get()) || !SDL_SetRenderViewport(renderer_, nullptr) ||
            !SDL_SetRenderScale(renderer_, 1, 1) || !SDL_SetRenderClipRect(renderer_, nullptr)) {
            restore();
            throw std::runtime_error(SDL_GetError());
        }
        try {
            draw_scene();
        } catch (...) {
            restore();
            throw;
        }
        restore();
    }

private:
    SDL_Renderer* renderer_;
    int width_, height_;
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture_;
};

} // namespace def::sdl
