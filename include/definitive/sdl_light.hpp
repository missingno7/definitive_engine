#pragma once
#include "light.hpp"
#include "sdl_scene.hpp"

namespace def::sdl {
// Lay the light over what is already drawn in `field`. Draw what shines by itself after it. The caller clips to the field.
class Light {
public:
    explicit Light(SDL_Renderer* renderer) : renderer_(renderer), shade_(renderer), haze_(renderer) {
        const auto* name = SDL_GetRendererName(renderer);
        software_ = name && std::string_view(name) == "software";
    }
    void invalidate() {
        shade_.invalidate();
        haze_.invalidate();
        scaled_haze_.reset();
        drawn_haze_ = nullptr;
    }
    void draw(const LightMap& map, const LightMap::View& view, const SDL_FRect& field) {
        drawn_haze_ = nullptr;
        if (map.shade().empty() || field.w <= 0 || field.h <= 0)
            return;
        shade_.upload(map.columns(), map.rows(), map.shade(), scaler(Filter::Linear));
        lay(shade_, map, view, field, SDL_BLENDMODE_MOD);
        if (std::ranges::any_of(map.haze(), [](Color c) { return c.r || c.g || c.b; })) {
            haze_.upload(map.columns(), map.rows(), map.haze(), scaler(Filter::Linear));
            const auto grid = place(map, view, field);
            haze_output_ = grid;
            auto* texture = haze_.get();
            if (software_ && unit_scale()) {
                if (auto* scaled = scale_haze(grid)) texture = scaled;
            }
            if (!SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_ADD))
                throw std::runtime_error(SDL_GetError());
            paint_haze(texture);
            haze_field_ = field;
            drawn_haze_ = texture;
        }
    }
    // The shining air of the last draw once more in `part` of the output, for a thing with a ground of its own that is
    // drawn over the light.
    void draw_haze(const SDL_FRect& part) {
        SDL_FRect area{};
        if (!drawn_haze_ || !SDL_GetRectIntersectionFloat(&part, &haze_field_, &area))
            return;
        const auto edge = [](float p) { return int(std::ceil(p - .5f)); };
        const int x = edge(area.x), y = edge(area.y);
        with_scene_clip(renderer_, {x, y, edge(area.x + area.w) - x, edge(area.y + area.h) - y}, [&] {
            paint_haze(drawn_haze_);
        });
    }

private:
    SDL_Renderer* renderer_;
    Picture shade_, haze_;
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> scaled_haze_{nullptr, SDL_DestroyTexture};
    SDL_Texture* drawn_haze_{};
    SDL_FRect haze_output_{}, haze_field_{};
    bool software_{};

    bool unit_scale() const {
        float sx{}, sy{};
        SDL_RendererLogicalPresentation presentation{};
        return SDL_GetRenderScale(renderer_, &sx, &sy) && sx == 1 && sy == 1 &&
               SDL_GetRenderLogicalPresentation(renderer_, nullptr, nullptr, &presentation) &&
               presentation == SDL_LOGICAL_PRESENTATION_DISABLED;
    }

    // Software SDL scales the full source before a blended blit applies its clip.
    // Scale once in texture space so later draws of this haze are clipped copies.
    SDL_Texture* scale_haze(const SDL_FRect& grid) {
        int output_w{}, output_h{};
        if (!SDL_GetCurrentRenderOutputSize(renderer_, &output_w, &output_h) ||
            !(grid.w >= 1 && grid.w <= 2. * output_w && grid.h >= 1 && grid.h <= 2. * output_h))
            return nullptr;
        const int w = int(grid.w), h = int(grid.h);
        if (!scaled_haze_ || w != scaled_haze_->w || h != scaled_haze_->h) {
            scaled_haze_.reset(SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h));
            if (!scaled_haze_) {
                SDL_ClearError();
                return nullptr;
            }
        }
        auto* target = SDL_GetRenderTarget(renderer_);
        auto* source = haze_.get();
        if (!SDL_SetTextureBlendMode(source, SDL_BLENDMODE_NONE) ||
            !SDL_SetRenderTarget(renderer_, scaled_haze_.get()))
            throw std::runtime_error(SDL_GetError());
        const bool drawn = SDL_RenderTexture(renderer_, source, nullptr, nullptr);
        if (!SDL_SetRenderTarget(renderer_, target) || !drawn)
            throw std::runtime_error(SDL_GetError());
        haze_output_ = {float(int(grid.x)), float(int(grid.y)), float(w), float(h)};
        return scaled_haze_.get();
    }

    void paint_haze(SDL_Texture* picture) {
        if (!SDL_RenderTexture(renderer_, picture, nullptr, &haze_output_))
            throw std::runtime_error(SDL_GetError());
    }
    // Where the grid lies in the output.
    static SDL_FRect place(const LightMap& map, const LightMap::View& view, const SDL_FRect& field) {
        const float sx = field.w / float(view.width), sy = field.h / float(view.height);
        return {field.x + float(map.offset_x()) * sx, field.y + float(map.offset_y()) * sy,
                float(map.columns() * map.cell()) * sx, float(map.rows() * map.cell()) * sy};
    }
    void lay(Picture& picture, const LightMap& map, const LightMap::View& view, const SDL_FRect& field, SDL_BlendMode blend) {
        const auto output = place(map, view, field);
        if (!picture.get() || !SDL_SetTextureBlendMode(picture.get(), blend) ||
            !SDL_RenderTexture(renderer_, picture.get(), nullptr, &output))
            throw std::runtime_error(SDL_GetError());
    }
};
} // namespace def::sdl
