#pragma once
// Optional SDL3 host adapter. No SDL dependency for the engine library.
#include <SDL3/SDL.h>
#include <cmath>
#include <optional>
#include <stdexcept>

namespace def::sdl {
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
        if (event.tfinger.touchID == SDL_MOUSE_TOUCHID)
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
