#pragma once
#include "bindings.hpp"
#include "overlay.hpp"
#include "sdl_gamepads.hpp"
#include "sdl_pointer.hpp"
#include <algorithm>
#include <bitset>
#include <sstream>
#include <variant>

namespace def::sdl {

// The row index is the game's action ID. Neither labels nor device codes
// need to be interpreted by the simulation.
struct ActionBinding {
    std::string_view label;
    SDL_Scancode key, alternate = SDL_SCANCODE_UNKNOWN;
    SDL_GamepadButton button = SDL_GAMEPAD_BUTTON_INVALID;
};

template <class Action> struct Directions {
    Action left, right, up, down;
};

template <class Action, std::size_t N> class Actions {
    using Mask = std::bitset<N>;
    using Keys = std::array<std::array<SDL_Scancode, 2>, N>;
    using Buttons = std::array<std::array<SDL_GamepadButton, 1>, N>;
    std::array<ActionBinding, N> defaults_;
    Keys keys_{};
    Buttons buttons_{};
    std::optional<Directions<Action>> stick_;
    struct Pad {
        Mask buttons, x, y;
    };
    struct Contact {
        std::optional<std::size_t> control;
        Uint64 id{};
        bool finger{};
        Mask active;
    };
    std::array<Pad, Gamepads<>::capacity()> pads_{};
    std::array<Contact, 16> contacts_{};
    Mask first_, second_, held_, pressed_, released_;

    void merge() {
        Mask next = first_ | second_;
        for (const auto& pad : pads_)
            next |= pad.buttons | pad.x | pad.y;
        for (const auto& p : contacts_)
            next |= p.active;
        pressed_ |= next & ~held_;
        released_ |= held_ & ~next;
        held_ = next;
    }
    static constexpr std::size_t id(Action a) { return static_cast<std::size_t>(a); }
    static Mask axis(int v, int threshold, Action negative, Action positive) {
        Mask m;
        if (v < -threshold)
            m.set(id(negative));
        if (v > threshold)
            m.set(id(positive));
        return m;
    }

public:
    explicit Actions(std::array<ActionBinding, N> bindings, std::optional<Directions<Action>> stick = {})
        : defaults_(bindings), stick_(stick) {
        reset();
    }
    void reset() {
        clear();
        for (std::size_t i = 0; i < N; ++i) {
            keys_[i] = {defaults_[i].key, defaults_[i].alternate};
            buttons_[i] = {defaults_[i].button};
        }
    }
    void clear() {
        contacts_ = {};
        pads_ = {};
        first_.reset();
        second_.reset();
        held_.reset();
        consume();
    }
    void consume() {
        pressed_.reset();
        released_.reset();
    }
    void cancel_pointers() {
        contacts_ = {};
        merge();
    }
    bool held(Action a) const { return held_.test(id(a)); }
    bool pressed(Action a) const { return pressed_.test(id(a)); }
    bool released(Action a) const { return released_.test(id(a)); }
    ActionBinding binding(std::size_t i) const {
        return {defaults_.at(i).label, keys_[i][0], keys_[i][1], buttons_[i][0]};
    }
    bool bind(std::size_t i, std::size_t slot, SDL_Scancode key) {
        if (key <= SDL_SCANCODE_UNKNOWN || key >= SDL_SCANCODE_COUNT ||
            !rebind(keys_, i, slot, key, SDL_SCANCODE_UNKNOWN))
            return false;
        clear();
        return true;
    }
    bool bind(std::size_t i, SDL_GamepadButton button) {
        if (button < 0 || button >= SDL_GAMEPAD_BUTTON_COUNT ||
            !rebind(buttons_, i, 0, button, SDL_GAMEPAD_BUTTON_INVALID))
            return false;
        clear();
        return true;
    }
    // The host chooses which events reach this context. Ignore repeats after
    // a focus change and require a fresh press after a clear or rebind.
    void event(const SDL_Event& e, int device = -1) {
        if (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) {
            if (e.key.repeat)
                return;
            if (auto i = action_for(keys_, e.key.scancode, SDL_SCANCODE_UNKNOWN))
                (keys_[*i][0] == e.key.scancode ? first_ : second_).set(*i, e.type == SDL_EVENT_KEY_DOWN);
        } else {
            if (device < 0 || std::size_t(device) >= pads_.size())
                return;
            auto& pad = pads_[device];
            if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e.type == SDL_EVENT_GAMEPAD_BUTTON_UP) {
                if (auto i =
                        action_for(buttons_, SDL_GamepadButton(e.gbutton.button), SDL_GAMEPAD_BUTTON_INVALID))
                    pad.buttons.set(*i, e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN);
            } else if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && stick_) {
                if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX)
                    pad.x = axis(e.gaxis.value, 12000, stick_->left, stick_->right);
                if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY)
                    pad.y = axis(e.gaxis.value, 12000, stick_->up, stick_->down);
            } else if (e.type == SDL_EVENT_GAMEPAD_REMOVED)
                pad = {};
        }
        merge();
    }

    // One gesture owns one button or two-axis pad until release. A dragged
    // pad may extend beyond its bounds without turning into a button press.
    using Control = std::variant<Action, Directions<Action>>;
    void pointer(const Pointer& p, const TouchLayout& layout, std::span<const Control> controls) {
        if (layout.editing() || controls.size() != layout.boxes().size())
            return;
        auto found = std::ranges::find_if(
            contacts_, [&](const auto& c) { return c.control && c.id == p.id && c.finger == p.finger; });
        if (p.phase == Phase::down) {
            auto hit = layout.screen_hit(p.x, p.y);
            if (!hit || found != contacts_.end())
                return;
            found = std::ranges::find_if(contacts_, [](const auto& c) { return !c.control; });
            if (found == contacts_.end())
                return;
            *found = {*hit, p.id, p.finger, {}};
        }
        if (found == contacts_.end())
            return;
        if (p.phase == Phase::up || p.phase == Phase::cancel)
            *found = {};
        else {
            const auto i = *found->control;
            auto box = layout.screen(i);
            if (auto move = std::get_if<Directions<Action>>(&controls[i])) {
                found->active = axis(p.x - box.x - box.w / 2, box.w / 8, move->left, move->right) |
                                axis(p.y - box.y - box.h / 2, box.h / 8, move->up, move->down);
            } else {
                found->active.set(id(std::get<Action>(controls[i])), box.contains(p.x, p.y));
            }
        }
        merge();
    }
    std::string save() const {
        std::ostringstream out;
        out << "bindings-v1";
        for (std::size_t i = 0; i < N; ++i)
            out << ' ' << keys_[i][0] << ' ' << keys_[i][1] << ' ' << buttons_[i][0];
        return out.str();
    }
    // Stored rows belong to one game/schema. Reject the entire edit on
    // corruption or a shortcut reserved by the game shell.
    template <class Allow> bool restore(std::string_view text, Allow allow) {
        std::istringstream in{std::string(text)};
        std::string tag;
        if (!(in >> tag) || tag != "bindings-v1")
            return false;
        Keys keys{};
        Buttons buttons{};
        std::bitset<SDL_SCANCODE_COUNT> seen;
        std::bitset<SDL_GAMEPAD_BUTTON_COUNT> used;
        for (std::size_t i = 0; i < N; ++i) {
            int a, b, c;
            if (!(in >> a >> b >> c) || a < 0 || b < 0 || a >= SDL_SCANCODE_COUNT ||
                b >= SDL_SCANCODE_COUNT || c < -1 || c >= SDL_GAMEPAD_BUTTON_COUNT)
                return false;
            for (int k : {a, b}) {
                if (!k)
                    continue;
                if (seen.test(k) || !allow(SDL_Scancode(k)))
                    return false;
                seen.set(k);
            }
            if (c >= 0) {
                if (used.test(c) || !allow(SDL_GamepadButton(c)))
                    return false;
                used.set(c);
            }
            keys[i] = {SDL_Scancode(a), SDL_Scancode(b)};
            buttons[i] = {SDL_GamepadButton(c)};
        }
        if (in >> tag)
            return false;
        keys_ = keys;
        buttons_ = buttons;
        clear();
        return true;
    }
};
} // namespace def::sdl
