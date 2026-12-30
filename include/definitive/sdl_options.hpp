#pragma once
#include "menu.hpp"
#include "sdl_actions.hpp"
#include "sdl_overlay.hpp"

namespace def::sdl {
struct Option {
    std::string label, value{};
};

// One page at a time. Clients supply the content and decide what selection
// means. Keep input hit testing and rendering on the same safe-area grid.
class Options {
    MenuCursor cursor_;
    int count_{};
    Box panel_{};
    int height_{};
    Box cell(int row) const {
        return {panel_.x + height_ / 3, panel_.y + (row + 1) * height_, panel_.w - 2 * (height_ / 3),
                height_};
    }

public:
    void reset() { cursor_ = {}; }
    int selected() const { return cursor_.row; }
    void layout(Box safe, int rows) {
        count_ = rows;
        cursor_.reveal(rows, rows);
        height_ = std::max(1, std::min(safe.h / (rows + 3), safe.w / 7));
        const int w = std::min(safe.w, 9 * height_);
        const int h = (rows + 2) * height_;
        panel_ = {safe.x + (safe.w - w) / 2, safe.y + (safe.h - h) / 2, w, h};
    }
    void draw(Overlay& ui, std::string_view title, std::span<const Option> items,
              std::string_view footer = {}) {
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
            ui.text(left, item.label, height_ / 2, light, Align::left);
        }
        ui.text(cell(count_), footer, height_ * 3 / 8, muted);
    }

    // Negative results represent back or no selection, respectively.
    static constexpr int back = -1, none = -2;
    int event(const SDL_Event& e, const std::optional<Pointer>& p) {
        const auto key = e.type == SDL_EVENT_KEY_DOWN ? e.key.scancode : SDL_SCANCODE_UNKNOWN;
        const int pad = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? e.gbutton.button : -1;
        if (key == SDL_SCANCODE_UP || pad == SDL_GAMEPAD_BUTTON_DPAD_UP)
            cursor_.step(count_, -1);
        else if (key == SDL_SCANCODE_DOWN || pad == SDL_GAMEPAD_BUTTON_DPAD_DOWN)
            cursor_.step(count_, 1);
        else if (e.type == SDL_EVENT_KEY_DOWN && e.key.repeat)
            return none;
        else if (key == SDL_SCANCODE_ESCAPE || key == SDL_SCANCODE_AC_BACK ||
                 pad == SDL_GAMEPAD_BUTTON_EAST || pad == SDL_GAMEPAD_BUTTON_BACK)
            return back;
        else if (key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER || key == SDL_SCANCODE_SPACE ||
                 pad == SDL_GAMEPAD_BUTTON_SOUTH)
            return cursor_.row;
        else if (p && p->phase == Phase::down) {
            for (int i = 0; i < count_; ++i)
                if (cell(i).contains(p->x, p->y) && cursor_.select(i, count_))
                    return i;
        }
        return none;
    }
};

// A single controls page can edit both keyboard slots and a gamepad button.
// The game reserves its own shortcuts. Back always remains accessible.
template <class Action, std::size_t N> class BindingEditor {
    Options menu_;
    int slot_{};
    bool waiting_{}, invalid_{};
    using Map = Actions<Action, N>;

public:
    void open() {
        menu_.reset();
        slot_ = 0;
        waiting_ = invalid_ = false;
    }
    bool waiting() const { return waiting_; }
    void draw(Overlay& ui, const Map& actions) {
        std::array<Option, N + 3> rows{};
        rows[0] = {"Input", slot_ == 0 ? "Keyboard" : slot_ == 1 ? "Alternate key" : "Gamepad"};
        for (std::size_t i = 0; i < N; ++i) {
            auto b = actions.binding(i);
            const auto key = slot_ == 0 ? b.key : b.alternate;
            const char* name = slot_ == 2 ? (b.button == SDL_GAMEPAD_BUTTON_INVALID
                                                 ? nullptr
                                                 : SDL_GetGamepadStringForButton(b.button))
                                          : SDL_GetScancodeName(key);
            rows[i + 1] = {std::string(b.label), name && *name ? name : "Unassigned"};
        }
        rows[N + 1] = {"Restore defaults"};
        rows[N + 2] = {"Back"};
        if (waiting_)
            rows[menu_.selected()].value = slot_ == 2 ? "Press a button" : "Press a key";
        menu_.draw(ui, "Controls", rows,
                   invalid_   ? "Reserved input"
                   : waiting_ ? "Esc, Start or tap to cancel"
                              : "");
    }
    enum class Result { editing, changed, close };
    template <class Allow>
    Result event(const SDL_Event& e, const std::optional<Pointer>& p, Map& actions, Allow allow) {
        if (waiting_) {
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.repeat)
                return Result::editing;
            const auto key = e.type == SDL_EVENT_KEY_DOWN ? e.key.scancode : SDL_SCANCODE_UNKNOWN;
            const auto pad = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? SDL_GamepadButton(e.gbutton.button)
                                                                     : SDL_GAMEPAD_BUTTON_INVALID;
            if (key == SDL_SCANCODE_ESCAPE || key == SDL_SCANCODE_AC_BACK ||
                pad == SDL_GAMEPAD_BUTTON_START || (p && p->phase == Phase::down)) {
                waiting_ = invalid_ = false;
                return Result::editing;
            }
            const std::size_t i = menu_.selected() - 1;
            if (slot_ == 2 && pad != SDL_GAMEPAD_BUTTON_INVALID)
                invalid_ = !allow(pad) || !actions.bind(i, pad);
            else if (slot_ != 2 && key != SDL_SCANCODE_UNKNOWN)
                invalid_ = !allow(key) || !actions.bind(i, slot_, key);
            else
                return Result::editing;
            if (invalid_)
                return Result::editing;
            waiting_ = false;
            return Result::changed;
        }
        const int row = menu_.event(e, p);
        if (row == Options::back || row == int(N) + 2)
            return Result::close;
        if (row == 0)
            slot_ = (slot_ + 1) % 3;
        else if (row == int(N) + 1) {
            actions.reset();
            return Result::changed;
        } else if (row > 0)
            waiting_ = true;
        return Result::editing;
    }
};
} // namespace def::sdl
