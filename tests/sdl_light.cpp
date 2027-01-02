#include <definitive/sdl_light.hpp>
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
    light.invalidate();
    return good ? 0 : 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 2;
}
