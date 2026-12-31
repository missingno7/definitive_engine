#pragma once
#include "bindings.hpp"
#include "overlay.hpp"
#include "sdl_gamepads.hpp"
#include "sdl_pointer.hpp"
#include <algorithm>
#include <bitset>
#include <cmath>
#include <sstream>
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
};

template <class Action> struct Directions {
    Action left, right, up, down;
};

// Output-pixel activation area and travel for a virtual left stick. Its
// center is planted at the first contact and remains there until release.
struct FloatingStick {
    std::size_t control{};
    Box area{};
    int radius = 72;
    float dead_zone = 0.28f;
    float threshold = 0.34f;
};

struct FloatingStickState {
    bool active{};
    int x{}, y{}, knob_x{}, knob_y{}, radius{};
    bool show_home{};
};

template <class Action, std::size_t N> class Actions {
    using Mask = std::bitset<N>;
    using Keys = std::array<std::array<SDL_Scancode, 2>, N>;
    using Buttons = std::array<std::array<SDL_GamepadButton, 2>, N>;
    std::array<ActionBinding, N> defaults_;
    Keys keys_{};
    Buttons buttons_{};
    std::optional<Directions<Action>> stick_;
    struct Pad {
        std::array<Mask, 2> buttons;
        Mask x, y;
    };
    struct Contact {
        std::optional<std::size_t> control;
        Uint64 id{};
        bool finger{};
        Mask active;
        bool floating{};
        int x{}, y{}, knob_x{}, knob_y{}, radius{};
        bool used{};
    };
    std::array<Pad, Gamepads<>::capacity()> pads_{};
    int floating_uses_{};
    std::array<Contact, 16> contacts_{};
    Mask first_, second_, held_, pressed_, released_;

    void merge() {
        Mask next = first_ | second_;
        for (const auto& pad : pads_)
            next |= pad.buttons[0] | pad.buttons[1] | pad.x | pad.y;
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
            buttons_[i] = {defaults_[i].button, defaults_[i].alternate_button};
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
        return {defaults_.at(i).label, keys_[i][0], keys_[i][1], buttons_[i][0], buttons_[i][1]};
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
    bool bind(std::size_t i, std::size_t slot, SDL_Scancode key) {
        if (key <= SDL_SCANCODE_UNKNOWN || key >= SDL_SCANCODE_COUNT ||
            !rebind(keys_, i, slot, key, SDL_SCANCODE_UNKNOWN))
            return false;
        clear();
        return true;
    }
    bool bind(std::size_t i, std::size_t slot, SDL_GamepadButton button) {
        if (button < 0 || button >= SDL_GAMEPAD_BUTTON_COUNT ||
            !rebind(buttons_, i, slot, button, SDL_GAMEPAD_BUTTON_INVALID))
            return false;
        clear();
        return true;
    }
    bool bind(std::size_t i, SDL_GamepadButton button) { return bind(i, 0, button); }
    bool unbind_key(std::size_t i, std::size_t slot) {
        if (!rebind(keys_, i, slot, SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_UNKNOWN))
            return false;
        clear();
        return true;
    }
    bool unbind_button(std::size_t i, std::size_t slot) {
        if (!rebind(buttons_, i, slot, SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_BUTTON_INVALID))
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
                    pad.buttons[buttons_[*i][0] == SDL_GamepadButton(e.gbutton.button) ? 0 : 1].set(
                        *i, e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN);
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
    FloatingStickState floating_stick() const {
        for (const auto& contact : contacts_)
            if (contact.control && contact.floating)
                return {true, contact.x, contact.y, contact.knob_x, contact.knob_y, contact.radius};
        return {.show_home = floating_uses_ < 3};
    }

    void pointer(const Pointer& p, const TouchLayout& layout, std::span<const Control> controls,
                 std::optional<FloatingStick> floating = {}) {
        if (layout.editing() || controls.size() != layout.boxes().size())
            return;
        if (floating &&
            (floating->control >= controls.size() || floating->area.w <= 0 || floating->area.h <= 0 ||
             floating->radius <= 0 || !std::isfinite(floating->dead_zone) ||
             !std::isfinite(floating->threshold) || floating->dead_zone < 0 ||
             floating->dead_zone >= floating->threshold || floating->threshold > 1 ||
             !std::holds_alternative<Directions<Action>>(controls[floating->control])))
            throw std::invalid_argument("invalid floating touch stick");
        auto found = std::ranges::find_if(
            contacts_, [&](const auto& c) { return c.control && c.id == p.id && c.finger == p.finger; });
        if (p.phase == Phase::down) {
            auto hit = layout.screen_hit(p.x, p.y);
            if (found != contacts_.end())
                return;
            bool use_floating = false;
            if (floating && (!hit || *hit == floating->control)) {
                // The editable pad sets the stick radius. Its old hit box
                // must not remain a second invisible source of directions.
                if (layout.hidden(floating->control) || !floating->area.contains(p.x, p.y) ||
                    floating_stick().active)
                    return;
                hit = floating->control;
                use_floating = true;
            }
            if (!hit)
                return;
            found = std::ranges::find_if(contacts_, [](const auto& c) { return !c.control; });
            if (found == contacts_.end())
                return;
            *found = {*hit,
                      p.id,
                      p.finger,
                      {},
                      use_floating,
                      use_floating ? p.x : 0,
                      use_floating ? p.y : 0,
                      use_floating ? p.x : 0,
                      use_floating ? p.y : 0,
                      use_floating ? std::max(1, floating->radius) : 0};
        }
        if (found == contacts_.end())
            return;
        if (p.phase == Phase::up || p.phase == Phase::cancel)
            *found = {};
        else {
            const auto i = *found->control;
            auto box = layout.screen(i);
            if (auto move = std::get_if<Directions<Action>>(&controls[i])) {
                int dx = p.x - box.x - box.w / 2;
                int dy = p.y - box.y - box.h / 2;
                int radius = std::max(box.w, box.h) / 2;
                float dead = 0.28f, threshold = 0.34f;
                if (found->floating) {
                    dx = p.x - found->x;
                    dy = p.y - found->y;
                    radius = found->radius;
                    const double distance = std::hypot(double(dx), double(dy));
                    if (distance > radius) {
                        const double ratio = radius / distance;
                        dx = int(std::lround(dx * ratio));
                        dy = int(std::lround(dy * ratio));
                    }
                    found->knob_x = found->x + dx;
                    found->knob_y = found->y + dy;
                    if (floating && floating->control == i) {
                        dead = std::clamp(floating->dead_zone, 0.0f, 0.95f);
                        threshold = std::clamp(floating->threshold, dead, 1.0f);
                    }
                }
                const double distance = std::hypot(double(dx), double(dy));
                const int cutoff = int(std::ceil(radius * threshold));
                found->active.reset();
                if (distance >= radius * dead) {
                    found->active |= axis(dx, cutoff, move->left, move->right);
                    found->active |= axis(dy, cutoff, move->up, move->down);
                }
                if (found->floating && !found->used && found->active.any()) {
                    found->used = true;
                    if (floating_uses_ < 3) ++floating_uses_;
                }
            } else {
                found->active.set(id(std::get<Action>(controls[i])), box.contains(p.x, p.y));
            }
        }
        merge();
    }
    std::string save() const {
        std::ostringstream out;
        out << "bindings-v2";
        for (std::size_t i = 0; i < N; ++i)
            out << ' ' << keys_[i][0] << ' ' << keys_[i][1] << ' ' << buttons_[i][0] << ' ' << buttons_[i][1];
        return out.str();
    }
    // Stored rows belong to one game/schema. Reject the entire edit on
    // corruption or a shortcut reserved by the game shell.
    template <class Allow> bool restore(std::string_view text, Allow allow) {
        std::istringstream in{std::string(text)};
        std::string tag;
        if (!(in >> tag) || (tag != "bindings-v1" && tag != "bindings-v2"))
            return false;
        const bool legacy = tag == "bindings-v1";
        Keys keys{};
        Buttons buttons{};
        std::bitset<SDL_SCANCODE_COUNT> seen;
        std::bitset<SDL_GAMEPAD_BUTTON_COUNT> used;
        for (std::size_t i = 0; i < N; ++i) {
            int a, b, c, d = -1;
            if (!(in >> a >> b >> c) || (!legacy && !(in >> d)) || a < 0 || b < 0 ||
                a >= SDL_SCANCODE_COUNT || b >= SDL_SCANCODE_COUNT || c < -1 ||
                c >= SDL_GAMEPAD_BUTTON_COUNT || d < -1 || d >= SDL_GAMEPAD_BUTTON_COUNT)
                return false;
            for (int k : {a, b}) {
                if (!k)
                    continue;
                if (seen.test(k) || !allow(SDL_Scancode(k)))
                    return false;
                seen.set(k);
            }
            for (int button : {c, d})
                if (button >= 0) {
                    if (used.test(button) || !allow(SDL_GamepadButton(button)))
                        return false;
                    used.set(button);
                }
            keys[i] = {SDL_Scancode(a), SDL_Scancode(b)};
            buttons[i] = {SDL_GamepadButton(c), SDL_GamepadButton(d)};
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
