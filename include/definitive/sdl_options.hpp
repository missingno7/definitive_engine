#pragma once
#include "menu.hpp"
#include "sdl_actions.hpp"
#include "sdl_overlay.hpp"
#include "settings_rows.hpp"

namespace def::sdl {
using Option = SettingRow;

// One page at a time. Clients supply the content and decide what selection
// means. Keep input hit testing and rendering on the same safe-area grid.
class Options {
    MenuCursor cursor_;
    int count_{};
    std::vector<bool> enabled_;

    bool enabled(int row) const {
        return enabled_.empty() || (row < int(enabled_.size()) && enabled_[row]);
    }
    Box panel_{};
    int height_{};
    Box cell(int row) const {
        return {panel_.x + height_ / 3, panel_.y + (row + 1) * height_, panel_.w - 2 * (height_ / 3),
                height_};
    }

public:
    void reset() { cursor_ = {}; enabled_.clear(); }
    int selected() const { return cursor_.row; }
    Box row_bounds(int row) const { return cell(row); }
    void layout(Box safe, int rows) {
        count_ = rows;
        cursor_.reveal(rows, rows);
        height_ = std::max(1, std::min(safe.h / (rows + 5), safe.w / 12));
        const int w = std::min(safe.w, 7 * height_);
        const int h = (rows + 2) * height_;
        panel_ = {safe.x + (safe.w - w) / 2, safe.y + (safe.h - h) / 2, w, h};
    }
    void draw(Overlay& ui, std::string_view title, std::span<const Option> items,
              std::string_view footer = {}) {
        enabled_.clear();
        for (const auto& item : items)
            enabled_.push_back(item.enabled);
        layout(ui.safe(), int(items.size()));
        ui.fill(ui.output(), {2, 6, 14, 154});
        ui.fill(panel_, {18, 28, 44, 248}, height_ / 4);
        const Color gold{255, 209, 94}, light{240, 246, 255}, muted{158, 190, 218};
        ui.text(cell(-1), title, height_ * 3 / 5, gold);
        for (int i = 0; i < count_; ++i) {
            auto box = cell(i);
            const auto& item = items[i];
            const bool focus = i == cursor_.row;
            if (focus)
                ui.fill(box, {38, 83, 128}, height_ / 7);
            const int pad = height_ / 4;
            box.x += pad;
            box.w -= 2 * pad;
            auto left = box;
            if (!item.value.empty()) {
                left.w = box.w / 2;
                box.x += left.w;
                box.w -= left.w;
                ui.text(box, item.value, height_ * 9 / 20, focus ? gold : muted, Align::right);
            }
            ui.text(left, item.label, height_ / 2, item.enabled ? light : muted, Align::left);
        }
        ui.text(cell(count_), footer, height_ * 3 / 8, muted);
    }

