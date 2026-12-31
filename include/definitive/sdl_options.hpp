#pragma once
#include "sdl_actions.hpp"
#include "sdl_overlay.hpp"
#include "settings_menu.hpp"

namespace def::sdl {
using Option = SettingRow;
namespace detail {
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

inline MenuRow option_row(const Option& option) {
    return {MenuRowKind::value, option.label, option.value,
            option.enabled ? "" : option.value.empty() ? "Unavailable" : option.value};
}

inline Menu::Result option_event(Menu& menu, const SDL_Event& e, const std::optional<Pointer>& p) {
    if (option_tap(p)) return menu.tap(p->x, p->y);
    if (e.type == SDL_EVENT_MOUSE_WHEEL) menu.scroll(int(e.wheel.y));
    if (auto c = option_command(e)) return menu.command(*c);
    return {};
}

inline void paint_menu(Overlay& ui, Menu& menu, std::string_view title, MenuHints hints = {}) {
    const auto box = ui.output();
    ui.paint(box.w, box.h, menu.draw(box, title, hints));
}
} // namespace detail

class Options {
    Menu menu_;
    static constexpr MenuStyle style{.footer_rows = 1, .list = true, .skip_disabled = true,
                                     .outside_closes = false, .autosize = true};
public:
    void reset() { menu_.open(0); }
    int selected() const { return menu_.row(); }
    Box row_bounds(int row) const { return menu_.row_bounds(row); }
    void layout(Box safe, int rows) {
        menu_.pages({{"", std::vector<MenuRow>(rows)}});
        if (!menu_.is_open()) reset();
        menu_.layout(safe, style);
    }
    void draw(Overlay& ui, std::string_view title, std::span<const Option> items,
              std::string_view footer = {}) {
        MenuPage page{"", {}};
        for (const auto& item : items) page.rows.push_back(detail::option_row(item));
        menu_.pages({std::move(page)});
        if (!menu_.is_open()) reset();
        menu_.layout(ui.safe(), style);
        detail::paint_menu(ui, menu_, title, {std::string(footer)});
    }

    static constexpr int back = -1, none = -2;
    int event(const SDL_Event& e, const std::optional<Pointer>& p) {
        // The single-page API reports confirmation without a direction.
        if (auto c = detail::option_command(e); c == MenuCommand::Left || c == MenuCommand::Right)
            return none;
        switch (detail::option_event(menu_, e, p).kind) {
        case Menu::Kind::close: return back;
        case Menu::Kind::adjust: case Menu::Kind::activate: return selected();
        default: return none;
        }
    }
};

enum class DevicePage { settings, keys, pad };
struct Tab {
    std::string_view title;
    DevicePage device = DevicePage::settings;
    std::span<const Option> items{};
};

template <class Action, std::size_t N> class Settings {
    using Map = Actions<Action, N>;
    Menu menu_;
    static constexpr MenuStyle style{.max_rows = 9, .skip_disabled = true,
                                     .outside_closes = false, .autosize = true, .binding_label_activates = false};
    static std::string name(ActionBinding b, bool pad, int column) {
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

    void pages(std::span<const Tab> tabs, const Map* actions = nullptr) {
        std::vector<MenuPage> pages;
        for (const auto& tab : tabs) {
            MenuPage page{tab.title, {}};
            if (tab.device == DevicePage::settings) {
                for (const auto& item : tab.items) page.rows.push_back(detail::option_row(item));
            } else {
                page.binding_columns = true;
                const bool pad = tab.device == DevicePage::pad;
                for (std::size_t i = 0; i < N; ++i) {
                    const auto a = actions ? actions->binding(i) : ActionBinding{};
                    page.rows.push_back({MenuRowKind::binding, std::string(a.label), actions ? name(a, pad, 0) : "",
                                         {}, actions ? name(a, pad, 1) : "", 2,
                                         pad ? BindingDevice::gamepad : BindingDevice::keyboard});
                }
                page.rows.push_back({MenuRowKind::action, pad ? "Reset gamepad buttons" : "Reset keys"});
            }
            pages.push_back(std::move(page));
        }
        menu_.pages(std::move(pages));
    }

public:
    enum class Kind { none, back, adjust, changed };
    struct Result {
        Kind kind{};
        int tab{}, row{}, direction{1};
    };
    void open(int initial_tab = 0) { menu_.open(std::max(0, initial_tab)); }
    void cancel_capture() { menu_.capture.cancel(); }
    bool waiting() const { return menu_.capture.waiting(); }
    int tab() const { return menu_.tab(); }
    int column() const { return int(menu_.capture.slot); }
    int selected() const { return menu_.row(); }
    void layout(Box safe, std::span<const Tab> tabs) {
        if (tabs.empty()) throw std::invalid_argument("empty settings");
        pages(tabs);
        menu_.layout(safe, style);
    }
    void draw(Overlay& ui, std::span<const Tab> tabs, const Map& actions, std::string_view warning = {},
              bool touch = false) {
        if (tabs.empty()) throw std::invalid_argument("empty settings");
        pages(tabs, &actions);
        menu_.layout(ui.safe(), style);
        detail::paint_menu(ui, menu_, "Settings",
                          {touch ? "Tap to change" : tabs[tab()].device == DevicePage::settings
                               ? "Arrows: choose and change" : "Enter: change, Delete: clear",
                           {}, touch ? "Drag to scroll" : "Tab / shoulder buttons: change tabs",
                           std::string(warning)});
    }

    template <class Allow>
    Result event(const SDL_Event& e, const std::optional<Pointer>& p, Map& actions, Allow allow,
                 std::span<const Tab> tabs) {
        if (tabs.empty()) return {};
        pages(tabs, &actions);
        const auto device = tabs[tab()].device;
        const bool pad_page = device == DevicePage::pad;
        auto& capture = menu_.capture;
        Menu::Result result;
        if (waiting() && !detail::option_tap(p)) {
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.repeat) return {};
            const auto key = e.type == SDL_EVENT_KEY_DOWN ? e.key.scancode : SDL_SCANCODE_UNKNOWN;
            const auto pad = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? SDL_GamepadButton(e.gbutton.button)
                                                                    : SDL_GAMEPAD_BUTTON_INVALID;
            if (key == SDL_SCANCODE_ESCAPE || key == SDL_SCANCODE_AC_BACK || pad == SDL_GAMEPAD_BUTTON_START)
                cancel_capture();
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
        result = detail::option_event(menu_, e, p);
        if (result.kind == Menu::Kind::close) return {Kind::back};
        if (result.kind == Menu::Kind::clear) {
            if (pad_page) actions.unbind_button(selected(), column());
            else actions.unbind_key(selected(), column());
            return {Kind::changed};
        }
        if (result.kind != Menu::Kind::adjust && result.kind != Menu::Kind::activate) return {};
        if (device == DevicePage::settings) return {Kind::adjust, tab(), selected(), result.direction};
        if (pad_page) actions.reset_buttons();
        else actions.reset_keys();
        return {Kind::changed};
    }
};
} // namespace def::sdl
