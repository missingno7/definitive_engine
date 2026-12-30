#pragma once

// Optional SDL3 device lifetime helper. Each application keeps its own action
// mapping and held-button state while sharing connection and handle ownership.
#include <SDL3/SDL.h>
#include <array>
#include <cstddef>

namespace def::sdl {

struct AxisThreshold {
    int press, release;
    template<class Emit> void apply(int value, int control, Emit emit) const {
        if (value >= press) emit(control, true);
        else if (value < release) emit(control, false);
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

// Call after SDL_Init. SDL_Quit releases the subsystem with the rest of the host.
inline bool init_gamepads() {
    if (SDL_InitSubSystem(SDL_INIT_GAMEPAD))
        return true;
    SDL_Log("Gamepads unavailable: %s", SDL_GetError());
    SDL_ClearError();
    return false;
}

template <std::size_t Capacity = 4> class Gamepads {
public:
    Gamepads() = default;
    ~Gamepads() { clear(); }
    Gamepads(const Gamepads&) = delete;
    Gamepads& operator=(const Gamepads&) = delete;
    Gamepads(Gamepads&& other) noexcept : pads_(other.pads_) { other.pads_.fill(nullptr); }
    Gamepads& operator=(Gamepads&& other) noexcept {
        if (this != &other) {
            clear();
            pads_ = other.pads_;
            other.pads_.fill(nullptr);
        }
        return *this;
    }

    int slot(SDL_JoystickID id) const noexcept {
        for (std::size_t i = 0; i < Capacity; ++i)
            if (pads_[i] != nullptr && SDL_GetGamepadID(pads_[i]) == id)
                return static_cast<int>(i);
        return -1;
    }

    // Returns the existing slot for duplicate add events, a new slot on
    // success, or -1 when SDL cannot open the device or capacity is exhausted.
    int connect(SDL_JoystickID id) noexcept {
        if (int existing = slot(id); existing >= 0)
            return existing;
        for (std::size_t i = 0; i < Capacity; ++i) {
            if (pads_[i] != nullptr)
                continue;
            pads_[i] = SDL_OpenGamepad(id);
            return pads_[i] == nullptr ? -1 : static_cast<int>(i);
        }
        return -1;
    }

    // Returns the slot that was closed, or -1 for an unknown device.
    int disconnect(SDL_JoystickID id) noexcept {
        const int i = slot(id);
        if (i < 0)
            return -1;
        SDL_CloseGamepad(pads_[static_cast<std::size_t>(i)]);
        pads_[static_cast<std::size_t>(i)] = nullptr;
        return i;
    }

    // Route once before dispatch to gameplay or menus. Removal returns the
    // former slot so the caller can release only that controller's actions.
    int route(const SDL_Event& event) noexcept {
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

    SDL_Gamepad* get(std::size_t i) const noexcept { return i < Capacity ? pads_[i] : nullptr; }
    static constexpr std::size_t capacity() noexcept { return Capacity; }

    void clear() noexcept {
        for (auto& pad : pads_) {
            if (pad != nullptr)
                SDL_CloseGamepad(pad);
            pad = nullptr;
        }
    }

private:
    std::array<SDL_Gamepad*, Capacity> pads_{};
};

} // namespace def::sdl
