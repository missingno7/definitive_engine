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
    // The shining air of the last draw once more, for a thing with a ground of its own that is drawn over the light.
    // Clip to that thing.
    void draw_haze(const LightMap& map, const LightMap::View& view, const SDL_FRect& field) {
        lay(haze_, map, view, field, SDL_BLENDMODE_ADD);
    }

private:
    SDL_Renderer* renderer_;
    Picture shade_, haze_;
    void lay(Picture& picture, const LightMap& map, const LightMap::View& view, const SDL_FRect& field, SDL_BlendMode blend) {
        const float sx = field.w / float(view.width), sy = field.h / float(view.height);
        const SDL_FRect place{field.x + float(map.offset_x()) * sx, field.y + float(map.offset_y()) * sy,
                              float(map.columns() * map.cell()) * sx, float(map.rows() * map.cell()) * sy};
        if (!picture.get() || !SDL_SetTextureBlendMode(picture.get(), blend) ||
            !SDL_RenderTexture(renderer_, picture.get(), nullptr, &place))
            throw std::runtime_error(SDL_GetError());
    }
};
} // namespace def::sdl
