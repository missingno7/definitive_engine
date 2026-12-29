#include <definitive/sdl_host.hpp>
#include <definitive/sdl_scene.hpp>
using namespace def;
int main() {
    if (!SDL_Init(SDL_INIT_VIDEO))
        return 1;
    {
        sdl::Display d("scene", 80, 60, 8, 6, false, SDL_WINDOW_HIDDEN);
        sdl::SceneRenderer renderer(d.renderer());
        auto image = [](int w, int h, Color c) {
            return std::make_shared<Image>(w, h, std::vector<Color>(w * h, c));
        };
        renderer.bind(7, {image(2, 2, {255, 0, 0}), 2, 2, 1, 1});
        if (!renderer.replace(7, image(4, 4, {0, 255, 0})) || renderer.replace(7, image(4, 6, {0, 0, 255})))
            return 2;
        SceneSample s{1, {10, 0}, {{{1, 1}, 7, {2, 2}, {12.25, 2}}}};
        for (bool hd : {false, true, false}) {
            SDL_SetRenderDrawColor(d.renderer(), 0, 0, 0, 255);
            SDL_RenderClear(d.renderer());
            renderer.draw(s, {0, 0, 80, 60}, {20, 10}, Filter::Nearest, hd);
            auto* p = SDL_RenderReadPixels(d.renderer(), nullptr);
            if (!p)
                return 3;
            auto hit = [&](int x, int y) {
                Uint8 r{}, g{}, b{}, a{};
                if (!SDL_ReadSurfacePixel(p, x, y, &r, &g, &b, &a))
                    throw std::runtime_error(SDL_GetError());
                return hd ? g == 255 : r == 255;
            };
            if (!hit(5, 6) || !hit(12, 17) || hit(4, 6) || hit(13, 17) || hit(5, 18))
                return 4;
            SDL_DestroySurface(p);
            renderer.invalidate();
        }
    }
    SDL_Quit();
}
