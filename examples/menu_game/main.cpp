#include <SDL3/SDL_main.h>
#include <definitive/sdl_audio_output.hpp>
#include <definitive/sdl_host.hpp>
#include <definitive/sdl_paths.hpp>
#include <definitive/sdl_system_menu.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>

using namespace def;
using namespace def::sdl;

enum class Action { jump };
struct Values {
    bool fullscreen{}, hard{};
    int volume = 50;
    TouchControls touch = TouchControls::automatic;
};
using Keys = Actions<Action, 1>;
constexpr std::array items{
    standard_field<Standard::fullscreen, &Values::fullscreen, Values>(),
    standard_field<Standard::volume, &Values::volume, Values>(),
    standard_field<Standard::touch_controls, &Values::touch, Values>(),
    MenuField<Values>{Standard::custom, SettingField<Values>::member<&Values::hard>(
        "hard", "Hard mode", {SettingNumber::toggle})},
};
constexpr std::array controls{TouchControl{"jump", "Jump"}};
constexpr std::array<Keys::Control, 1> routes{Action::jump};
constexpr std::array pause_rows{PauseItem{"restart", "Restart"}};

void check(bool ok) {
    if (!ok) throw std::runtime_error(SDL_GetError());
}

struct Game {
    Display display{"Jump  |  F10 Menu", 800, 600, 320, 240, true};
    Overlay overlay{display.renderer()};
    SoundOutput sound{{{48'000, 2, true}, 2'400, 800}};
    Lifecycle life{sound};
    Diagnostics stats;
    Configuration<Values, Keys> settings;
    SystemMenu<Game, Values, Keys> menu{*this, settings, pause_rows};
    Gamepads<> pads;
    Box output{}, safe{};
    PauseReasons inactive{};
    std::uint64_t time_left{};
    std::uint32_t noise = 1;
    unsigned noise_left{};
    float height{}, speed{};
    bool quit{}, cut_elapsed{};

    explicit Game(const std::filesystem::path& folder)
        : settings(folder.empty() ? folder : folder / "settings.json", {}, items, Keys{std::array{ActionBinding{
              "Jump", SDL_SCANCODE_SPACE, SDL_SCANCODE_UNKNOWN,
              SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_INVALID, "jump"}}}, controls) {
        settings.load([this](auto code) { return reserved_input(*this, code); });
        for (const auto& warning : settings.warnings()) SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", warning.c_str());
        if (!fixed_display()) changed("fullscreen");
        changed("volume");
        enumerate_gamepads([&](auto id) { pads.connect(id); });
        layout();
        sync_pause();
    }

    static bool reserved(SDL_Scancode code) {
        return code == SDL_SCANCODE_F10 || code == SDL_SCANCODE_F11 || code == SDL_SCANCODE_AC_BACK;
    }
    static bool reserved(SDL_GamepadButton button) {
        return button == SDL_GAMEPAD_BUTTON_START;
    }
    std::optional<std::string_view> available(std::string_view id) const {
        if (id == "volume" && !sound.available()) return "No audio device";
        return "";
    }
    void changed(std::string_view id) {
        auto& values = settings.active();
        if (id == "quit") quit = true;
        if (id == "restart") {
            height = speed = 0;
            noise_left = 0;
        }
        if (id == "fullscreen" && !display.set_fullscreen(values.fullscreen)) {
            SDL_Log("Fullscreen: %s", SDL_GetError());
            values.fullscreen = display.fullscreen();
        }
        if (id == "volume" && sound.available()) check(sound.set_gain(values.volume / 100.f));
    }

    bool visible() const { return output.w > 0 && output.h > 0 && safe.w > 0 && safe.h > 0; }
    bool stopped() const { return menu.paused() || inactive || !visible(); }
    void paused(bool) {
        settings.bindings().clear();
        cut_elapsed = true;
        sync_pause();
    }
    void sync_pause() {
        if (sound.available()) check(sound.pause(stopped()));
    }
    void layout() {
        overlay.update();
        if (output != overlay.output() || safe != overlay.safe()) {
            if (!visible()) cut_elapsed = true;
        }
        output = overlay.output();
        safe = overlay.safe();
        menu.layout(output, safe, overlay.pixels_per_mm(), output, overlay.font_metrics());
    }

    void event(const SDL_Event& e) {
        const auto type = app_event(e.type);
        if (type == AppEvent::quit) { quit = true; return; }
        const bool was_stopped = stopped();
        const auto lifecycle = Lifecycle::transition(type, inactive, 1, 2);
        auto& input = settings.bindings();
        if (lifecycle.release_input || type == AppEvent::reset) input.clear();
        if (type == AppEvent::reset) overlay.invalidate();
        layout();
        const int device = pads.route(e);
        const auto p = visible() ? pointer(display.renderer(), e) : std::nullopt;
        const bool used = menu.event(e, p);
        if (was_stopped != stopped()) {
            cut_elapsed = true;
        }
        if (e.type == SDL_EVENT_GAMEPAD_REMOVED) {
            input.event(e, device);
            return;
        }
        if (used || stopped()) return;
        if (p) {
            if (p->finger && menu.controls_shown())
                input.pointer(*p, *settings.layout(), routes);
        } else {
            input.event(e, device);
        }
    }

    void step() {
        const auto input = settings.bindings().poll();
        if (height == 0 && input.pressed.test(std::size_t(Action::jump))) {
            speed = 3.2f;
            noise_left = 2'400;
        }
        height = std::max(0.f, height + speed);
        speed = height > 0 ? speed - (settings.active().hard ? .19f : .11f) : 0.f;

        if (!sound.available()) return;
        std::array<Stereo, 800> pcm{};
        for (auto& sample : pcm) {
            if (!noise_left) break;
            noise = noise * 1'664'525u + 1'013'904'223u;
            const float amplitude = .09f * (noise_left-- / 2'400.f);
            const float value = (noise >> 31) ? amplitude : -amplitude;
            sample = {value, value};
        }
        check(sound.push(pcm));
    }

    void frame(std::uint64_t elapsed) {
        const bool was_stopped = stopped();
        layout();
        menu.repeat(SDL_GetTicksNS());
        if (was_stopped != stopped()) cut_elapsed = true;
        if (std::exchange(cut_elapsed, false)) elapsed = 0;
        sync_pause();
        constexpr std::uint64_t tick = 16'666'667;
        if (!stopped()) {
            time_left += std::min<std::uint64_t>(elapsed, 100'000'000);
            while (time_left >= tick) {
                step();
                time_left -= tick;
            }
        }
        if (!visible()) return;

        auto* renderer = display.renderer();
        check(SDL_SetRenderDrawColor(renderer, 19, 28, 42, 255));
        check(SDL_RenderClear(renderer));
        const int floor = safe.y + 2 * safe.h / 3;
        overlay.fill({safe.x, floor, safe.w, 3}, {107, 145, 169});
        overlay.fill({safe.x + safe.w / 2 - 12, floor - 24 - int(height), 24, 24}, {253, 207, 97});
        auto art = menu.draw();
        if (menu.controls_shown() && !menu.paused() && !settings.layout()->hidden(0))
            menu.paint_control(art, 0, settings.bindings().held(Action::jump));
        overlay.paint(output.w, output.h, art);
        check(display.present());
    }
};

int main(int argc, char** argv) try {
    separate_pointer_devices();
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    Runtime runtime(SDL_INIT_VIDEO, "Jump");
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) SDL_Log("Audio unavailable: %s", SDL_GetError());
    init_gamepads();
    const bool smoke = argc > 1 && std::string_view(argv[1]) == "--smoke";
    const auto folder = smoke ? std::filesystem::path{} : preferences("Definitive", "MenuJump");
    if (!smoke && folder.empty()) throw std::runtime_error("Cannot locate user preferences");
    Game game(folder);
    if (smoke) {
        SDL_Event key{};
        key.type = SDL_EVENT_KEY_DOWN;
        key.key.scancode = SDL_SCANCODE_SPACE;
        game.event(key);
        game.frame(16'666'667);
        game.frame(16'666'667);
        if (game.height <= 0) throw std::runtime_error("Jump did not start");
        key.key.scancode = SDL_SCANCODE_F10;
        game.event(key);
        const float height = game.height;
        for (int i = 0; i < 120; ++i) game.frame(16'666'667);
        if (game.height != height || !game.menu.paused()) throw std::runtime_error("Pause did not freeze the jump");
        game.event(key);
        for (int i = 0; i < 240; ++i) game.frame(16'666'667);
        if (game.height != 0 || game.menu.paused()) throw std::runtime_error("Jump did not finish");
        return 0;
    }
    run(game.display, game.life, game.stats, [&](const SDL_Event& e) { game.event(e); },
        [&](std::uint64_t elapsed) { game.frame(elapsed); }, [&] { return game.quit; });
    return 0;
} catch (const std::exception& e) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", e.what());
    return 1;
}
