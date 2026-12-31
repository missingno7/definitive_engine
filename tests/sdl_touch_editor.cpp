#include <definitive/sdl_host.hpp>
#include <definitive/sdl_touch_editor.hpp>

namespace {
using namespace def::sdl;
Pointer event(Phase phase, int x, int y, Uint64 id = 4) { return {phase, id, x, y, true}; }
} // namespace

int main() {
    def::TouchLayout layout({0, 0, 960, 540}, {{100, 160, 120, 120}, {700, 160, 120, 120}});
    layout.project({0, 100, 960, 440}, 1.0);
    TouchEditor editor(0, std::pair<std::size_t, std::size_t>{0, 1});
    editor.safe_area({0, 0, 960, 540});
    const auto original = layout.screen(0);

    layout.begin();
    editor.pointer(layout, event(Phase::down, original.x + 30, original.y + 30));
    editor.pointer(layout, event(Phase::move, original.x + 90, original.y + 65));
    editor.pointer(layout, event(Phase::up, original.x + 90, original.y + 65));
    if (layout.screen(0).x == original.x || !layout.editing())
        return 1;
    editor.pointer(layout, event(Phase::down, 915, 50));
    if (editor.pointer(layout, event(Phase::up, 915, 50)) || layout.editing())
        return 2;
    if (layout.screen(0).x != original.x)
        return 3;

    layout.begin();
    editor.pointer(layout, event(Phase::down, original.x + 20, original.y + 20));
    editor.pointer(layout, event(Phase::up, original.x + 20, original.y + 20));
    editor.pointer(layout, event(Phase::down, 595, 50));
    editor.pointer(layout, event(Phase::up, 595, 50));
    if (!layout.hidden(0))
        return 4;
    editor.pointer(layout, event(Phase::down, 810, 50));
    if (!editor.pointer(layout, event(Phase::up, 810, 50)) || !layout.hidden(0))
        return 5;

    if (!SDL_Init(SDL_INIT_VIDEO))
        return 6;
    {
        Display window("Floating touch", 320, 200, 320, 200, false, SDL_WINDOW_HIDDEN);
        Overlay ui(window.renderer());
        def::TouchLayout picture({0, 0, 320, 200}, {{10, 20, 50, 50}, {260, 20, 50, 50}});
        picture.project({0, 0, 320, 200}, 1);
        TouchEditor floating_editor(0);
        const std::array<std::string_view, 2> labels{"Move", "Fire"};
        auto pixel = [&](int x, int y) {
            std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> image(
                SDL_RenderReadPixels(window.renderer(), nullptr), SDL_DestroySurface);
            Uint8 r{}, g{}, b{}, a{};
            if (!image || !SDL_ReadSurfacePixel(image.get(), x, y, &r, &g, &b, &a))
                return def::Color{};
            return def::Color{r, g, b, a};
        };
        SDL_SetRenderDrawColor(window.renderer(), 0, 0, 0, 255);
        SDL_RenderClear(window.renderer());
        floating_editor.draw(ui, picture, labels, {}, {}, true);
        if (pixel(35, 45) != def::Color{0, 0, 0, 255})
            return 7;
        floating_editor.draw(ui, picture, labels, {}, def::touch::StickView{.show_home = true}, true);
        if (pixel(35, 33) == def::Color{0, 0, 0, 255})
            return 10;
        floating_editor.draw(ui, picture, labels, {}, def::touch::StickView{.radius = 55, .show_home = true}, true);
        if (pixel(55, 28) == def::Color{0, 0, 0, 255})
            return 11;

        SDL_SetRenderDrawColor(window.renderer(), 0, 0, 0, 255);
        SDL_RenderClear(window.renderer());
        floating_editor.draw(ui, picture, labels, {}, def::touch::StickView{true, 120, 100, 140, 100, 36}, true);
        if (pixel(120, 64) == def::Color{0, 0, 0, 255} || pixel(140, 100) == def::Color{0, 0, 0, 255})
            return 8;

        picture.begin();
        SDL_SetRenderDrawColor(window.renderer(), 0, 0, 0, 255);
        SDL_RenderClear(window.renderer());
        floating_editor.draw(ui, picture, labels, {}, {}, true);
        if (pixel(35, 45) == def::Color{0, 0, 0, 255})
            return 9;
        picture.finish(false);
    }
    SDL_Quit();
}
