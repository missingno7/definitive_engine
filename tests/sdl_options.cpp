#include <definitive/sdl_host.hpp>
#include <definitive/sdl_options.hpp>

using namespace def::sdl;

enum class Command { run, jump };
int main() {
    if (!SDL_Init(SDL_INIT_VIDEO))
        return 1;
    {
        Display window("Options", 800, 600, 320, 200, false, SDL_WINDOW_HIDDEN);
        Overlay ui(window.renderer());
        using Editor = BindingEditor<Command, 2>;
        Editor editor;
        Actions<Command, 2> actions(
            {{{"Run", SDL_SCANCODE_R, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_WEST},
              {"Jump", SDL_SCANCODE_SPACE, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_SOUTH}}});
        editor.open();
        editor.draw(ui, actions);
        auto allow = [](auto value) { return int(value) != int(SDL_SCANCODE_F12); };
        auto press = [&](SDL_GamepadButton b) {
            SDL_Event e{};
            e.gbutton.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
            e.gbutton.button = Uint8(b);
            return editor.event(e, {}, actions, allow);
        };
        auto accept = [&] { return press(SDL_GAMEPAD_BUTTON_SOUTH); };
        press(SDL_GAMEPAD_BUTTON_DPAD_DOWN);
        accept();
        if (!editor.waiting())
            return 2;
        SDL_Event e{};
        e.key.type = SDL_EVENT_KEY_DOWN;
        e.key.scancode = SDL_SCANCODE_F12;
        editor.event(e, {}, actions, allow);
        if (!editor.waiting() || actions.binding(0).key != SDL_SCANCODE_R)
            return 3;
        editor.event({}, Pointer{Phase::down, 4, 0, 0, true}, actions, allow);
        if (editor.waiting())
            return 4;
        press(SDL_GAMEPAD_BUTTON_DPAD_UP);
        accept();
        accept();
        editor.draw(ui, actions);
        press(SDL_GAMEPAD_BUTTON_DPAD_DOWN);
        accept();
        if (!editor.waiting() || accept() != Editor::Result::changed ||
            actions.binding(0).button != SDL_GAMEPAD_BUTTON_SOUTH ||
            actions.binding(1).button != SDL_GAMEPAD_BUTTON_WEST)
            return 5;
        if (press(SDL_GAMEPAD_BUTTON_EAST) != Editor::Result::close)
            return 6;
        Options list;
        list.layout({0, 0, 800, 600}, 3);
        if (list.event({}, Pointer{Phase::down, 9, 400, 300, true}) != 1 ||
            list.event({}, Pointer{Phase::up, 9, 400, 300, true}) != Options::none)
            return 7;
    }
    SDL_Quit();
}
