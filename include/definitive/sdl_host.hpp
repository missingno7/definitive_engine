#pragma once
#include "host.hpp"
#include "pause.hpp"
#include "sdl_picture.hpp"
#include <atomic>
#include <type_traits>

namespace def::sdl {
inline void separate_pointer_devices() {
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
}

// Declare before any SDL device owners so shutdown follows their teardown.
class Runtime {
public:
    explicit Runtime(SDL_InitFlags flags, const char* name = nullptr) {
        if (name) SDL_SetHint(SDL_HINT_APP_NAME, name);
        if (!SDL_Init(flags)) throw std::runtime_error(SDL_GetError());
    }
    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;
    ~Runtime() { SDL_Quit(); }
};

enum class AppEvent { other, quit, focus_lost, focus_gained, suspended, resumed, reset };
inline AppEvent app_event(Uint32 type) {
    switch (type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_TERMINATING:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
    case SDL_EVENT_RENDER_DEVICE_LOST:
        return AppEvent::quit;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        return AppEvent::focus_lost;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        return AppEvent::focus_gained;
    case SDL_EVENT_WILL_ENTER_BACKGROUND:
    case SDL_EVENT_DID_ENTER_BACKGROUND:
        return AppEvent::suspended;
    case SDL_EVENT_DID_ENTER_FOREGROUND:
        return AppEvent::resumed;
    case SDL_EVENT_RENDER_DEVICE_RESET:
    case SDL_EVENT_RENDER_TARGETS_RESET:
        return AppEvent::reset;
    default:
        return AppEvent::other;
    }
}
namespace detail {
inline bool android_fullscreen() {
    const auto* driver = SDL_GetCurrentVideoDriver();
    return driver && std::string_view(driver) == "android";
}

// Measure only the blocking present call. A slow simulation, compilation of a
// new texture or a single window resize must not change the pacing policy.
struct PresentWaits {
    unsigned consecutive{};
    bool stalled(Uint64 ns) {
        consecutive = ns >= 100'000'000 ? consecutive + 1 : 0;
        return consecutive == 3;
    }
};
} // namespace detail

class Display {
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window_{nullptr, SDL_DestroyWindow};
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer_{nullptr, SDL_DestroyRenderer};
    bool vsync_ = false;
    bool monitor_waits_ = false;
    detail::PresentWaits waits_;

public:
    Display(const char* title, int w, int h, int min_w, int min_h, bool vsync, SDL_WindowFlags flags = 0) {
        // SDL owns the Android system bar style and follows the window's fullscreen flag.
        if (detail::android_fullscreen())
            flags |= SDL_WINDOW_FULLSCREEN;
        window_.reset(
            SDL_CreateWindow(title, w, h, flags | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY));
        if (!window_)
            throw std::runtime_error(SDL_GetError());
        SDL_SetWindowMinimumSize(window(), min_w, min_h);
        SDL_SetWindowFullscreenMode(window(), nullptr);
        renderer_.reset(SDL_CreateRenderer(window(), nullptr));
        if (!renderer_)
            throw std::runtime_error(SDL_GetError());
        set_vsync(vsync);
    }
    SDL_Window* window() const { return window_.get(); }
    SDL_Renderer* renderer() const { return renderer_.get(); }
    bool fullscreen() const { return (SDL_GetWindowFlags(window()) & SDL_WINDOW_FULLSCREEN) != 0; }
    bool set_fullscreen(bool on) { return fullscreen(window(), on); }
    void window_size(int& width, int& height) const {
        width = height = 0;
        SDL_GetWindowSizeInPixels(window(), &width, &height);
    }
    void set_window_size(int width, int height) {
        if (width <= 0 || height <= 0) return;
        const float density = SDL_GetWindowPixelDensity(window());
        const float k = density > 0 ? density : 1.0f;
        SDL_RestoreWindow(window());
        if (!SDL_SetWindowSize(window(), static_cast<int>(static_cast<float>(width) / k),
                               static_cast<int>(static_cast<float>(height) / k)))
            SDL_ClearError();
    }
    bool vsync() const { return vsync_; }
    void reset_present_waits() { waits_ = {}; }
    void set_vsync(bool on) {
        reset_present_waits();
        const char* driver = SDL_GetCurrentVideoDriver();
        if (driver && (SDL_strcmp(driver, "dummy") == 0 || SDL_strcmp(driver, "offscreen") == 0))
            on = false;
        vsync_ = SDL_SetRenderVSync(renderer(), on ? 1 : 0) && on;
        if (!vsync_)
            SDL_ClearError();
        const char* backend = SDL_GetRendererName(renderer());
        monitor_waits_ = vsync_ && backend && SDL_strcmp(backend, "direct3d11") == 0;
    }
    bool present() {
        if (!monitor_waits_)
            return SDL_RenderPresent(renderer());
        const auto start = SDL_GetTicksNS();
        if (!SDL_RenderPresent(renderer()))
            return false;
        if (waits_.stalled(SDL_GetTicksNS() - start)) {
            // Some Windows sessions block for ~250 ms per swap even on an
            // empty frame. Use host pacing until the next explicit request.
            monitor_waits_ = false;
            if (SDL_SetRenderVSync(renderer(), 0)) {
                vsync_ = false;
                SDL_Log("Repeated Direct3D 11 present stalls, using host pacing");
            } else {
                SDL_Log("Cannot disable stalled vsync: %s", SDL_GetError());
            }
        }
        return true;
    }
    static bool fullscreen(SDL_Window* window, bool on) {
        if (detail::android_fullscreen())
            on = true;
        if (on)
            detail::configure_display(window);
        return SDL_SetWindowFullscreen(window, on);
    }
};

// One watch per host event loop. A mobile app can freeze before the next
// poll, so gate the device immediately and deliver game events through poll.
class Lifecycle {
    std::atomic<bool> asleep_{};
    std::atomic<bool> resumed_{};
    void* device_{};
    void (*suspend_)(void*, bool){};
    void (*service_)(void*, const SDL_Event&){};
    static bool SDLCALL watch(void* context, SDL_Event* e) {
        auto& self = *static_cast<Lifecycle*>(context);
        const auto kind = app_event(e->type);
        bool forward = false;
        if (kind == AppEvent::suspended && !self.asleep_.exchange(true)) {
            self.suspend_(self.device_, true);
            forward = true;
        } else if (kind == AppEvent::resumed && self.asleep_) {
            self.suspend_(self.device_, false);
            self.resumed_ = true;
            self.asleep_ = false;
            forward = true;
        }
        // SDL_SendAppEvent calls the watch with a zero timestamp and skips the
        // queue. SDL_PushEvent timestamps before calling the watch and queues
        // the event itself. Peep adds the missing copy without calling watches.
        if (e->common.timestamp == 0 && (forward || e->type == SDL_EVENT_TERMINATING)) {
            SDL_Event copy{};
            copy.type = e->type;
            copy.common.timestamp = SDL_GetTicksNS();
            SDL_PeepEvents(&copy, 1, SDL_ADDEVENT, 0, 0);
        }
        return true;
    }

public:
    template <class Device>
    explicit Lifecycle(Device& device)
        : device_(&device), suspend_([](void* d, bool on) { static_cast<Device*>(d)->suspend(on); }) {
        if constexpr (requires(const SDL_Event& e) { device.device_event(e); })
            service_ = [](void* d, const SDL_Event& e) { static_cast<Device*>(d)->device_event(e); };
        if (!SDL_AddEventWatch(watch, this))
            throw std::runtime_error(SDL_GetError());
    }
    Lifecycle(const Lifecycle&) = delete;
    ~Lifecycle() { SDL_RemoveEventWatch(watch, this); }
    // A caller can pass zero for a window event that should release input
    // without pausing its clock. This runs on the ordered event path.
    static PauseTransition transition(AppEvent event, PauseReasons& reasons,
                                      PauseReasons focus, PauseReasons background) {
        switch (event) {
        case AppEvent::focus_lost:
        case AppEvent::suspended: {
            auto result = update_pause(reasons, reasons | (event == AppEvent::focus_lost ? focus : background));
            result.release_input = true;
            result.redraw = true;
            return result;
        }
        case AppEvent::focus_gained:
        case AppEvent::resumed: {
            auto result = update_pause(reasons, reasons & ~(event == AppEvent::focus_gained ? focus : background));
            result.redraw = true;
            return result;
        }
        case AppEvent::reset:
            return {.redraw = true};
        default:
            return {};
        }
    }

