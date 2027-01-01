#pragma once

#include "pad.hpp"
#include <memory>
#include <SDL3/SDL.h>
#include <array>
#include <cstddef>
#include <optional>
#include <type_traits>
#include <vector>

namespace def::sdl {

struct AxisThreshold {
    int press, release;
    template<class Emit> void apply(int value, int control, Emit emit) const {
        if (value >= press) emit(control, true);
        else if (value < release) emit(control, false);
    }
};

// Engine button codes for the two analog inputs. They follow the SDL button
// range and are stored in the same binding slots as physical buttons.
inline constexpr auto left_trigger_button = SDL_GamepadButton(SDL_GAMEPAD_BUTTON_COUNT);
inline constexpr auto right_trigger_button = SDL_GamepadButton(SDL_GAMEPAD_BUTTON_COUNT + 1);
inline constexpr int pad_button_count = SDL_GAMEPAD_BUTTON_COUNT + 2;

namespace detail {
inline constexpr AxisThreshold trigger_threshold{16384, 11000};

inline SDL_GamepadButton trigger_button(Uint8 axis) {
    if (axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) return left_trigger_button;
    if (axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) return right_trigger_button;
    return SDL_GAMEPAD_BUTTON_INVALID;
}

class TriggerButtons {
    std::array<bool, 2> held_{};
public:
    // Returns a button edge, leaving the held state alone in the hysteresis band.
    std::optional<bool> edge(SDL_GamepadButton button, Sint16 value) {
        auto& held = held_[button == right_trigger_button];
        std::optional<bool> edge;
        trigger_threshold.apply(value, 0, [&](int, bool down) {
            if (held != down) { held = down; edge = down; }
        });
        return edge;
    }
};

// Emits assignments, not edges. The pad's held table deduplicates them
// together with button events and releases them on focus loss or removal.
struct DigitalAxes {
    int left, right, up, down, left_trigger, right_trigger;
    AxisThreshold stick, trigger;

    template<class Emit> void apply(SDL_GamepadAxis axis, Sint16 raw, Emit emit) const {
        const int value = raw;
        switch (axis) {
        case SDL_GAMEPAD_AXIS_LEFTX:
            stick.apply(-value, left, emit);
            stick.apply(value, right, emit);
            break;
        case SDL_GAMEPAD_AXIS_LEFTY:
            stick.apply(-value, up, emit);
            stick.apply(value, down, emit);
            break;
        case SDL_GAMEPAD_AXIS_LEFT_TRIGGER: trigger.apply(value, left_trigger, emit); break;
        case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: trigger.apply(value, right_trigger, emit); break;
        default: break;
        }
    }
};

} // namespace detail

inline bool pad_button(SDL_GamepadButton button, PadControl& control) {
    if (button == left_trigger_button || button == right_trigger_button) {
        control = button == left_trigger_button ? PadControl::left_trigger : PadControl::right_trigger;
        return true;
    }
    switch (button) {
    case SDL_GAMEPAD_BUTTON_DPAD_UP: control = PadControl::dpad_up; return true;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: control = PadControl::dpad_down; return true;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: control = PadControl::dpad_left; return true;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: control = PadControl::dpad_right; return true;
    case SDL_GAMEPAD_BUTTON_SOUTH: control = PadControl::south; return true;
    case SDL_GAMEPAD_BUTTON_EAST: control = PadControl::east; return true;
    case SDL_GAMEPAD_BUTTON_WEST: control = PadControl::west; return true;
    case SDL_GAMEPAD_BUTTON_NORTH: control = PadControl::north; return true;
    case SDL_GAMEPAD_BUTTON_BACK: control = PadControl::back; return true;
    case SDL_GAMEPAD_BUTTON_GUIDE: control = PadControl::guide; return true;
    case SDL_GAMEPAD_BUTTON_START: control = PadControl::start; return true;
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: control = PadControl::left_stick; return true;
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: control = PadControl::right_stick; return true;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: control = PadControl::left_shoulder; return true;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: control = PadControl::right_shoulder; return true;
    default: return false;
    }
}

namespace detail {
// Keep one per connected device. The client decides how to map each edge to
// actions and whether focus loss needs synthetic releases or a silent reset.
class DigitalPad {
    std::array<bool, static_cast<std::size_t>(PadControl::count)> held_{};

    template<class Emit> void set(PadControl control, bool down, Emit emit) {
        auto& held = held_[static_cast<std::size_t>(control)];
        if (held == down) return;
        held = down;
        emit(control, down);
    }

public:
    template<class Emit> void button(SDL_GamepadButton button, bool down, Emit emit) {
        PadControl control{};
        if (pad_button(button, control)) set(control, down, emit);
    }

    template<class Emit> void axis(SDL_GamepadAxis axis, Sint16 raw, Emit emit) {
        constexpr DigitalAxes axes{
            static_cast<int>(PadControl::stick_left), static_cast<int>(PadControl::stick_right),
            static_cast<int>(PadControl::stick_up), static_cast<int>(PadControl::stick_down),
            static_cast<int>(PadControl::left_trigger), static_cast<int>(PadControl::right_trigger),
            {16384, 11469}, trigger_threshold};
        axes.apply(axis, raw, [&](int index, bool down) {
            set(static_cast<PadControl>(index), down, emit);
        });
    }

