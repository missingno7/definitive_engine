#include <definitive/sdl_host.hpp>
#include <definitive/sdl_settings.hpp>

using namespace def::sdl;

enum class Command { run, jump };

bool independent_settings(Overlay& ui, int cadence) {
    using Kind = SettingsResult::Kind;
    def::Menu menu;
    std::array<ActionBinding, 12> defaults;
    defaults.fill({"Action", SDL_SCANCODE_R, SDL_SCANCODE_Z, SDL_GAMEPAD_BUTTON_WEST});
    Actions<Command, 12> actions(defaults);
    std::array<def::SettingRow, 1> options{{{"HD", "Off"}}};
    const std::array<Tab, 3> tabs{{{"Graphics", DevicePage::settings, options},
                                   {"Keys", DevicePage::keys}, {"Pad", DevicePage::pad}}};
    settings_pages(menu, tabs, actions);
    menu.open(0);
    layout_settings(ui, menu);
    const auto allow = [](auto) { return true; };
    int step = 0;
    const auto send = [&](const SDL_Event& e, std::optional<Pointer> p = {}) {
        const auto result = settings_event(menu, e, p, actions, allow, tabs);
        const int draws = cadence < 0 ? (++step * 3) % 5 : cadence;
        for (int i = 0; i < draws; ++i) paint_settings(ui, menu, tabs);
        return result;
    };
    const auto tap = [&](def::Box box) {
        return send({}, Pointer{Phase::down, 1, box.x + box.w / 2, box.y + box.h / 2, true});
    };
    const auto key = [&](SDL_Scancode code) {
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.scancode = code;
        return send(e);
    };
    const auto pad = [&](SDL_GamepadButton button) {
        SDL_Event e{};
        e.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        e.gbutton.button = Uint8(button);
        return send(e);
    };
    if (tap(menu.row_bounds(0)).kind != Kind::adjust ||
        key(SDL_SCANCODE_LEFT).direction != -1 ||
        pad(SDL_GAMEPAD_BUTTON_DPAD_RIGHT).kind != Kind::adjust) return false;
    tap(menu.tab_bounds(1));
    if (menu.tab() != 1) return false;
    const auto first = menu.row_bounds(0);
    const auto last_visible = menu.row_bounds(8);
    const int arrow_half = std::max(12, std::max(10, first.h / 2) + 4) / 2;
    tap({last_visible.x + last_visible.w - arrow_half, last_visible.y + last_visible.h - 7 + arrow_half, 0, 0});
    if (menu.row() != 1 || menu.row_bounds(0).y >= first.y) return false;
    tap({first.x + first.w - arrow_half, first.y - 7 + arrow_half, 0, 0});
    if (menu.row_bounds(0) != first) return false;
    pad(SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    key(SDL_SCANCODE_RETURN);
    const int h = std::max(86, first.h * 4);
    const auto out = ui.output();
    if (!menu.capture.waiting() ||
        tap({out.x + out.w / 2, out.y + (out.h - h) / 2 + h - 16, 0, 0}).kind != Kind::changed ||
        actions.binding(1).alternate != SDL_SCANCODE_UNKNOWN || menu.capture.waiting()) return false;
    pad(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
    if (menu.tab() != 2) return false;
    pad(SDL_GAMEPAD_BUTTON_SOUTH);
    return pad(SDL_GAMEPAD_BUTTON_SOUTH).kind == Kind::changed &&
        actions.binding(0).button == SDL_GAMEPAD_BUTTON_SOUTH;
}

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO))
        return 1;
    {
        Display window("Options", 800, 600, 320, 200, false, SDL_WINDOW_HIDDEN);
        Overlay ui(window.renderer());
        for (int cadence : {0, 1, 3, -1})
            if (!independent_settings(ui, cadence)) return 27;
        def::Menu editor;
        Actions<Command, 2> actions(
            {{{"Run", SDL_SCANCODE_R, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_WEST},
              {"Jump", SDL_SCANCODE_SPACE, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_SOUTH}}});
        std::array<def::SettingRow, 1> options{{{"Aspect", "Square"}}};
        const std::array<Tab, 3> tabs{{{"Graphics", DevicePage::settings, options},
                                       {"Keys", DevicePage::keys},
                                       {"Gamepad", DevicePage::pad}}};
        const auto prepare = [&] {
            settings_pages(editor, tabs, actions);
            layout_settings(ui, editor);
        };
        editor.open(2);
        prepare();
        if (editor.tab() != 2 || editor.capture.waiting())
            return 25;
        editor.open(3);
        settings_pages(editor, tabs, actions);
        if (editor.tab() != 0)
            return 26;
        editor.open(0);
        prepare();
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
        prepare();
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
        prepare();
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