    bool suspended() const { return asleep_.load(); }
    bool take_resume() { return resumed_.exchange(false); }
    // Custom loops use this on the event-polling thread.
    void device_event(const SDL_Event& event) {
        if (service_) service_(device_, event);
    }
};

template <class Dispatch> void poll(Diagnostics& stats, Dispatch dispatch) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (stats.enabled)
            ++stats.events;
        dispatch(e);
    }
}

template <class Event, class Frame, class Done>
void run(Display& display, Lifecycle& life, Diagnostics& stats, Event event, Frame frame, Done done, int cap = 0) {
    bool resumed = false;
    run_host(
        stats, SDL_GetTicksNS, SDL_DelayNS,
        [&] {
            poll(stats, [&](const SDL_Event& e) {
                life.device_event(e);
                if (e.type == SDL_EVENT_RENDER_DEVICE_LOST)
                    SDL_LogError(SDL_LOG_CATEGORY_RENDER, "The renderer device was lost.");
                if (e.type == SDL_EVENT_DID_ENTER_FOREGROUND) {
                    resumed = true;
                    display.reset_present_waits();
                }
                event(e);
            });
            return !done();
        },
        [&] { return life.suspended(); },
        [&](std::uint64_t elapsed_ns) {
            if constexpr (std::is_invocable_v<Frame&, std::uint64_t>)
                frame(elapsed_ns);
            else
                frame();
        },
        done,
        [&] { return Pace{display.vsync(), cap}; }, &resumed);
    if (!stats.save())
        SDL_Log("Could not write DEF_REPORT");
}
} // namespace def::sdl
