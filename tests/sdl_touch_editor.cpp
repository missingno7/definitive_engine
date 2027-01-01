#include <definitive/sdl_host.hpp>
#include <definitive/sdl_settings.hpp>
#include <definitive/sdl_touch_editor.hpp>

namespace {
using namespace def::sdl;
Pointer event(Phase phase, int x, int y, Uint64 id = 4) { return {phase, id, x, y, true}; }

bool independent_toolbar(Overlay& ui, int cadence) {
    using Action = TouchEditor::Action;
    const auto safe = ui.safe();
    def::TouchLayout layout(safe, {{20, 130, 50, 50}});
    layout.project(safe, 1);
    layout.begin();
    TouchEditor editor;
    editor.layout(safe, layout);
    const std::array<std::string_view, 1> labels{"Move"};
    int step = 0;
    const auto paint = [&] {
        const int draws = cadence < 0 ? (++step * 3) % 5 : cadence;
        for (int i = 0; i < draws; ++i) editor.draw(ui, layout, labels);
    };
    SDL_Event key{};
    key.type = SDL_EVENT_KEY_DOWN;
    key.key.scancode = SDL_SCANCODE_UP;
    if (option_command(key) != def::MenuCommand::Up) return false;
    editor.activate(layout, Action::opacity_up);
    paint();
    SDL_Event pad{};
    pad.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    pad.gbutton.button = SDL_GAMEPAD_BUTTON_DPAD_DOWN;
    if (option_command(pad) != def::MenuCommand::Down) return false;
    editor.activate(layout, Action::opacity_down);
    paint();
    const auto apply = editor.tool_bounds(Action::apply);
    const int grip_x = safe.x + safe.w / 2, grip_y = apply.y - 1;
    const auto pointer = [&](Phase phase, int x, int y) {
        const bool applied = editor.pointer(layout, event(phase, x, y));
        paint();
        return applied;
    };
    pointer(Phase::down, grip_x, grip_y);
    pointer(Phase::move, grip_x, grip_y + 60);
    pointer(Phase::up, grip_x, grip_y + 60);
    const auto moved = editor.tool_bounds(Action::apply);
    if (moved.y != apply.y + 60) return false;
    const auto toggle = editor.tool_bounds(Action::toggle);
    pointer(Phase::down, 35, 155);
    pointer(Phase::up, 35, 155);
    pointer(Phase::down, toggle.x + toggle.w / 2, toggle.y + toggle.h / 2);
    pointer(Phase::up, toggle.x + toggle.w / 2, toggle.y + toggle.h / 2);
    if (!layout.hidden(0)) return false;
    pointer(Phase::down, moved.x + moved.w / 2, moved.y + moved.h / 2);
    return pointer(Phase::up, moved.x + moved.w / 2, moved.y + moved.h / 2) && !layout.editing();
}
} // namespace

int main() {
    def::TouchLayout layout({0, 0, 960, 540}, {{100, 160, 120, 120}, {700, 160, 120, 120}});
    layout.project({0, 100, 960, 440}, 1.0);
    TouchEditor editor(0, std::pair<std::size_t, std::size_t>{0, 1});
    editor.layout({0, 0, 960, 540}, layout);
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
        Display window("Toolbar input", 960, 540, 320, 200, false, SDL_WINDOW_HIDDEN);
        Overlay ui(window.renderer());
        for (int cadence : {0, 1, 3, -1})
            if (!independent_toolbar(ui, cadence)) return 12;
    }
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
