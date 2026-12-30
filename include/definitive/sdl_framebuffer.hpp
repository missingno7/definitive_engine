#pragma once
#include "framebuffer.hpp"
#include "sdl_bitmap_overlay.hpp"
#include "sdl_picture.hpp"

namespace def::sdl {
// Draw into the current output. Leave the final swap to the caller so it
// can paint commands, add diagnostics or read back the completed picture.
class FramePresenter {
    SDL_Renderer* renderer_;
    FrameAlignment alignment_;
    Picture picture_;
    BitmapOverlay overlay_;
    FrameBounds bounds_{};
    int output_w_{}, output_h_{}, logical_w_{}, logical_h_{};

public:
    FramePresenter(SDL_Renderer* renderer, FrameAlignment alignment)
        : renderer_(renderer), alignment_(alignment), picture_(renderer) {}

    void invalidate() {
        picture_.invalidate();
        overlay_.invalidate();
        bounds_ = {};
    }

    bool draw(const XrgbFrame& frame, Filter filter, FrameScale mode) {
        const auto [width, height, pixels, aspect, density, serial] = frame;
        if (density < 1 || width < density || height < density ||
            pixels.size() / std::size_t(width) < std::size_t(height))
            return SDL_SetError("Invalid framebuffer dimensions");
        int w{}, h{};
        if (!SDL_GetCurrentRenderOutputSize(renderer_, &w, &h) || w <= 0 || h <= 0)
            return false;
        const int lw = width / density, lh = height / density;
        const auto r = project_frame({0, 0, w, h}, lw, lh, aspect, mode, alignment_);
        picture_.upload_xrgb(width, height, pixels.first(std::size_t(width) * std::size_t(height)),
                             filter, density > 1, serial);
        const SDL_FRect dst{r.x, r.y, r.w, r.h};
        if (!SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255) || !SDL_RenderClear(renderer_) ||
            !SDL_RenderTexture(renderer_, picture_.get(), nullptr, &dst))
            return false;
        output_w_ = w;
        output_h_ = h;
        logical_w_ = lw;
        logical_h_ = lh;
        bounds_ = r;
        return true;
    }

    bool bitmap(const UiLayer* layer) {
        if (!layer || layer->width <= 0 || layer->height <= 0 ||
            layer->argb.size() / std::size_t(layer->width) < std::size_t(layer->height))
            return true;
        return overlay_.draw(renderer_, output_w_, output_h_, *layer);
    }

    // Keep margin coordinates for captured drags.
    std::optional<FramePoint> window_to_frame(float nx, float ny) const {
        return bounds_.point(logical_w_, logical_h_, nx * float(output_w_), ny * float(output_h_));
    }
};
} // namespace def::sdl
