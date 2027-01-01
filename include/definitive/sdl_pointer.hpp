#pragma once
// Optional SDL3 host adapter. No SDL dependency for the engine library.
#include "touch.hpp"
#include <SDL3/SDL.h>
#include <cmath>
#include <optional>
#include <stdexcept>

namespace def::sdl {
// Device discovery is a hint for the initial UI. Some backends register a
// screen only on first contact. A trackpad reports finger positions in its
// own coordinate system, which cannot be used for on-screen hit testing.
inline bool has_touchscreen() {
    if (!SDL_WasInit(SDL_INIT_VIDEO)) return false;
    int count = 0;
    auto* ids = SDL_GetTouchDevices(&count);
    bool found = false;
    for (int i = 0; ids && i < count && !found; ++i)
        found = ids[i] != SDL_MOUSE_TOUCHID && ids[i] != SDL_PEN_TOUCHID &&
                SDL_GetTouchDeviceType(ids[i]) == SDL_TOUCH_DEVICE_DIRECT;
    SDL_free(ids);
    return found;
}

namespace detail {
inline bool screen_contact(SDL_TouchID id) {
    if (id == SDL_MOUSE_TOUCHID || id == SDL_PEN_TOUCHID)
        return false;
    if (!SDL_WasInit(SDL_INIT_VIDEO)) return true;
    const auto type = SDL_GetTouchDeviceType(id);
    // Keep unclassified events, including cancellation after device removal.
    return type == SDL_TOUCH_DEVICE_DIRECT || type == SDL_TOUCH_DEVICE_INVALID;
}

} // namespace detail

using Phase = PointerPhase;
using def::PointerSample;
struct Pointer {
    Phase phase;
    Uint64 id;
    int x, y;
    bool finger;
};

// Mouse buttons retain their number. Synthetic mouse events are ignored.
// Finger coordinates are already normalized in the unconverted SDL event.
inline std::optional<PointerSample> pointer_sample(const SDL_Event& e) {
    switch (e.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.which == SDL_TOUCH_MOUSEID) return {};
        return PointerSample{e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? Phase::down : Phase::up,
                             e.button.button, e.button.x, e.button.y, false};
    case SDL_EVENT_MOUSE_MOTION:
        if (e.motion.which == SDL_TOUCH_MOUSEID) return {};
        return PointerSample{Phase::move, 0, e.motion.x, e.motion.y, false};
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_CANCELED: {
        if (!detail::screen_contact(e.tfinger.touchID)) return {};
        auto phase = e.type == SDL_EVENT_FINGER_DOWN ? Phase::down
                   : e.type == SDL_EVENT_FINGER_UP ? Phase::up
                   : e.type == SDL_EVENT_FINGER_MOTION ? Phase::move : Phase::cancel;
        return PointerSample{phase, e.tfinger.fingerID, e.tfinger.x, e.tfinger.y, true};
    }
    default: return {};
    }
}

inline std::optional<PointerSample> normalized_pointer(SDL_Window* window, const SDL_Event& event) {
    auto p = pointer_sample(event);
    if (p && !p->finger) {
        int w{}, h{};
        if (!SDL_GetWindowSize(window, &w, &h) || w <= 0 || h <= 0) return {};
        p->x /= static_cast<float>(w);
        p->y /= static_cast<float>(h);
    }
    return p;
}

inline std::optional<Pointer> pointer(SDL_Renderer* renderer, SDL_Event event) {
    auto p = pointer_sample(event);
    if (!p || (!p->finger && p->phase != Phase::move && p->id != SDL_BUTTON_LEFT)) return {};
    if (!SDL_ConvertEventToRenderCoordinates(renderer, &event))
        throw std::runtime_error(SDL_GetError());
    const bool move = p->phase == Phase::move;
    const auto x = p->finger ? event.tfinger.x : move ? event.motion.x : event.button.x;
    const auto y = p->finger ? event.tfinger.y : move ? event.motion.y : event.button.y;
    return Pointer{p->phase, p->finger ? p->id : 0, int(std::floor(x)), int(std::floor(y)), p->finger};
}
} // namespace def::sdl
