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
        const float sx = field.w / float(view.width), sy = field.h / float(view.height);
        const SDL_FRect place{field.x + float(map.offset_x()) * sx, field.y + float(map.offset_y()) * sy,
                              float(map.columns() * map.cell()) * sx, float(map.rows() * map.cell()) * sy};
        lay(shade_, map, map.shade(), place, SDL_BLENDMODE_MOD);
        lay(haze_, map, map.haze(), place, SDL_BLENDMODE_ADD);
    }

private:
    SDL_Renderer* renderer_;
    Picture shade_, haze_;
    void lay(Picture& picture, const LightMap& map, std::span<const Color> colors, const SDL_FRect& place, SDL_BlendMode blend) {
        picture.upload(map.columns(), map.rows(), colors, scaler(Filter::Linear));
        if (!SDL_SetTextureBlendMode(picture.get(), blend) || !SDL_RenderTexture(renderer_, picture.get(), nullptr, &place))
            throw std::runtime_error(SDL_GetError());
    }
};
} // namespace def::sdl
