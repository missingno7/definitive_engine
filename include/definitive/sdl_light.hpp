#pragma once
#include "light.hpp"
#include "sdl_scene.hpp"

namespace def::sdl {
// Lay the light over what is already drawn in `field`. Draw what shines by itself after it. The caller clips to the field.
class Light {
public:
    explicit Light(SDL_Renderer* renderer) : renderer_(renderer), shade_(renderer), haze_(renderer) {}
    void invalidate() {
        shade_.invalidate();
        haze_.invalidate();
        haze_drawn_ = false;
    }
    void draw(const LightMap& map, const LightMap::View& view, const SDL_FRect& field) {
        haze_drawn_ = false;
        if (map.shade().empty() || field.w <= 0 || field.h <= 0)
            return;
        shade_.upload(map.columns(), map.rows(), map.shade(), scaler(Filter::Linear));
        lay(shade_, map, view, field, SDL_BLENDMODE_MOD);
        if (std::ranges::any_of(map.haze(), [](Color c) { return c.r || c.g || c.b; })) {
            haze_.upload(map.columns(), map.rows(), map.haze(), scaler(Filter::Linear));
            lay(haze_, map, view, field, SDL_BLENDMODE_ADD);
            haze_drawn_ = true;
        }
    }
    // The shining air of the last draw once more in `part` of the output, for a thing with a ground of its own that is
    // drawn over the light.
    void draw_haze(const LightMap& map, const LightMap::View& view, const SDL_FRect& field, const SDL_FRect& part) {
        SDL_FRect area{};
        if (!haze_drawn_ || !SDL_GetRectIntersectionFloat(&part, &field, &area))
            return;
        const auto edge = [](float p) { return int(std::ceil(p - .5f)); };
        const int x = edge(area.x), y = edge(area.y);
        with_scene_clip(renderer_, {x, y, edge(area.x + area.w) - x, edge(area.y + area.h) - y}, [&] {
            lay(haze_, map, view, field, SDL_BLENDMODE_ADD);
        });
    }

private:
    SDL_Renderer* renderer_;
    Picture shade_, haze_;
    bool haze_drawn_{};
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
