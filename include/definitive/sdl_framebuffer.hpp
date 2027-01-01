#pragma once
#include "diagnostics.hpp"
#include "framebuffer.hpp"
#include "png.hpp"
#include "sdl_bitmap.hpp"
#include "sdl_bitmap_overlay.hpp"
#include "sdl_picture.hpp"
#include <cstring>
#include <vector>

namespace def::sdl {
// Read the current render target before swapping. Use the surface pitch,
// which can differ from the packed stride expected by XrgbFrame and PNG.
inline XrgbFrame read_frame(SDL_Renderer* renderer, std::vector<std::uint32_t>& pixels) {
    const auto rgb = read_pixels(renderer, nullptr, SDL_PIXELFORMAT_XRGB8888);
    if (!rgb) return {};
    const auto width = static_cast<std::size_t>(rgb->w);
    const auto stride = width * sizeof(std::uint32_t);
    pixels.resize(width * static_cast<std::size_t>(rgb->h));
    for (int y = 0; y < rgb->h; ++y) {
        std::memcpy(pixels.data() + std::size_t(y) * width,
                    static_cast<const char*>(rgb->pixels) + std::ptrdiff_t(y) * rgb->pitch, stride);
    }
    return {rgb->w, rgb->h, pixels};
}

inline bool capture_png(SDL_Renderer* renderer, const std::filesystem::path& path) {
    std::vector<std::uint32_t> pixels;
    const auto frame = read_frame(renderer, pixels);
    return frame.width > 0 && write_png(path, frame.width, frame.height, frame.xrgb);
}

struct FrameProjection {
    FrameBounds bounds;
    int output_w, output_h, logical_w, logical_h;

    // From pixels of the output. Points beside the picture stay for captured drags.
    std::optional<FramePoint> point(float x, float y) const { return bounds.point(logical_w, logical_h, x, y); }
};

// Draw into the current output. Leave the final swap to the caller so it
// can paint commands, add diagnostics or read back the completed picture.
class FramePresenter {
    SDL_Renderer* renderer_;
    FrameAlignment alignment_;
    Diagnostics* stats_;
    Picture picture_;
    BitmapOverlay overlay_;
    std::vector<BitmapOverlay> stamps_;

public:
    FramePresenter(SDL_Renderer* renderer, FrameAlignment alignment, Diagnostics* stats = nullptr)
        : renderer_(renderer), alignment_(alignment), stats_(stats), picture_(renderer) {}

    void invalidate() {
        picture_.invalidate();
        overlay_.invalidate();
        stamps_.clear();
    }

    // The host can prepare and use this geometry before pixels are available.
    std::optional<FrameProjection> layout(int logical_w, int logical_h, double aspect, FrameScale mode,
                                          std::optional<Box> area = {}) const {
        int w{}, h{};
        if (!SDL_GetCurrentRenderOutputSize(renderer_, &w, &h) || w <= 0 || h <= 0)
            return {};
        return FrameProjection{project_frame(area.value_or(Box{0, 0, w, h}), logical_w, logical_h,
                                             aspect, mode, alignment_), w, h, logical_w, logical_h};
    }

    bool draw(const XrgbFrame& frame, Filter filter, const FrameProjection& projection) {
        if (frame.density < 1 || frame.width < frame.density || frame.height < frame.density ||
            frame.xrgb.size() / std::size_t(frame.width) < std::size_t(frame.height))
            return SDL_SetError("Invalid framebuffer dimensions");
        {
            Measure timing(stats_, def::Phase::upload);
            picture_.upload_xrgb(frame.width, frame.height,
                                 frame.xrgb.first(std::size_t(frame.width) * std::size_t(frame.height)),
                                 filter, frame.density > 1, frame.serial);
        }
        const auto& r = projection.bounds;
        const SDL_FRect dst{r.x, r.y, r.w, r.h};
        return SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255) && SDL_RenderClear(renderer_) &&
            SDL_RenderTexture(renderer_, picture_.get(), nullptr, &dst);
    }

    bool draw(const XrgbFrame& frame, Filter filter, FrameScale mode, std::optional<Box> area = {}) {
        if (frame.density < 1 || frame.width < frame.density || frame.height < frame.density)
            return SDL_SetError("Invalid framebuffer dimensions");
        const auto projection = layout(frame.width / frame.density, frame.height / frame.density,
                                       frame.pixel_aspect, mode, area);
        return projection && draw(frame, filter, *projection);
    }

    bool bitmap(const UiLayer* layer) {
        if (!layer || layer->width <= 0 || layer->height <= 0 ||
            layer->argb.size() / std::size_t(layer->width) < std::size_t(layer->height))
            return true;
        int w{}, h{};
        if (!SDL_GetCurrentRenderOutputSize(renderer_, &w, &h) || w <= 0 || h <= 0)
            return false;
        Measure timing(stats_, def::Phase::ui);
        if (!overlay_.draw(renderer_, w, h, *layer)) return false;
        stamps_.resize(layer->stamps.size());
        const float sx = float(w) / float(layer->width);
        const float sy = float(h) / float(layer->height);
        for (std::size_t i = 0; i < stamps_.size(); ++i) {
            const auto& stamp = layer->stamps[i];
            const auto [x, y, stamp_w, stamp_h] = stamp.bounds;
            if (!stamps_[i].draw_at(renderer_, {sx * float(x), sy * float(y), sx * float(stamp_w), sy * float(stamp_h)},
                                    {stamp_w, stamp_h, stamp.argb, stamp.version})) return false;
        }
        return true;
    }
};
} // namespace def::sdl
