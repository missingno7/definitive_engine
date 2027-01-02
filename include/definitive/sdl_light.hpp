#pragma once
#include "light.hpp"
#include "sdl_picture.hpp"

namespace def::sdl {
// Lay the light over what is already drawn in `field`. Draw what shines by itself after it. The caller clips to the field.
class Light {
public:
    explicit Light(SDL_Renderer* renderer) : renderer_(renderer), shade_(renderer), haze_(renderer) {}
    void invalidate() {
        shade_.invalidate();
        haze_.invalidate();
    }
    void draw(const LightMap& map, const LightMap::View& view, const SDL_FRect& field) {
        shade_.upload(map.columns(), map.rows(), map.shade(), scaler(Filter::Linear));
        haze_.upload(map.columns(), map.rows(), map.haze(), scaler(Filter::Linear));
        lay(shade_, map, view, field, SDL_BLENDMODE_MOD);
        lay(haze_, map, view, field, SDL_BLENDMODE_ADD);
    }
    // The shining air of the last draw once more in `part` of the output, for a thing with a ground of its own that is
    // drawn over the light.
    void draw_haze(const LightMap& map, const LightMap::View& view, const SDL_FRect& field, const SDL_FRect& part) {
        const auto grid = place(map, view, field);
        const float sx = float(map.columns()) / grid.w, sy = float(map.rows()) / grid.h;
        const SDL_FRect cells{(part.x - grid.x) * sx, (part.y - grid.y) * sy, part.w * sx, part.h * sy};
        paint(haze_, &cells, part, SDL_BLENDMODE_ADD);
    }

private:
    SDL_Renderer* renderer_;
    Picture shade_, haze_;
    // Where the grid lies in the output.
    static SDL_FRect place(const LightMap& map, const LightMap::View& view, const SDL_FRect& field) {
        const float sx = field.w / float(view.width), sy = field.h / float(view.height);
        return {field.x + float(map.offset_x()) * sx, field.y + float(map.offset_y()) * sy,
                float(map.columns() * map.cell()) * sx, float(map.rows() * map.cell()) * sy};
    }
    void lay(Picture& picture, const LightMap& map, const LightMap::View& view, const SDL_FRect& field, SDL_BlendMode blend) {
        paint(picture, nullptr, place(map, view, field), blend);
    }
    void paint(Picture& picture, const SDL_FRect* cells, const SDL_FRect& output, SDL_BlendMode blend) {
        if (!picture.get() || !SDL_SetTextureBlendMode(picture.get(), blend) ||
            !SDL_RenderTexture(renderer_, picture.get(), cells, &output))
            throw std::runtime_error(SDL_GetError());
    }
};
} // namespace def::sdl
