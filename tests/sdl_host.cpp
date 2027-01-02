#include <definitive/sdl_host.hpp>
#include <definitive/sdl_paths.hpp>
#include <definitive/sdl_gamepads.hpp>
#include <definitive/sdl_data_folder.hpp>
#include <algorithm>
#include <vector>

struct Device {
    bool asleep{};
    void suspend(bool value) { asleep = value; }
};

bool SDLCALL watch_only(void*, SDL_Event* event) {
    event->common.timestamp = 0;
    return true;
}

bool SDLCALL keep_relay(void*, SDL_Event* event) {
    return event->common.timestamp != 0;
}

bool pad_policies() {
    using namespace def::sdl;
    if (!init_gamepads()) return false;
    Gamepads<> slots;
    Gamepads<0> devices;
    std::array<SDL_JoystickID, 5> ids{};
    for (std::size_t i = 0; i < ids.size(); ++i) {
        SDL_VirtualJoystickDesc description;
        SDL_INIT_INTERFACE(&description);
        description.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        description.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        ids[i] = SDL_AttachVirtualJoystick(&description);
        if (!ids[i] || slots.connect(ids[i]) != (i < slots.capacity() ? static_cast<int>(i) : -1) ||
            devices.connect(ids[i]) != static_cast<int>(i)) return false;
    }
    SDL_Event event{};
    event.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    event.gbutton.which = ids.back();
    event.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
    event.gbutton.down = true;
    int pressed = 0;
    const auto emit = [&](int slot, def::PadControl control, bool down) {
        if (slot == 4 && control == def::PadControl::south && down) ++pressed;
    };
    devices.digital_event(event, emit);
    devices.digital_event(event, emit);
    bool released_before_close = false;
    const auto removed = devices.disconnect(ids.back(), [&](int slot, def::PadControl control, bool down) {
        released_before_close = slot == 4 && !down && control == def::PadControl::south && devices.get(4);
    });
    devices.clear();
    slots.clear();
    for (const auto id : ids) SDL_DetachVirtualJoystick(id);
    return pressed == 1 && removed == 4 && released_before_close;
}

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
        app_event(SDL_EVENT_RENDER_DEVICE_LOST) != AppEvent::quit ||
        app_event(SDL_EVENT_WINDOW_FOCUS_LOST) != AppEvent::focus_lost ||
        app_event(SDL_EVENT_RENDER_TARGETS_RESET) != AppEvent::reset)
        return 6;
    using namespace def;
    constexpr PauseReasons overlay = 1, focus = 2, background = 4;
    PauseReasons reasons = 0;
    auto transition = update_pause(reasons, overlay);
    if (!transition.stop_clock || !transition.release_input || !transition.redraw) return 12;
    transition = Lifecycle::transition(AppEvent::focus_lost, reasons, focus, background);
    if (!transition.release_input || transition.stop_clock || reasons != (overlay | focus)) return 13;
    transition = Lifecycle::transition(AppEvent::suspended, reasons, focus, background);
    if (!transition.release_input || transition.resume_clock || reasons != (overlay | focus | background)) return 14;
    transition = Lifecycle::transition(AppEvent::quit, reasons, focus, background);
    if (transition.resume_clock || reasons != (overlay | focus | background)) return 15;
    transition = Lifecycle::transition(AppEvent::focus_gained, reasons, focus, background);
    if (transition.resume_clock || !transition.redraw || reasons != (overlay | background)) return 16;
    transition = Lifecycle::transition(AppEvent::resumed, reasons, focus, background);
    if (transition.resume_clock || !transition.redraw || reasons != overlay) return 17;
    transition = update_pause(reasons, 0);
    if (!transition.resume_clock || transition.release_input || reasons) return 18;
    transition = Lifecycle::transition(AppEvent::focus_lost, reasons, 0, background);
    if (!transition.release_input || transition.stop_clock || reasons) return 19;
    // Focus and renderer events can interleave with either half of the
    // background/foreground pair. An independent menu pause survives them all.
    std::array order{SDL_EVENT_WINDOW_FOCUS_LOST, SDL_EVENT_WINDOW_FOCUS_GAINED,
                     SDL_EVENT_WILL_ENTER_BACKGROUND, SDL_EVENT_DID_ENTER_BACKGROUND,
                     SDL_EVENT_WILL_ENTER_FOREGROUND, SDL_EVENT_DID_ENTER_FOREGROUND,
                     SDL_EVENT_RENDER_TARGETS_RESET};
    std::ranges::sort(order);
    do {
        const auto before = [&](auto a, auto b) {
            return std::ranges::find(order, a) < std::ranges::find(order, b);
        };
        if (!before(SDL_EVENT_WINDOW_FOCUS_LOST, SDL_EVENT_WINDOW_FOCUS_GAINED) ||
            !before(SDL_EVENT_WILL_ENTER_BACKGROUND, SDL_EVENT_DID_ENTER_BACKGROUND) ||
            !before(SDL_EVENT_DID_ENTER_BACKGROUND, SDL_EVENT_WILL_ENTER_FOREGROUND) ||
            !before(SDL_EVENT_WILL_ENTER_FOREGROUND, SDL_EVENT_DID_ENTER_FOREGROUND))
            continue;
        reasons = overlay;
        for (auto type : order) {
            const auto result = Lifecycle::transition(app_event(type), reasons, focus, background);
            if (result.stop_clock || result.resume_clock || !(reasons & overlay)) return 24;
        }
        if (reasons != overlay || !update_pause(reasons, 0).resume_clock) return 25;
    } while (std::ranges::next_permutation(order).found);
    if (!SDL_Init(SDL_INIT_VIDEO))
        return 1;
    if (!pad_policies()) return 20;
    {
        def::sdl::Display display("test", 320, 200, 80, 50, true, SDL_WINDOW_HIDDEN);
        int actual_vsync{};
        if (display.vsync() || !SDL_GetRenderVSync(display.renderer(), &actual_vsync) ||
            actual_vsync != 0 || !display.present())
            return 2;
        const auto preferences = std::filesystem::current_path() / "test-startup-preferences";
        std::filesystem::create_directories(preferences);
        const auto picked = preferences / "game-folder.txt";
        if (write_text_file_atomic(picked, "another game folder").status != TextWriteStatus::Written) return 21;
        const auto chosen = recover_data_folder("Test game", "Missing test data", preferences,
            [](const auto& folder) { return folder / "game.dat"; });
        std::filesystem::remove(picked);
        std::filesystem::remove(preferences);
        if (chosen != std::filesystem::path("another game folder") / "game.dat") return 22;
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
        event.type = SDL_EVENT_DID_ENTER_BACKGROUND;
        if (!SDL_PushEvent(&event) || !life.suspended()) return 26;
        event.type = SDL_EVENT_WILL_ENTER_FOREGROUND;
        if (!SDL_PushEvent(&event) || !life.suspended()) return 27;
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
        def::Diagnostics resumed_stats;
        resumed_stats.enabled = true;
        frames = 0;
        bool posted = false;
        def::sdl::run(display, life, resumed_stats, [](const auto&) {},
            [&](std::uint64_t ns) {
                elapsed = ns;
                if (++frames != 1) return;
                event.type = SDL_EVENT_WILL_ENTER_BACKGROUND;
                const bool background = SDL_PushEvent(&event);
                event.type = SDL_EVENT_DID_ENTER_FOREGROUND;
                const bool foreground = SDL_PushEvent(&event);
                posted = background && foreground;
            }, [&] { return frames == 2; });
        if (!posted || elapsed || resumed_stats[def::Phase::frame].samples != 0 || !life.take_resume())
            return 23;

        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        SDL_SetEventFilter(watch_only, nullptr);
        for (auto type : {SDL_EVENT_DID_ENTER_BACKGROUND, SDL_EVENT_WILL_ENTER_FOREGROUND,
                          SDL_EVENT_DID_ENTER_FOREGROUND, SDL_EVENT_TERMINATING}) {
            event = {};
            event.type = type;
            if (!SDL_PushEvent(&event)) return 28;
        }
        SDL_SetEventFilter(nullptr, nullptr);
        // The pushed copies stand in for the native watch calls. Remove them
        // to reproduce SDL's watch-only lifecycle delivery.
        SDL_FilterEvents(keep_relay, nullptr);
        std::vector<def::sdl::AppEvent> delivered;
        def::sdl::poll(stats, [&](const SDL_Event& e) { delivered.push_back(app_event(e.type)); });
        if (delivered != std::vector{AppEvent::suspended, AppEvent::resumed, AppEvent::quit} ||
            life.suspended() || !life.take_resume())
            return 29;
    }
    SDL_Quit();
    return 0;
}
