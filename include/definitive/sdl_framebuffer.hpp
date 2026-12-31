#pragma once
#include "diagnostics.hpp"
#include "framebuffer.hpp"
#include "png.hpp"
#include "sdl_bitmap_overlay.hpp"
#include "sdl_picture.hpp"
#include <cstring>
#include <vector>

namespace def::sdl {
// Read the current render target before swapping. Use the surface pitch,
// which can differ from the packed stride expected by XrgbFrame and PNG.
inline XrgbFrame read_frame(SDL_Renderer* renderer, std::vector<std::uint32_t>& pixels) {
    using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
    const Surface read(SDL_RenderReadPixels(renderer, nullptr), SDL_DestroySurface);
    if (!read) return {};
    const Surface rgb(SDL_ConvertSurface(read.get(), SDL_PIXELFORMAT_XRGB8888), SDL_DestroySurface);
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

// Draw into the current output. Leave the final swap to the caller so it
// can paint commands, add diagnostics or read back the completed picture.
class FramePresenter {
    SDL_Renderer* renderer_;
    FrameAlignment alignment_;
    Diagnostics* stats_;
    Picture picture_;
    BitmapOverlay overlay_;
    std::vector<BitmapOverlay> stamps_;
    FrameBounds bounds_{};
    int output_w_{}, output_h_{}, logical_w_{}, logical_h_{};

public:
    FramePresenter(SDL_Renderer* renderer, FrameAlignment alignment, Diagnostics* stats = nullptr)
        : renderer_(renderer), alignment_(alignment), stats_(stats), picture_(renderer) {}

    void invalidate() {
        picture_.invalidate();
        overlay_.invalidate();
        stamps_.clear();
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
        {
            Measure timing(stats_, def::Phase::upload);
            picture_.upload_xrgb(width, height, pixels.first(std::size_t(width) * std::size_t(height)),
                                 filter, density > 1, serial);
        }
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
        Measure timing(stats_, def::Phase::ui);
        if (!overlay_.draw(renderer_, output_w_, output_h_, *layer)) return false;
        stamps_.resize(layer->stamps.size());
        const float sx = float(output_w_) / float(layer->width);
        const float sy = float(output_h_) / float(layer->height);
        for (std::size_t i = 0; i < stamps_.size(); ++i) {
            const auto& stamp = layer->stamps[i];
            const auto [x, y, w, h] = stamp.bounds;
            if (!stamps_[i].draw_at(renderer_, {sx * float(x), sy * float(y), sx * float(w), sy * float(h)},
                                    {w, h, stamp.argb, stamp.version})) return false;
        }
        return true;
    }

    // Keep margin coordinates for captured drags.
    std::optional<FramePoint> window_to_frame(float nx, float ny) const {
        return bounds_.point(logical_w_, logical_h_, nx * float(output_w_), ny * float(output_h_));
    }
};
} // namespace def::sdl
