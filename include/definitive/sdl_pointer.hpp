#pragma once
// Optional SDL3 host adapter. No SDL dependency for the engine library.
#include <SDL3/SDL.h>
#include <cmath>
#include <optional>
#include <stdexcept>

namespace def::sdl {
// Device discovery is a hint for the initial UI. Some backends register a
// screen only on first contact. A trackpad reports finger positions in its
// own coordinate system, which cannot be used for on-screen hit testing.
inline bool has_touchscreen() {
    int count = 0;
    auto* ids = SDL_GetTouchDevices(&count);
    bool found = false;
    for (int i = 0; ids && i < count && !found; ++i)
        found = ids[i] != SDL_MOUSE_TOUCHID && ids[i] != SDL_PEN_TOUCHID &&
                SDL_GetTouchDeviceType(ids[i]) == SDL_TOUCH_DEVICE_DIRECT;
    SDL_free(ids);
    return found;
}

inline bool screen_contact(SDL_TouchID id) {
    if (id == SDL_MOUSE_TOUCHID || id == SDL_PEN_TOUCHID)
        return false;
    const auto type = SDL_GetTouchDeviceType(id);
    // Keep unclassified events, including cancellation after device removal.
    return type == SDL_TOUCH_DEVICE_DIRECT || type == SDL_TOUCH_DEVICE_INVALID;
}

enum class Phase { down, move, up, cancel };
struct Pointer {
    Phase phase;
    Uint64 id;
    int x, y;
    bool finger;
};

inline std::optional<Pointer> pointer(SDL_Renderer* renderer, SDL_Event event) {
    auto convert = [&] {
        if (!SDL_ConvertEventToRenderCoordinates(renderer, &event))
            throw std::runtime_error(SDL_GetError());
    };
    auto pixel = [](float x) { return int(std::floor(x)); };
    switch (event.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event.button.which == SDL_TOUCH_MOUSEID || event.button.button != SDL_BUTTON_LEFT)
            return {};
        convert();
        return Pointer{event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? Phase::down : Phase::up, 0,
                       pixel(event.button.x), pixel(event.button.y), false};
    case SDL_EVENT_MOUSE_MOTION:
        if (event.motion.which == SDL_TOUCH_MOUSEID)
            return {};
        convert();
        return Pointer{Phase::move, 0, pixel(event.motion.x), pixel(event.motion.y), false};
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_CANCELED: {
        if (!screen_contact(event.tfinger.touchID))
            return {};
        convert();
        auto phase = event.type == SDL_EVENT_FINGER_DOWN     ? Phase::down
                     : event.type == SDL_EVENT_FINGER_UP     ? Phase::up
                     : event.type == SDL_EVENT_FINGER_MOTION ? Phase::move
                                                             : Phase::cancel;
        return Pointer{phase, event.tfinger.fingerID, pixel(event.tfinger.x), pixel(event.tfinger.y), true};
    }
    default:
        return {};
    }
}
} // namespace def::sdl
