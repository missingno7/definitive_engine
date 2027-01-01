#pragma once
#include "sdl_actions.hpp"
#include "sdl_overlay.hpp"
#include "settings_menu.hpp"

namespace def::sdl {

inline bool option_tap(const std::optional<Pointer>& p) { return p && p->phase == Phase::down; }

inline std::optional<MenuCommand> option_command(const SDL_Event& e) {
    if (e.type == SDL_EVENT_KEY_DOWN) {
        if (e.key.scancode == SDL_SCANCODE_AC_BACK && !e.key.repeat) return MenuCommand::Close;
        return menu_key(e.key.scancode, e.key.repeat, e.key.mod & SDL_KMOD_SHIFT, false, true);
    }
    PadControl control{};
    if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && pad_button(SDL_GamepadButton(e.gbutton.button), control))
        return menu_pad(control, false, true, false);
    return {};
}

inline Menu::Result option_event(Menu& menu, const SDL_Event& e, const std::optional<Pointer>& p) {
    if (option_tap(p)) return menu.tap(p->x, p->y);
    if (e.type == SDL_EVENT_MOUSE_WHEEL) menu.scroll(int(e.wheel.y));
    if (auto c = option_command(e)) return menu.command(*c);
    return {};
}

inline void paint_menu(const Overlay& ui, const Menu& menu, std::string_view title, const MenuHints& hints = {}) {
    const auto box = ui.output();
    ui.paint(box.w, box.h, menu.draw(title, hints));
}
enum class DevicePage { settings, keys, pad };
struct Tab {
    std::string_view title;
    DevicePage device = DevicePage::settings;
    std::span<const SettingRow> items{};
};

inline constexpr MenuStyle binding_menu_style{.max_rows = 9, .skip_disabled = true, .outside_closes = false,
                                              .autosize = true, .binding_label_activates = false};

struct SettingsResult {
    enum class Kind { none, back, adjust, changed };
    Kind kind{};
    int tab{}, row{}, direction{1};
};

namespace detail {
inline std::string binding_name(ActionBinding b, bool pad, int column) {
    if (pad) {
        const auto code = column ? b.alternate_button : b.button;
        if (code == SDL_GAMEPAD_BUTTON_INVALID)
            return "-";
        switch (code) {
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
            return "D-pad left";
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
            return "D-pad right";
        case SDL_GAMEPAD_BUTTON_DPAD_UP:
            return "D-pad up";
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
            return "D-pad down";
        default:
            break;
        }
        if (auto text = SDL_GetGamepadStringForButton(code)) {
            std::string value = text;
            if (!value.empty())
                value.front() = char(SDL_toupper(value.front()));
            return value;
        }
        return "-";
    }
    auto key = column ? b.alternate : b.key;
    return key == SDL_SCANCODE_UNKNOWN ? "-" : SDL_GetScancodeName(key);
}

} // namespace detail

template <class Action, std::size_t N>
void settings_pages(Menu& menu, std::span<const Tab> tabs, const Actions<Action, N>& actions) {
    std::vector<MenuPage> pages;
    for (const auto& tab : tabs) {
        MenuPage page{tab.title, {}};
        if (tab.device == DevicePage::settings) {
            for (const auto& item : tab.items)
                page.rows.push_back({MenuRowKind::value, item.label, item.value,
                                     item.enabled ? "" : item.value.empty() ? "Unavailable" : item.value});
        } else {
            page.binding_columns = true;
            const bool pad = tab.device == DevicePage::pad;
            for (std::size_t i = 0; i < N; ++i) {
                const auto a = actions.binding(i);
                page.rows.push_back({MenuRowKind::binding, std::string(a.label), detail::binding_name(a, pad, 0),
                                     {}, detail::binding_name(a, pad, 1), 2,
                                     pad ? BindingDevice::gamepad : BindingDevice::keyboard});
            }
            page.rows.push_back({MenuRowKind::action, pad ? "Reset gamepad buttons" : "Reset keys"});
        }
        pages.push_back(std::move(page));
    }
    menu.pages(std::move(pages));
}

// Where the rows are. A pointer finds them after this, whether they have been painted or not.
inline void layout_settings(const Overlay& ui, Menu& menu, bool touch = false) {
    auto style = binding_menu_style;
    style.touch = touch;
    if (touch) style.pixels_per_mm = ui.pixels_per_mm();
    menu.layout(ui.safe(), style, ui.output());
}

inline void paint_settings(const Overlay& ui, const Menu& menu, std::span<const Tab> tabs, std::string_view warning = {},
                           bool touch = false) {
    paint_menu(ui, menu, "Settings",
               {touch ? "Tap to change" : tabs[menu.tab()].device == DevicePage::settings
                    ? "Arrows: choose and change" : "Enter: change, Delete: clear",
                {}, touch ? "Arrows: scroll, tabs: change page" : "Tab / shoulder buttons: change tabs",
                std::string(warning)});
}

template <class Action, std::size_t N, class Allow>
SettingsResult settings_event(Menu& menu, const SDL_Event& e, const std::optional<Pointer>& p, Actions<Action, N>& actions, Allow allow,
             std::span<const Tab> tabs) {
    if (tabs.empty()) return {};
    using Kind = SettingsResult::Kind;
    const auto device = tabs[menu.tab()].device;
    const bool pad_page = device == DevicePage::pad;
    auto& capture = menu.capture;
    Menu::Result result;
    if (capture.waiting() && !option_tap(p)) {
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.repeat) return {};
        const auto key = e.type == SDL_EVENT_KEY_DOWN ? e.key.scancode : SDL_SCANCODE_UNKNOWN;
        const auto pad = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? SDL_GamepadButton(e.gbutton.button)
                                                                : SDL_GAMEPAD_BUTTON_INVALID;
        if (key == SDL_SCANCODE_ESCAPE || key == SDL_SCANCODE_AC_BACK || pad == SDL_GAMEPAD_BUTTON_START)
            capture.cancel();
        else if (key != SDL_SCANCODE_UNKNOWN) {
            if (capture.input(BindingDevice::keyboard, [&](int row, std::size_t slot) {
                    return allow(key) && actions.bind(row, slot, key) ? "" : "Reserved input";
                })) return {Kind::changed};
        } else if (pad != SDL_GAMEPAD_BUTTON_INVALID) {
            if (capture.input(BindingDevice::gamepad, [&](int row, std::size_t slot) {
                    return allow(pad) && actions.bind(row, slot, pad) ? "" : "Reserved input";
                })) return {Kind::changed};
        }
        return {};
    }
    result = option_event(menu, e, p);
    if (result.kind == Menu::Kind::close) return {Kind::back};
    if (result.kind == Menu::Kind::clear) {
        if (pad_page) actions.unbind_button(menu.row(), capture.slot);
        else actions.unbind_key(menu.row(), capture.slot);
        return {Kind::changed};
    }
    if (result.kind != Menu::Kind::adjust && result.kind != Menu::Kind::activate) return {};
    if (device == DevicePage::settings) return {Kind::adjust, menu.tab(), menu.row(), result.direction};
    if (pad_page) actions.reset_buttons();
    else actions.reset_keys();
    return {Kind::changed};
}
} // namespace def::sdl