    template<class Emit> void release(Emit emit) {
        for (std::size_t i = 0; i < held_.size(); ++i)
            set(static_cast<PadControl>(i), false, emit);
    }
};

struct GamepadDeleter {
    void operator()(SDL_Gamepad* pad) const noexcept { SDL_CloseGamepad(pad); }
};
using GamepadHandle = std::unique_ptr<SDL_Gamepad, GamepadDeleter>;

inline GamepadHandle open_gamepad(SDL_JoystickID id) {
    return GamepadHandle{SDL_OpenGamepad(id)};
}

} // namespace detail

template<class Open> void enumerate_gamepads(Open open) {
    int count = 0;
    std::unique_ptr<SDL_JoystickID, decltype(&SDL_free)> ids(SDL_GetGamepads(&count), SDL_free);
    if (!ids) {
        SDL_ClearError();
        return;
    }
    for (int i = 0; i < count; ++i) open(ids.get()[i]);
}

// Call after SDL_Init. SDL_Quit releases the subsystem with the rest of the host.
inline bool init_gamepads() {
    if (SDL_InitSubSystem(SDL_INIT_GAMEPAD))
        return true;
    SDL_Log("Gamepads unavailable: %s", SDL_GetError());
    SDL_ClearError();
    return false;
}

// Numbered slots have a fixed limit. Zero keeps every connected device,
// with the caller free to expose SDL's IDs instead of the storage slots.
template <std::size_t Capacity = 4> class Gamepads {
public:
    int slot(SDL_JoystickID id) const noexcept {
        for (std::size_t i = 0; i < pads_.size(); ++i)
            if (pads_[i].handle && SDL_GetGamepadID(pads_[i].handle.get()) == id)
                return static_cast<int>(i);
        return -1;
    }

    // Returns the existing slot for duplicate add events, a new slot on
    // success, or -1 when SDL cannot open the device or capacity is exhausted.
    int connect(SDL_JoystickID id) noexcept(Capacity != 0) {
        if (int existing = slot(id); existing >= 0)
            return existing;
        for (std::size_t i = 0; i < pads_.size(); ++i) {
            if (pads_[i].handle)
                continue;
            pads_[i].handle = detail::open_gamepad(id);
            return pads_[i].handle ? static_cast<int>(i) : -1;
        }
        if constexpr (Capacity == 0) {
            if (auto handle = detail::open_gamepad(id)) {
                pads_.push_back({std::move(handle), {}});
                return static_cast<int>(pads_.size() - 1);
            }
        }
        return -1;
    }

    // Returns the slot that was closed, or -1 for an unknown device.
    int disconnect(SDL_JoystickID id) noexcept {
        return disconnect(id, [](int, PadControl, bool) {});
    }

    template<class Emit> int disconnect(SDL_JoystickID id, Emit emit) {
        const int i = slot(id);
        if (i < 0)
            return -1;
        auto& pad = pads_[static_cast<std::size_t>(i)];
        pad.controls.release([&](PadControl control, bool down) { emit(i, control, down); });
        pad = {};
        return i;
    }

    template<class Emit> void digital_event(const SDL_Event& event, Emit emit) {
        const int i = route(event);
        if (i < 0) return;
        auto notify = [&](PadControl control, bool down) { emit(i, control, down); };
        auto& pad = controls(static_cast<std::size_t>(i));
        if (event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION)
            pad.axis(static_cast<SDL_GamepadAxis>(event.gaxis.axis), event.gaxis.value, notify);
        else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || event.type == SDL_EVENT_GAMEPAD_BUTTON_UP)
            pad.button(static_cast<SDL_GamepadButton>(event.gbutton.button), event.gbutton.down, notify);
    }

    // Route once before dispatch to gameplay or menus. Removal returns the
    // former slot so the caller can release only that controller's actions.
    int route(const SDL_Event& event) noexcept(Capacity != 0) {
        switch (event.type) {
        case SDL_EVENT_GAMEPAD_ADDED:
            return connect(event.gdevice.which);
        case SDL_EVENT_GAMEPAD_REMOVED:
            return disconnect(event.gdevice.which);
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
            return slot(event.gaxis.which);
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
            return slot(event.gbutton.which);
        default:
            return -1;
        }
    }

    SDL_Gamepad* get(std::size_t i) const noexcept { return i < pads_.size() ? pads_[i].handle.get() : nullptr; }
    const char* name(std::size_t i) const noexcept {
        if (auto* pad = get(i))
            if (const char* name = SDL_GetGamepadName(pad)) return name;
        return "?";
    }
    auto& controls(std::size_t i) { return pads_[i].controls; }
    void clear_controls() { for (auto& pad : pads_) pad.controls = {}; }
    static constexpr std::size_t capacity() noexcept { return Capacity; }

    void clear() noexcept {
        for (auto& pad : pads_) pad = {};
    }

private:
    struct Pad { detail::GamepadHandle handle; detail::DigitalPad controls; };
    std::conditional_t<Capacity == 0, std::vector<Pad>, std::array<Pad, Capacity>> pads_{};
};

} // namespace def::sdl
