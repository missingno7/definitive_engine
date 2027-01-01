#pragma once
#include "bindings.hpp"
#include "touch_layout.hpp"
#include "press_latch.hpp"
#include "touch_stick.hpp"
#include "sdl_gamepads.hpp"
#include "sdl_pointer.hpp"
#include <algorithm>
#include <bitset>
#include <cmath>
#include <stdexcept>
#include <variant>

namespace def::sdl {

// The row index is the game's action ID. Neither labels nor device codes
// need to be interpreted by the simulation.
struct ActionBinding {
    std::string_view label;
    SDL_Scancode key, alternate = SDL_SCANCODE_UNKNOWN;
    SDL_GamepadButton button = SDL_GAMEPAD_BUTTON_INVALID;
    SDL_GamepadButton alternate_button = SDL_GAMEPAD_BUTTON_INVALID;
    std::string_view id{};
    bool bind_keys = true, bind_pad = true;
};

inline std::string binding_label(ActionBinding b, bool pad, int column, SDL_GamepadType style = SDL_GAMEPAD_TYPE_UNKNOWN) {
    if (pad) {
        const auto code = column ? b.alternate_button : b.button;
        if (code == SDL_GAMEPAD_BUTTON_INVALID)
            return "-";
        if (code == left_trigger_button || code == right_trigger_button) {
            const bool left = code == left_trigger_button;
            if (style == SDL_GAMEPAD_TYPE_PS3 || style == SDL_GAMEPAD_TYPE_PS4 || style == SDL_GAMEPAD_TYPE_PS5)
                return left ? "L2" : "R2";
            if (style == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO || style == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR ||
                style == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT || style == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT)
                return left ? "ZL" : "ZR";
            return left ? "LT" : "RT";
        }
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



template <class Action> struct Directions {
    Action left, right, up, down;
};

struct StickArea {
    std::size_t control;
    Box area;
    float radius;
};

template<class Bindings> constexpr unsigned binding_slots(bool pad) {
    if (pad) {
        if constexpr (requires { Bindings::pad_slots; }) return Bindings::pad_slots;
        else return 2;
    } else {
        if constexpr (requires { Bindings::key_slots; }) return Bindings::key_slots;
        else return 2;
    }
}

template<class Host, class Code> bool reserved_input(const Host& host, Code code) {
    if constexpr (requires { host.reserved(code); }) return host.reserved(code);
    else return false;
}

template <class Action, std::size_t N, unsigned KeySlots = 2, unsigned PadSlots = 2> class Actions {
    static_assert(KeySlots >= 1 && KeySlots <= 2 && PadSlots >= 1 && PadSlots <= 2);
    using Mask = std::bitset<N>;
    using Keys = std::array<std::array<SDL_Scancode, 2>, N>;
    using Buttons = std::array<std::array<SDL_GamepadButton, 2>, N>;
    std::array<ActionBinding, N> defaults_;
    Keys keys_{};
    Buttons buttons_{};
    std::optional<std::size_t> required_menu_button() const {
        for (std::size_t i = 0; i < N; ++i)
            if (defaults_[i].id == "menu" && std::ranges::any_of(buttons_[i], [](auto button) {
                    return button != SDL_GAMEPAD_BUTTON_INVALID;
                })) return i;
        return {};
    }
    std::optional<Directions<Action>> stick_;
    struct Pad {
        std::array<Mask, 2> buttons;
        Mask x, y;
        detail::TriggerButtons triggers;
    };
    struct Contact {
        std::optional<std::size_t> control;
        Uint64 id{};
        bool finger{};
        Mask active;
    };
    std::array<Pad, Gamepads<>::capacity()> pads_{};
    touch::Stick touch_stick_;
    std::optional<Directions<Action>> touch_directions_;
    std::array<Contact, 16> contacts_{};
    Mask first_, second_, held_, released_;
    PressLatch<Mask> pressed_;

    void merge() {
        Mask next = first_ | second_;
        for (const auto& pad : pads_)
            next |= pad.buttons[0] | pad.buttons[1] | pad.x | pad.y;
        for (const auto& p : contacts_)
            next |= p.active;
        if (touch_directions_) {
            const auto directions = touch_stick_.directions();
            const auto& map = *touch_directions_;
            if (directions.left) next.set(id(map.left));
            if (directions.right) next.set(id(map.right));
            if (directions.up) next.set(id(map.up));
            if (directions.down) next.set(id(map.down));
        }
        pressed_.remember(next & ~held_);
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
    struct PadEdge { SDL_GamepadButton button; bool down; };
    static std::optional<PadEdge> pad_edge(Pad& pad, const SDL_Event& e) {
        if ((e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e.type == SDL_EVENT_GAMEPAD_BUTTON_UP) &&
            e.gbutton.button < SDL_GAMEPAD_BUTTON_COUNT)
            return PadEdge{SDL_GamepadButton(e.gbutton.button), e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN};
        if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION) {
            const auto code = detail::trigger_button(e.gaxis.axis);
            if (code != SDL_GAMEPAD_BUTTON_INVALID)
                if (const auto edge = pad.triggers.edge(code, e.gaxis.value)) return PadEdge{code, *edge};
        }
        return {};
    }

public:
    static constexpr std::size_t count = N;
    static constexpr unsigned key_slots = KeySlots, pad_slots = PadSlots;
    explicit Actions(std::array<ActionBinding, N> bindings, std::optional<Directions<Action>> stick = {})
        : defaults_(bindings), stick_(stick) {
        for (auto& row : defaults_) {
            if constexpr (KeySlots == 1) row.alternate = SDL_SCANCODE_UNKNOWN;
            if constexpr (PadSlots == 1) row.alternate_button = SDL_GAMEPAD_BUTTON_INVALID;
        }
        reset();
    }
    void reset() {
        clear();
        for (std::size_t i = 0; i < N; ++i) {
            keys_[i] = {defaults_[i].key, defaults_[i].alternate};
            buttons_[i] = {defaults_[i].button, defaults_[i].alternate_button};
        }
    }
    void clear() {
        contacts_ = {};
        touch_stick_.reset();
        touch_directions_.reset();
        pads_ = {};
        first_.reset();
        second_.reset();
        held_.reset();
        consume();
    }
    void consume() {
        pressed_.clear();
        released_.reset();
    }
    struct Sample { Mask held, pressed; };
    Sample poll() {
        released_.reset();
        return {held_, pressed_.take()};
    }
    void cancel_pointers() {
        contacts_ = {};
        touch_stick_.reset();
        touch_directions_.reset();
        merge();
    }
    bool held(Action a) const { return held_.test(id(a)); }
    bool pressed(Action a) const { return pressed_.pending().test(id(a)); }
    bool released(Action a) const { return released_.test(id(a)); }
    ActionBinding binding(std::size_t i) const {
        auto binding = defaults_.at(i);
        binding.key = keys_[i][0];
        binding.alternate = keys_[i][1];
        binding.button = buttons_[i][0];
        binding.alternate_button = buttons_[i][1];
        return binding;
    }
    // Games that consume ordered commands can look up each physical event
    // directly, without merging it with other held inputs.
    std::optional<Action> lookup(SDL_Scancode key) const {
        const auto row = action_for(keys_, key, SDL_SCANCODE_UNKNOWN);
        return row ? std::optional(static_cast<Action>(*row)) : std::nullopt;
    }
    std::optional<Action> lookup(SDL_GamepadButton button) const {
        const auto row = action_for(buttons_, button, SDL_GAMEPAD_BUTTON_INVALID);
        return row ? std::optional(static_cast<Action>(*row)) : std::nullopt;
    }
    // Ordered games can use this in place of event() for pad input.
    // Pass releases and removal too so a trigger can produce its next edge.
    std::optional<Action> lookup(const SDL_Event& e, int device) {
        if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST || e.type == SDL_EVENT_WILL_ENTER_BACKGROUND ||
            e.type == SDL_EVENT_RENDER_DEVICE_RESET) {
            pads_ = {};
            merge();
        }
        if (device < 0 || std::size_t(device) >= pads_.size()) return {};
        auto& pad = pads_[device];
        if (e.type == SDL_EVENT_GAMEPAD_REMOVED) pad = {};
        if (const auto edge = pad_edge(pad, e); edge && edge->down) return lookup(edge->button);
        return {};
    }
    bool bind(std::size_t i, std::size_t slot, SDL_Scancode key) {
        if (slot >= KeySlots || key <= SDL_SCANCODE_UNKNOWN || key >= SDL_SCANCODE_COUNT ||
            !rebind(keys_, i, slot, key, SDL_SCANCODE_UNKNOWN))
            return false;
        clear();
        return true;
    }
    bool bind(std::size_t i, std::size_t slot, SDL_GamepadButton button) {
        if (slot >= PadSlots || button < 0 || button >= pad_button_count ||
            !rebind(buttons_, i, slot, button, SDL_GAMEPAD_BUTTON_INVALID, required_menu_button()))
            return false;
        clear();
        return true;
    }
    bool bind(std::size_t i, SDL_GamepadButton button) { return bind(i, 0, button); }
    bool unbind_key(std::size_t i, std::size_t slot) {
        if (slot >= KeySlots || !rebind(keys_, i, slot, SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_UNKNOWN))
            return false;
        clear();
        return true;
    }
    bool unbind_button(std::size_t i, std::size_t slot) {
        if (slot >= PadSlots || !rebind(buttons_, i, slot, SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_BUTTON_INVALID, required_menu_button()))
            return false;
        clear();
        return true;
    }
    void reset_keys() {
        for (std::size_t i = 0; i < N; ++i)
            keys_[i] = {defaults_[i].key, defaults_[i].alternate};
        clear();
    }
    void reset_buttons() {
        for (std::size_t i = 0; i < N; ++i)
            buttons_[i] = {defaults_[i].button, defaults_[i].alternate_button};
        clear();
    }
    // The host chooses which events reach this context. Ignore repeats after
    // a focus change and require a fresh press after a clear or rebind.
    void event(const SDL_Event& e, int device = -1) {
        if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST || e.type == SDL_EVENT_WILL_ENTER_BACKGROUND ||
            e.type == SDL_EVENT_RENDER_DEVICE_RESET) {
            pads_ = {};
        } else if (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) {
            if (e.key.repeat)
                return;
            if (auto i = action_for(keys_, e.key.scancode, SDL_SCANCODE_UNKNOWN))
                (keys_[*i][0] == e.key.scancode ? first_ : second_).set(*i, e.type == SDL_EVENT_KEY_DOWN);
        } else {
            if (device < 0 || std::size_t(device) >= pads_.size())
                return;
            auto& pad = pads_[device];
            if (const auto edge = pad_edge(pad, e)) {
                if (auto i = action_for(buttons_, edge->button, SDL_GAMEPAD_BUTTON_INVALID))
                    pad.buttons[buttons_[*i][0] == edge->button ? 0 : 1].set(*i, edge->down);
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
    touch::StickView stick_view() const { return touch_stick_.view(); }

    void pointer(const Pointer& p, const TouchLayout& layout, std::span<const Control> controls,
                 std::optional<StickArea> floating = {}) {
        // A layout may have more places than the game has controls: the engine adds Menu.
        if (layout.editing() || controls.size() > layout.size()) return;
        if (floating &&
            (floating->control >= controls.size() || floating->area.w <= 0 || floating->area.h <= 0 ||
             !std::isfinite(floating->radius) || floating->radius <= 0 ||
             !std::holds_alternative<Directions<Action>>(controls[floating->control])))
            throw std::invalid_argument("invalid touch stick");
        const touch::Stick::Contact finger{p.id, p.finger};
        if (touch_stick_.owns(finger)) {
            if (p.phase == Phase::move) touch_stick_.move(finger, float(p.x), float(p.y));
            else if (p.phase == Phase::up || p.phase == Phase::cancel) {
                touch_stick_.release(finger);
                touch_directions_.reset();
            }
            merge();
            return;
        }

        auto contact = std::ranges::find_if(
            contacts_, [&](const auto& c) { return c.control && c.id == p.id && c.finger == p.finger; });
        if (p.phase == Phase::down) {
            if (contact != contacts_.end()) return;
            auto hit = layout.screen_hit(p.x, p.y);
            const bool plant = floating && (!hit || *hit == floating->control);
            if (plant) {
                if (layout.hidden(floating->control) || !floating->area.contains(p.x, p.y)) return;
                hit = floating->control;
            }
            if (!hit || *hit >= controls.size()) return;
            if (auto directions = std::get_if<Directions<Action>>(&controls[*hit])) {
                if (touch_stick_.active()) return;
                const auto box = layout.screen(*hit);
                touch_stick_.set_home({box.x + box.w * .5f, box.y + box.h * .5f,
                                       plant ? floating->radius : std::max(box.w, box.h) * .5f});
                if (touch_stick_.begin(finger, float(p.x), float(p.y), !plant))
                    touch_directions_ = *directions;
                merge();
                return;
            }
            contact = std::ranges::find_if(contacts_, [](const auto& c) { return !c.control; });
            if (contact == contacts_.end()) return;
            *contact = {*hit, p.id, p.finger, {}};
        }
        if (contact == contacts_.end()) return;
        if (p.phase == Phase::up || p.phase == Phase::cancel) *contact = {};
        else {
            const auto i = *contact->control;
            contact->active.set(id(std::get<Action>(controls[i])), layout.screen(i).contains(p.x, p.y));
        }
        merge();
    }

    bool load_bindings(std::span<const ActionBinding> rows) {
        if (rows.size() != N) return false;
        Keys keys{};
        Buttons buttons{};
        std::bitset<SDL_SCANCODE_COUNT> seen;
        std::bitset<pad_button_count> used;
        for (std::size_t i = 0; i < N; ++i) {
            const auto& row = rows[i];
            if (row.id != defaults_[i].id) return false;
            const int a = row.key, b = KeySlots == 2 ? row.alternate : SDL_SCANCODE_UNKNOWN;
            const int c = row.button, d = PadSlots == 2 ? row.alternate_button : SDL_GAMEPAD_BUTTON_INVALID;
            if (a < 0 || a >= SDL_SCANCODE_COUNT || b < 0 || b >= SDL_SCANCODE_COUNT ||
                c < -1 || c >= pad_button_count || d < -1 || d >= pad_button_count) return false;
            for (int k : {a, b}) {
                if (!k)
                    continue;
                if (seen.test(k))
                    return false;
                seen.set(k);
            }
            for (int button : {c, d})
                if (button >= 0) {
                    if (used.test(button))
                        return false;
                    used.set(button);
                }
            keys[i] = {SDL_Scancode(a), SDL_Scancode(b)};
            buttons[i] = {SDL_GamepadButton(c), SDL_GamepadButton(d)};
        }
        if (const auto i = required_menu_button(); i &&
            buttons[*i][0] == SDL_GAMEPAD_BUTTON_INVALID && buttons[*i][1] == SDL_GAMEPAD_BUTTON_INVALID)
            return false;
        keys_ = keys;
        buttons_ = buttons;
        clear();
        return true;
    }
};
} // namespace def::sdl