    // Negative results represent back or no selection, respectively.
    static constexpr int back = -1, none = -2;
    int event(const SDL_Event& e, const std::optional<Pointer>& p) {
        const auto key = e.type == SDL_EVENT_KEY_DOWN ? e.key.scancode : SDL_SCANCODE_UNKNOWN;
        const int pad = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? e.gbutton.button : -1;
        if (key == SDL_SCANCODE_UP || pad == SDL_GAMEPAD_BUTTON_DPAD_UP)
            cursor_.step(count_, -1, [&](int row) { return enabled(row); });
        else if (key == SDL_SCANCODE_DOWN || pad == SDL_GAMEPAD_BUTTON_DPAD_DOWN)
            cursor_.step(count_, 1, [&](int row) { return enabled(row); });
        else if (e.type == SDL_EVENT_KEY_DOWN && e.key.repeat)
            return none;
        else if (key == SDL_SCANCODE_ESCAPE || key == SDL_SCANCODE_AC_BACK ||
                 pad == SDL_GAMEPAD_BUTTON_EAST || pad == SDL_GAMEPAD_BUTTON_BACK)
            return back;
        else if (key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER || key == SDL_SCANCODE_SPACE ||
                 pad == SDL_GAMEPAD_BUTTON_SOUTH)
            return count_ && enabled(cursor_.row) ? cursor_.row : none;
        else if (p && p->phase == Phase::down) {
            for (int i = 0; i < count_; ++i)
                if (cell(i).contains(p->x, p->y) && cursor_.select(i, count_, [&](int row) { return enabled(row); }))
                    return i;
        }
        return none;
    }
};

enum class DevicePage { settings, keys, pad };
struct Tab {
    std::string_view title;
    DevicePage device = DevicePage::settings;
    std::span<const Option> items{};
};

// Tab definitions and option values stay with the client. Binding pages come
// from the action table and use the same grid for focus, drawing and hit tests.
template <class Action, std::size_t N> class Settings {
    using Map = Actions<Action, N>;
    int tab_{}, column_{}, unit_{1};
    Box panel_{};
    bool waiting_{}, invalid_{};
    MenuCursor cursor_{};
    static constexpr Color ink{239, 245, 251}, dim{159, 184, 207}, gold{255, 210, 107};
    Box line(int n) const { return {panel_.x + unit_ / 2, panel_.y + n * unit_, panel_.w - unit_, unit_}; }
    static Box part(Box b, int index, int count) {
        const int x = b.w * index / count;
        return {b.x + x, b.y, b.w * (index + 1) / count - x, b.h};
    }
    static Box inset(Box b, int x, int y) { return {b.x + x, b.y + y, b.w - 2 * x, b.h - 2 * y}; }
    Box button(int i) const { return inset(part(line(0), i, 5), unit_ / 12, unit_ / 7); }
    Box tab_box(int index, int total) const { return part(line(1), index, total); }
    Box row_box(int index) const { return line(3 + index - cursor_.first); }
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
    int rows(const Tab& t) const {
        return t.device == DevicePage::settings ? int(t.items.size()) : int(N) + 1;
    }
    void select_tab(int i) {
        tab_ = i;
        column_ = 0;
        cursor_ = {};
        waiting_ = invalid_ = false;
    }

public:
    enum class Kind { none, back, adjust, changed };
    struct Result {
        Kind kind{};
        int tab{}, row{}, direction{1};
    };
    void open(int initial_tab = 0) { select_tab(std::max(initial_tab, 0)); }
    void cancel_capture() { waiting_ = invalid_ = false; }
    bool waiting() const { return waiting_; }
    int tab() const { return tab_; }
    int column() const { return column_; }
    int selected() const { return cursor_.row; }
    void layout(Box safe, std::span<const Tab> tabs) {
        if (tabs.empty())
            throw std::invalid_argument("empty settings");
        if (tab_ >= int(tabs.size()))
            select_tab(0);
        int lines = 1;
        for (auto& page : tabs)
            lines = std::max(lines, rows(page));
        lines = std::min(lines, 9);
        unit_ = std::max(1, std::min(safe.h / (lines + 5), safe.w / 12));
        const int w = std::min(safe.w, unit_ * 16), h = unit_ * (lines + 4);
        panel_ = {safe.x + (safe.w - w) / 2, safe.y + (safe.h - h) / 2, w, h};
        cursor_.reveal(rows(tabs[tab_]), lines);
    }
    void draw(Overlay& ui, std::span<const Tab> tabs, const Map& actions, std::string_view warning = {},
              bool touch = false) {
        layout(ui.safe(), tabs);
        auto& current = tabs[tab_];
        bool bind = current.device != DevicePage::settings;
        bool pad = current.device == DevicePage::pad;
        auto u = unit_;
        ui.fill(ui.output(), {2, 6, 14, 164});
        ui.fill(panel_, {16, 26, 41, 252}, u / 3);
        ui.text(line(0), "Settings", u * 3 / 5, ink);
        ui.fill(button(4), {42, 62, 81}, u / 8);
        ui.text(button(4), waiting_ ? "Cancel" : "Back", u * 2 / 5, ink);
        if (waiting_) {
            ui.fill(button(0), {100, 56, 60}, u / 8);
            ui.text(button(0), "Clear", u * 2 / 5, ink);
        }
        for (int i = 0; i < int(tabs.size()); ++i) {
            auto b = tab_box(i, int(tabs.size()));
            const bool focus = i == tab_;
            ui.fill(inset(b, 1, 1), focus ? Color{39, 75, 108} : Color{25, 41, 60}, u / 10);
            if (focus)
                ui.fill({b.x, b.y + b.h - u / 15, b.w, std::max(1, u / 15)}, gold);
            ui.text(inset(b, u / 10, 0), tabs[i].title, u * 9 / 20, focus ? gold : dim);
        }
        if (bind) {
            auto label = line(2);
            ui.text(inset(part(label, 0, 3), u / 3, 0), "Action", u * 3 / 8, dim, Align::left);
            ui.text(part(label, 1, 3), "Primary", u * 3 / 8, dim);
            ui.text(part(label, 2, 3), "Secondary", u * 3 / 8, dim);
        }
        for (int i = cursor_.first; i < cursor_.first + cursor_.visible && i < rows(current); ++i) {
            const bool selected = i == cursor_.row;
            auto b = row_box(i);
            if (!bind)
                b.y -= u / 2;
            if (selected || i % 2 == 0)
                ui.fill(inset(b, 0, 1), selected ? Color{34, 68, 99} : Color{21, 34, 52}, u / 9);
            if (bind && i < int(N)) {
                auto a = actions.binding(i);
                ui.text(inset(part(b, 0, 3), u / 3, 0), a.label, u * 9 / 20, ink, Align::left);
                for (int col = 0; col < 2; ++col) {
                    const bool focus = selected && col == column_;
                    auto box = inset(part(b, col + 1, 3), u / 10, u / 10);
                    ui.fill(box, focus ? gold : Color{35, 51, 70}, u / 8);
                    auto text =
                        focus && waiting_ ? (pad ? "Press a button" : "Press a key") : name(a, pad, col);
                    ui.text(inset(box, u / 8, 0), text, u * 2 / 5, focus ? Color{12, 24, 39} : ink);
                }
            } else if (bind) {
                ui.text(inset(b, u / 3, 0), pad ? "Reset gamepad buttons" : "Reset keys", u * 9 / 20,
                        selected ? gold : dim, Align::left);
            } else {
                const auto& item = current.items[i];
                auto text = inset(b, u / 3, 0);
                ui.text(item.value.empty() ? text : part(text, 0, 2), item.label, u * 9 / 20, item.enabled ? ink : dim,
                        Align::left);
                ui.text(part(text, 1, 2), item.value, u * 9 / 20, selected ? gold : dim, Align::right);
            }
        }
        auto footer = line(panel_.h / u - 1);
        auto note = !warning.empty() ? warning
                    : invalid_       ? "Reserved input"
                    : touch          ? ""
                    : waiting_       ? "Press Esc or Start to cancel"
                    : bind           ? "Tab / shoulder buttons    Change tab      Delete    Clear binding"
                                     : "Tab / shoulder buttons    Change tab";
        if (!note.empty())
            ui.text(footer, note, u / 3, dim);
    }
    template <class Allow>
    Result event(const SDL_Event& e, const std::optional<Pointer>& p, Map& actions, Allow allow,
                 std::span<const Tab> tabs) {
        const auto key = e.type == SDL_EVENT_KEY_DOWN ? e.key.scancode : SDL_SCANCODE_UNKNOWN;
        const auto pad = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? SDL_GamepadButton(e.gbutton.button)
                                                                 : SDL_GAMEPAD_BUTTON_INVALID;
        const bool tap = p && p->phase == Phase::down;
        if (tabs.empty() || tab_ >= int(tabs.size()))
            return {};
        const auto& page = tabs[tab_];
        const bool binding = page.device != DevicePage::settings;
        const bool gamepad = page.device == DevicePage::pad;
        const int n = rows(page);
        const auto enabled = [&](int row) { return binding || page.items[row].enabled; };
        const bool back = key == SDL_SCANCODE_ESCAPE || key == SDL_SCANCODE_AC_BACK;
        auto clear = [&] {
            waiting_ = invalid_ = false;
            if (gamepad)
                actions.unbind_button(cursor_.row, column_);
            else
                actions.unbind_key(cursor_.row, column_);
            return Result{Kind::changed};
        };
        if (waiting_) {
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.repeat)
                return {};
            if (tap && button(0).contains(p->x, p->y))
                return clear();
            if (tap || back || pad == SDL_GAMEPAD_BUTTON_START)
                waiting_ = invalid_ = false;
            else if (gamepad && pad != SDL_GAMEPAD_BUTTON_INVALID) {
                invalid_ = !allow(pad) || !actions.bind(cursor_.row, column_, pad);
                if (!invalid_) {
                    waiting_ = false;
                    return {Kind::changed};
                }
            } else if (!gamepad && key != SDL_SCANCODE_UNKNOWN) {
                invalid_ = !allow(key) || !actions.bind(cursor_.row, column_, key);
                if (!invalid_) {
                    waiting_ = false;
                    return {Kind::changed};
                }
            }
            return {};
        }
        if (key == SDL_SCANCODE_UP || pad == SDL_GAMEPAD_BUTTON_DPAD_UP) {
            cursor_.step(n, -1, enabled);
            return {};
        }
        if (key == SDL_SCANCODE_DOWN || pad == SDL_GAMEPAD_BUTTON_DPAD_DOWN) {
            cursor_.step(n, 1, enabled);
            return {};
        }
        if (e.type == SDL_EVENT_MOUSE_WHEEL) {
            cursor_.scroll(n, int(e.wheel.y), enabled);
            return {};
        }
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.repeat)
            return {};
        if (back || pad == SDL_GAMEPAD_BUTTON_EAST || pad == SDL_GAMEPAD_BUTTON_BACK ||
            (tap && button(4).contains(p->x, p->y)))
            return {Kind::back};
        int delta = 0;
        if (key == SDL_SCANCODE_TAB)
            delta = (e.key.mod & SDL_KMOD_SHIFT) ? -1 : 1;
        if (pad == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)
            delta = -1;
        if (pad == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)
            delta = 1;
        int total = int(tabs.size());
        if (delta) {
            select_tab(step_tab(tab_, total, delta));
            return {};
        }
        if (binding && cursor_.row < int(N) && key == SDL_SCANCODE_DELETE)
            return clear();
        bool activate = key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER ||
                        key == SDL_SCANCODE_SPACE || pad == SDL_GAMEPAD_BUTTON_SOUTH;
        if (tap) {
            for (int i = 0; i < total; ++i) {
                if (tab_box(i, total).contains(p->x, p->y)) {
                    select_tab(i);
                    return {};
                }
            }
            for (int i = cursor_.first; i < cursor_.first + cursor_.visible && i < n; ++i) {
                auto b = row_box(i);
                if (!binding)
                    b.y -= unit_ / 2;
                if (!b.contains(p->x, p->y))
                    continue;
                if (!cursor_.select(i, n, enabled)) return {};
                if (binding && i < int(N)) {
                    if (part(b, 0, 3).contains(p->x, p->y))
                        return {};
                    column_ = part(b, 2, 3).contains(p->x, p->y) ? 1 : 0;
                }
                activate = true;
                break;
            }
        }
        const bool left = key == SDL_SCANCODE_LEFT || pad == SDL_GAMEPAD_BUTTON_DPAD_LEFT;
        const bool right = key == SDL_SCANCODE_RIGHT || pad == SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
        if (!n)
            return {};
        if (!binding) {
            if ((activate || left || right) && enabled(cursor_.row))
                return {Kind::adjust, tab_, cursor_.row, left ? -1 : 1};
        } else if (activate) {
            if (cursor_.row == int(N)) {
                if (gamepad)
                    actions.reset_buttons();
                else
                    actions.reset_keys();
                return {Kind::changed};
            }
            waiting_ = true;
        } else if (left || right)
            column_ = right ? 1 : 0;
        return {};
    }
};
} // namespace def::sdl
