#include <definitive/sdl_host.hpp>
#include <definitive/sdl_paths.hpp>

struct Device {
    bool asleep{};
    void suspend(bool value) { asleep = value; }
};

int main() {
    using namespace def::sdl;
    const auto base = base_path();
    if (!base.has_filename() || !std::filesystem::is_directory(base) || !external_storage_path().empty())
        return 10;
    SDL_SetError("test unavailable path");
    if (!directory(nullptr).empty() || *SDL_GetError() != '\0') return 11;

    detail::PresentWaits waits;
    if (waits.stalled(254'000'000) || waits.stalled(16'000'000) || waits.stalled(254'000'000) ||
        waits.stalled(254'000'000) || !waits.stalled(254'000'000))
        return 8;
    if (app_event(SDL_EVENT_WINDOW_CLOSE_REQUESTED) != AppEvent::quit ||
        app_event(SDL_EVENT_WINDOW_FOCUS_LOST) != AppEvent::focus_lost ||
        app_event(SDL_EVENT_RENDER_TARGETS_RESET) != AppEvent::reset)
        return 6;
    if (!SDL_Init(SDL_INIT_VIDEO))
        return 1;
    {
        def::sdl::Display display("test", 320, 200, 80, 50, true, SDL_WINDOW_HIDDEN);
        if (display.vsync() || !display.present())
            return 2;
        display.set_window_size(400, 250);
        int width{}, height{};
        display.window_size(width, height);
        if (width != 400 || height != 250) return 9;
        Device device;
        def::sdl::Lifecycle life(device);
        SDL_Event event{};
        event.type = SDL_EVENT_WILL_ENTER_BACKGROUND;
        if (!SDL_PushEvent(&event) || !life.suspended() || !device.asleep)
            return 3;
        event.type = SDL_EVENT_DID_ENTER_FOREGROUND;
        if (!SDL_PushEvent(&event) || life.suspended() || device.asleep || !life.take_resume() ||
            life.take_resume())
            return 4;
        def::Diagnostics stats;
        stats.enabled = true;
        int frames = 0;
        def::sdl::run(
            display, life, stats, [](const auto&) {}, [&] { ++frames; }, [&] { return frames == 2; });
        if (stats.events < 2 || stats[def::Phase::frame].samples != 1)
            return 5;
        std::uint64_t elapsed = 0;
        def::sdl::run(
            display, life, stats, [](const auto&) {},
            [&](std::uint64_t ns) {
                elapsed = ns;
                ++frames;
            },
            [&] { return frames == 4; });
        if (!elapsed)
            return 7;
    }
    SDL_Quit();
    return 0;
}
