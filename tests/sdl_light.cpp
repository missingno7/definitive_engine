#include <definitive/sdl_light.hpp>
#include <array>
#include <iostream>

// The light multiplies what is drawn, adds its haze and stays in its field.
int main() try {
    if (!SDL_Init(SDL_INIT_VIDEO))
        throw std::runtime_error(SDL_GetError());
    auto* surface = SDL_CreateSurface(160, 120, SDL_PIXELFORMAT_RGBA32);
    auto* renderer = SDL_CreateSoftwareRenderer(surface);
    def::sdl::Light light(renderer);
    def::LightMap map;
    const def::LightMap::View view{0, 0, 80, 40};
    const SDL_Rect field{0, 20, 160, 80};
    const def::Lamp lamp{40, 20, 24, {255, 0, 0, 255}};
    map.spread(view, {128, 128, 128}, {&lamp, 1}, [](double, double) { return false; });
    SDL_SetRenderDrawColor(renderer, 200, 100, 200, 255);
    SDL_RenderClear(renderer);
    SDL_SetRenderClipRect(renderer, &field);
    light.draw(map, view, {0, 20, 160, 80});
    SDL_RenderPresent(renderer);
    def::Color outside, dim, lit;
    SDL_ReadSurfacePixel(surface, 5, 10, &outside.r, &outside.g, &outside.b, &outside.a);
    SDL_ReadSurfacePixel(surface, 5, 25, &dim.r, &dim.g, &dim.b, &dim.a);
    SDL_ReadSurfacePixel(surface, 80, 60, &lit.r, &lit.g, &lit.b, &lit.a);
    const auto near = [](int a, int b) { return a >= b - 2 && a <= b + 2; };
    const bool good = outside == def::Color{200, 100, 200} && near(dim.r, 100) && near(dim.g, 50) && near(dim.b, 100) &&
                      lit.r > 200 && near(lit.g, 50);
    if (!good)
        std::cerr << int(dim.r) << ' ' << int(dim.g) << ' ' << int(lit.r) << ' ' << int(lit.g) << '\n';
    // The air over one thing, drawn again on black, is the air of the whole field there and nothing beside it.
    const SDL_FRect thing{70, 50, 20, 20};
    const auto shown = [&](bool whole) {
        SDL_SetRenderClipRect(renderer, nullptr);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        light.draw_haze(map, view, {0, 20, 160, 80}, whole ? SDL_FRect{0, 20, 160, 80} : thing);
        SDL_RenderPresent(renderer);
        std::array<def::Color, 2> seen;
        SDL_ReadSurfacePixel(surface, 80, 60, &seen[0].r, &seen[0].g, &seen[0].b, &seen[0].a);
        SDL_ReadSurfacePixel(surface, 65, 60, &seen[1].r, &seen[1].g, &seen[1].b, &seen[1].a);
        return seen;
    };
    const auto all = shown(true), one = shown(false);
    const bool haze = all[0].r > 30 && near(one[0].r, all[0].r) && all[1].r > 0 && one[1].r == 0;
    if (!haze)
        std::cerr << int(all[0].r) << ' ' << int(one[0].r) << ' ' << int(all[1].r) << ' ' << int(one[1].r) << '\n';
    light.invalidate();
    return good && haze ? 0 : 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 2;
}
