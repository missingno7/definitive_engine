#include <definitive/sdl_host.hpp>
#include <definitive/sdl_settings.hpp>

using namespace def::sdl;

enum class Command { run, jump };
int main() {
    if (!SDL_Init(SDL_INIT_VIDEO))
        return 1;
    {
        Display window("Options", 800, 600, 320, 200, false, SDL_WINDOW_HIDDEN);
        Overlay ui(window.renderer());
        def::Menu editor;
        Actions<Command, 2> actions(
            {{{"Run", SDL_SCANCODE_R, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_WEST},
              {"Jump", SDL_SCANCODE_SPACE, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_SOUTH}}});
        std::array<def::SettingRow, 1> options{{{"Aspect", "Square"}}};
        const std::array<Tab, 3> tabs{{{"Graphics", DevicePage::settings, options},
                                       {"Keys", DevicePage::keys},
                                       {"Gamepad", DevicePage::pad}}};
        const auto draw = [&] {
            settings_pages(editor, tabs, actions);
            paint_settings(ui, editor, tabs);
        };
        editor.open(2);
        draw();
        if (editor.tab() != 2 || editor.capture.waiting())
            return 25;
        editor.open(3);
        settings_pages(editor, tabs, actions);
        if (editor.tab() != 0)
            return 26;
        editor.open(0);
        draw();
        auto allow = [](auto value) { return int(value) != int(SDL_SCANCODE_F12); };
        auto press = [&](SDL_GamepadButton b) {
            SDL_Event e{};
            e.gbutton.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
            e.gbutton.button = Uint8(b);
            return settings_event(editor, e, {}, actions, allow, tabs);
        };
        auto accept = [&] { return press(SDL_GAMEPAD_BUTTON_SOUTH); };
        if (press(SDL_GAMEPAD_BUTTON_DPAD_LEFT).direction != -1)
            return 8;
        press(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
        draw();
        press(SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
        if (editor.tab() != 1 || editor.capture.slot != 1)
            return 9;
        accept();
        if (!editor.capture.waiting())
            return 2;
        SDL_Event e{};
        e.key.type = SDL_EVENT_KEY_DOWN;
        e.key.scancode = SDL_SCANCODE_F12;
        settings_event(editor, e, {}, actions, allow, tabs);
        if (!editor.capture.waiting() || actions.binding(0).key != SDL_SCANCODE_R)
            return 3;
        settings_event(editor, {}, Pointer{Phase::down, 4, 0, 0, true}, actions, allow, tabs);
        if (editor.capture.waiting())
            return 4;
        accept();
        e.key.scancode = SDL_SCANCODE_Z;
        if (settings_event(editor, e, {}, actions, allow, tabs).kind != SettingsResult::Kind::changed ||
            actions.binding(0).alternate != SDL_SCANCODE_Z)
            return 10;
        e.key.scancode = SDL_SCANCODE_DELETE;
        settings_event(editor, e, {}, actions, allow, tabs);
        if (actions.binding(0).alternate != SDL_SCANCODE_UNKNOWN)
            return 11;
        press(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
        draw();
        accept();
        if (!editor.capture.waiting() || accept().kind != SettingsResult::Kind::changed ||
            actions.binding(0).button != SDL_GAMEPAD_BUTTON_SOUTH ||
            actions.binding(1).button != SDL_GAMEPAD_BUTTON_WEST)
            return 5;
        if (press(SDL_GAMEPAD_BUTTON_EAST).kind != SettingsResult::Kind::back)
            return 6;
        def::Menu list;
        list.pages({{"", std::vector<def::MenuRow>(3)}});
        list.open(0);
        list.layout({0, 0, 800, 600}, {.footer_rows = 1, .list = true, .autosize = true});
        if (option_event(list, {}, Pointer{Phase::down, 9, 400, 300, true}).kind != def::Menu::Kind::activate ||
            list.row() != 1 || option_event(list, {}, Pointer{Phase::up, 9, 400, 300, true}).kind != def::Menu::Kind::none)
            return 7;
    }
    SDL_Quit();
}
