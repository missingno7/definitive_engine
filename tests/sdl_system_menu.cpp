#include <definitive/sdl_system_menu.hpp>
#include <iostream>
#include <fstream>
#include <source_location>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#define DEF_TTF_SHOTS
#include "menu_shots.hpp"

namespace {
using namespace def;
using namespace def::sdl;
enum class Action { jump };
struct Values {
    bool fullscreen{}, mute{}, hard{};
    int volume = 50, skip{};
};
using Keys = def::sdl::Actions<Action, 1>;
constexpr std::array fields{
    standard_field<Standard::fullscreen, &Values::fullscreen, Values>(),
    standard_field<Standard::volume, &Values::volume, Values>(),
    standard_field<Standard::mute, &Values::mute, Values>(),
    MenuField<Values>{Standard::custom, SettingField<Values>::member<&Values::hard>("hard", "Hard mode", {SettingNumber::toggle})},
    MenuField<Values>{Standard::hidden, SettingField<Values>::member<&Values::skip>("skip", "", {SettingNumber::integer, 0, 100})},
};
constexpr std::array controls{TouchControl{"jump", "Jump"}};
Keys defaults() {
    return Keys{std::array{ActionBinding{
        "Jump", SDL_SCANCODE_SPACE, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_INVALID, "jump"}}};
}
struct Game {
    bool quit{};
    bool hide_hard{}, hide_volume{}, disable_volume{};
    int changes{};
    Configuration<Values, Keys> config;
    Values& settings = config.active();
    Keys& keys = config.bindings();
    TouchLayout& touch = *config.layout();
    SystemMenu<Game, Values, Keys> menu{*this, config};
    explicit Game(std::filesystem::path folder = {})
        : config(folder.empty() ? folder : folder / "settings.json", {}, fields, defaults(), controls) {}
    std::optional<std::string_view> available(std::string_view id) const {
        if ((id == "hard" && hide_hard) || (id == "volume" && hide_volume)) return {};
        if (id == "volume" && disable_volume) return "Audio unavailable";
        return id == "fullscreen" ? "Window managed by platform" : "";
    }
    void changed(std::string_view id) { if (id == "quit") quit = true; else ++changes; }
};
void check(bool value, std::source_location at = std::source_location::current()) {
    if (!value) throw std::runtime_error("system menu regression at line " + std::to_string(at.line()));
}
int review_regressions() {
    struct Host {
        std::optional<std::string_view> available(std::string_view id) const {
            if (id == "resume") return {};
            if (id == "settings") return "Hidden by game";
            return "";
        }
        void changed(std::string_view) {}
    } host;
    constexpr Box out{0, 0, 1000, 500}, portrait{0, 0, 500, 1000};
    using PadKeys = Actions<Action, 2>;
    Configuration<Values, PadKeys> config({}, Values{}, std::span{fields}.first<3>(), PadKeys(std::array{
        ActionBinding{"Jump", SDL_SCANCODE_SPACE, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_BUTTON_INVALID, "jump"},
        ActionBinding{"Menu", SDL_SCANCODE_M, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_INVALID, "menu"}
    }), controls);
    SystemMenu menu(host, config);
    using Sheet = decltype(menu)::Sheet;
    int failures = 0;
    const auto expect = [&](bool pass, const char* name) {
        if (!pass) { ++failures; std::cerr << name << '\n'; }
    };
    const auto key = [&](SDL_Scancode code, Uint16 mod = 0) {
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN; e.key.scancode = code; e.key.mod = mod;
        const bool consumed = menu.event(e);
        e.type = SDL_EVENT_KEY_UP; menu.event(e);
        return consumed;
    };
    const auto pad = [&](SDL_GamepadButton code, SDL_JoystickID which = 1) {
        SDL_Event e{};
        e.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN; e.gbutton.button = Uint8(code); e.gbutton.which = which;
        menu.event(e);
        e.type = SDL_EVENT_GAMEPAD_BUTTON_UP; menu.event(e);
    };
    menu.layout(out, out);
    pad(SDL_GAMEPAD_BUTTON_SOUTH);
    expect(menu.selected() == "resume", "Review: Resume cannot be hidden");
    pad(SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    pad(SDL_GAMEPAD_BUTTON_SOUTH);
    expect(menu.sheet() == Sheet::settings, "Review 1: rebound Menu opens play and Activate still works inside");
    menu.open(Sheet::settings, "keys");
    key(SDL_SCANCODE_RETURN);
    key(SDL_SCANCODE_F11);
    expect(!config.active().fullscreen && menu.capturing(), "Review 10: F11 leaves capture active");
    key(SDL_SCANCODE_RETURN, SDL_KMOD_ALT);
    expect(!config.active().fullscreen && menu.capturing(), "Review 10: fullscreen chords do nothing in capture");
    menu.open(Sheet::settings, "gamepad");
    pad(SDL_GAMEPAD_BUTTON_SOUTH);
    SDL_Event removed{};
    removed.type = SDL_EVENT_GAMEPAD_REMOVED; removed.gdevice.which = 2;
    menu.event(removed);
    expect(menu.capturing(), "Review 11: unrelated pad does not cancel capture");
    menu.open(Sheet::settings, "sound");
    menu.layout({}, {});
    expect(!key(SDL_SCANCODE_RIGHT) && config.active().volume == 50, "Review 13: hidden sheet cannot change volume");
    std::array<TouchLayout::Anchor, 2> anchors{{{false, false, 500, 500}, {true, false, 500, 500}}};
    constexpr std::array radii{.08f, .08f};
    TouchLayout layout(anchors, radii, 80);
    layout.project(portrait);
    const auto a = layout.screen(0), b = layout.screen(1);
    expect(a != b && std::ranges::equal(layout.anchors(), anchors), "Review 5: portrait keeps both controls and the saved anchors");
    return failures;
}
void release_and_save() {
    struct Host {
        Configuration<Values, Keys>* config{};
        std::vector<bool> stops;
        int releases{};
        std::optional<std::string_view> available(std::string_view) const { return ""; }
        void changed(std::string_view id) { if (id == "fullscreen") config->active().fullscreen = false; }
        void paused(bool value) { stops.push_back(value); }
        void release_controls() { ++releases; }
    } host;
    const auto file = std::filesystem::current_path() / "system-menu-configuration" / "retry.json";
    std::filesystem::create_directories(file.parent_path());
    std::filesystem::remove(file);
    std::filesystem::create_directory(file);
    {
        Configuration<Values, Keys> config(file, {}, fields, defaults(), controls);
        host.config = &config;
        SystemMenu menu(host, config);
        using Sheet = decltype(menu)::Sheet;
        constexpr Box out{0, 0, 1000, 700};
        const auto key = [&](SDL_Scancode code) {
            SDL_Event e{};
            e.type = SDL_EVENT_KEY_DOWN; e.key.scancode = code;
            menu.event(e);
            e.type = SDL_EVENT_KEY_UP; menu.event(e);
        };
        menu.layout(out, out);
        auto& actions = config.bindings();
        const auto b = menu.control_bounds("jump");
        const def::sdl::Pointer finger{def::sdl::Phase::down, 14, b.x + b.w / 2, b.y + b.h / 2, true};
        check(!menu.event({}, finger));
        actions.pointer(finger, *config.layout(), std::array<Keys::Control, 1>{Action::jump});
        check(actions.held(Action::jump));
        key(SDL_SCANCODE_Z);
        check(!actions.held(Action::jump) && host.releases == 2);
        menu.open(Sheet::touch);
        key(SDL_SCANCODE_TAB); key(SDL_SCANCODE_RIGHT);
        check(config.layout()->editing());
        key(SDL_SCANCODE_UP); key(SDL_SCANCODE_UP); key(SDL_SCANCODE_RETURN);
        check(!menu.paused() && config.layout()->automatic());
        menu.open(Sheet::touch);
        menu.edit(decltype(menu)::Tool::opacity_down);
        for (auto button : {SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_SOUTH}) {
            SDL_Event e{};
            e.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN; e.gbutton.button = Uint8(button); e.gbutton.which = 1;
            check(menu.event(e));
            e.type = SDL_EVENT_GAMEPAD_BUTTON_UP; check(menu.event(e));
        }
        check(!menu.paused() && config.layout()->opacity() == 70);
        menu.open(Sheet::touch);
        menu.edit(decltype(menu)::Tool::opacity_down);
        menu.edit(decltype(menu)::Tool::apply);
        check(!menu.paused() && !config.save_problem().empty() && std::filesystem::is_directory(file));
        std::filesystem::remove(file);
        menu.open(); key(SDL_SCANCODE_F10);
        check(config.save_problem().empty() && std::filesystem::exists(file));
        check(host.stops == std::vector<bool>({true, false, true, false, true, false, true, false}));
        key(SDL_SCANCODE_F11);
        check(!config.active().fullscreen && read_text_file(file, kSettingsMaxBytes).text.find("fullscreen") == std::string::npos);
        menu.open(Sheet::settings, "picture");
        check(std::ranges::any_of(menu.draw(), [](const UiDraw& draw) { return draw.label.find("Off") != std::string::npos; }));
        const auto previous = file.parent_path() / "retry.previous";
        std::filesystem::rename(file, previous);
        std::filesystem::create_directory(file);
        config.active().volume = 70;
        check(!config.commit("volume") && !config.save_problem().empty());
        std::filesystem::remove(file);
        std::filesystem::rename(previous, file);
    }
    Configuration<Values, Keys> reload(file, {}, fields, defaults(), controls);
    reload.load();
    check(reload.active().volume == 70 && reload.layout()->opacity() == 60);
    std::filesystem::remove(file);
    const auto invalid = [&](std::span<const TouchControl> declarations, std::string_view id) {
        try { Configuration<Values, Keys> bad({}, {}, fields, defaults(), declarations); }
        catch (const std::invalid_argument& error) { return std::string_view(error.what()).find(id) != std::string_view::npos; }
        return false;
    };
    check(invalid(std::array{controls.front(), controls.front()}, "jump"));
    check(invalid(std::array{TouchControl{"settings", "Reserved"}}, "settings"));
    check(invalid(std::array{TouchControl{"large", "Large", false, 1.f}}, "large"));
}
void reserved_bindings_on_disk() {
    const auto file = std::filesystem::current_path() / "system-menu-configuration" / "menu-shortcuts.json";
    for (auto key : {SDL_SCANCODE_F10, SDL_SCANCODE_AC_BACK, SDL_SCANCODE_F11}) {
        std::ofstream(file) << "{\"bindings\":{\"jump\":{\"key\":" << int(key) << "}}}";
        Configuration<Values, Keys> config(file, {}, fields, defaults());
        config.load();
        check(config.bindings().binding(0).key == SDL_SCANCODE_SPACE && config.warnings().size() == 1);
    }
    Configuration<Values, Keys> no_fullscreen(file, {}, std::span{fields}.subspan(1), defaults());
    no_fullscreen.load();
    check(no_fullscreen.bindings().binding(0).key == SDL_SCANCODE_F11 && no_fullscreen.warnings().empty());

    std::ofstream(file) << "{\"bindings\":{\"jump\":{\"pad\":" << int(SDL_GAMEPAD_BUTTON_START) << "}}}";
    Configuration<Values, Keys> default_menu(file, {}, fields, defaults());
    default_menu.load();
    check(default_menu.bindings().binding(0).button == SDL_GAMEPAD_BUTTON_SOUTH &&
          default_menu.warnings().size() == 1);
    using TwoKeys = Actions<Action, 2>;
    Configuration<Values, TwoKeys> custom_menu(file, {}, fields, TwoKeys(std::array{
        defaults().binding(0), ActionBinding{"Menu", SDL_SCANCODE_M, SDL_SCANCODE_UNKNOWN,
            SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_INVALID, "menu"}}));
    custom_menu.load();
    check(custom_menu.bindings().binding(0).button == SDL_GAMEPAD_BUTTON_START &&
          custom_menu.warnings().empty());
    std::filesystem::remove(file);
}
void seven_phone_rows() {
    constexpr auto row = [](const char* id) {
        return MenuField<Values>{Standard::custom,
            SettingField<Values>::member<&Values::hard>(id, "Option", {SettingNumber::toggle})};
    };
    const std::array items{row("one"), row("two"), row("three"), row("four"), row("five"), row("six"), row("seven")};
    struct Host {
        std::optional<std::string_view> available(std::string_view) const { return ""; }
        void changed(std::string_view) {}
    } host;
    Configuration<Values, Keys> config({}, {}, items, defaults(), controls);
    SystemMenu menu(host, config);
    menu.layout({0, 0, 2400, 1080}, {110, 0, 2180, 1080}, 16);
    menu.event({}, def::sdl::Pointer{def::sdl::Phase::move, 1, 0, 0, true});
    menu.open(decltype(menu)::Sheet::settings, "game");
    check(menu.bounds("seven").h > 100);
}
int reported_faults() {
    Game game;
    auto& menu = game.menu;
    constexpr Box out{0, 0, 2400, 1080};
    menu.layout(out, {110, 0, 2180, 1080}, 16);
    int failures = 0;
    const auto expect = [&](bool pass, const char* name) {
        if (!pass) { ++failures; std::cerr << name << '\n'; }
    };
    const auto send = [&](Uint32 type, SDL_Scancode code = SDL_SCANCODE_UNKNOWN) {
        SDL_Event e{};
        e.type = type; e.key.scancode = code;
        return menu.event(e);
    };
    send(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_SPACE);
    menu.open();
    expect(!send(SDL_EVENT_KEY_UP, SDL_SCANCODE_SPACE), "release of game-owned key");
    expect(!send(SDL_EVENT_QUIT), "quit passes menu");
    expect(!send(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED), "resize passes menu");
    const auto axis = [&](SDL_GamepadAxis axis, Sint16 value) {
        SDL_Event e{};
        e.type = SDL_EVENT_GAMEPAD_AXIS_MOTION; e.gaxis.axis = Uint8(axis); e.gaxis.value = value;
        menu.event(e);
    };
    axis(SDL_GAMEPAD_AXIS_LEFTY, 22000);
    axis(SDL_GAMEPAD_AXIS_LEFTX, 1000);
    axis(SDL_GAMEPAD_AXIS_LEFTY, 22500);
    expect(menu.selected() == "settings", "other axis must not retrigger held Down");
    menu.open();
    SDL_Event wheel{};
    wheel.type = SDL_EVENT_MOUSE_WHEEL; wheel.wheel.integer_y = -1;
    menu.event(wheel);
    // On a full sheet the wheel can be a no-op, so the scrollable-page check runs separately.
    const auto settings = menu.bounds("settings");
    const int x = settings.x + settings.w / 2, y = settings.y + settings.h / 2;
    menu.event({}, def::sdl::Pointer{def::sdl::Phase::down, 99, x, y, true});
    menu.event({}, def::sdl::Pointer{def::sdl::Phase::up, 99, x + 20, y, true});
    using Sheet = decltype(game.menu)::Sheet;
    expect(menu.sheet() == Sheet::settings, "touch tolerance scales with row height");
    menu.open(Sheet::settings);
    send(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_ESCAPE);
    expect(menu.selected() == "settings", "back restores Settings row");
    const auto kept = menu.control_bounds(menu_control);
    menu.event({}, def::sdl::Pointer{def::sdl::Phase::down, 100, kept.x + kept.w / 2, kept.y + kept.h / 2, true});
    expect(menu.paused(), "hidden Menu cannot close a sheet");
    def::sdl::Actions<Action, 1> fixed{std::array{ActionBinding{
        "Jump", SDL_SCANCODE_SPACE, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_SOUTH,
        SDL_GAMEPAD_BUTTON_INVALID, "jump", false, false}}};
    expect(!fixed.binding(0).bind_keys && !fixed.binding(0).bind_pad, "binding flags round trip");
    return failures;
}
void run(int paints) {
    Game game;
    auto& menu = game.menu;
    const Box screen{0, 0, 800, 600};
    Canvas8 canvas(&font8);
    canvas.resize(screen.w, screen.h);
    int step = 0;
    const auto draw_between_events = [&] {
        const int count = paints < 0 ? (++step * 3) % 5 : paints;
        for (int i = 0; i < count; ++i) canvas.paint(menu.draw());
    };
    const auto key = [&](SDL_Scancode code) {
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.scancode = code;
        menu.event(e);
        draw_between_events();
    };
    const auto tap = [&](Box b) {
        check(b.w > 0 && b.h > 0);
        SDL_Event e{};
        e.button.button = SDL_BUTTON_LEFT;
        e.button.x = float(b.x + b.w / 2);
        e.button.y = float(b.y + b.h / 2);
        e.type = SDL_EVENT_MOUSE_BUTTON_DOWN; menu.event(e); draw_between_events();
        e.type = SDL_EVENT_MOUSE_BUTTON_UP; menu.event(e); draw_between_events();
    };
    menu.layout({}, {}, 0);
    key(SDL_SCANCODE_F10);
    check(!menu.paused());
    menu.layout(screen, screen, 0);
    key(SDL_SCANCODE_F10);
    tap(menu.bounds("settings"));
    key(SDL_SCANCODE_RETURN);
    check(!game.settings.fullscreen && game.changes == 0);
    check(std::ranges::any_of(menu.draw(), [](const auto& c) { return c.label == "Window managed by platform"; }));
    key(SDL_SCANCODE_TAB); key(SDL_SCANCODE_RIGHT);
    check(game.settings.volume == 60);
    key(SDL_SCANCODE_DOWN); key(SDL_SCANCODE_RETURN);
    check(game.settings.mute);
    key(SDL_SCANCODE_TAB); key(SDL_SCANCODE_RETURN);
    check(game.settings.hard && game.changes == 3);
    key(SDL_SCANCODE_TAB); key(SDL_SCANCODE_RETURN); key(SDL_SCANCODE_J);
    check(game.keys.lookup(SDL_SCANCODE_J) == Action::jump);
    key(SDL_SCANCODE_ESCAPE);
    tap(menu.bounds("touch_layout"));
    using Tool = def::TouchEditor::Action;
    tap(menu.control_bounds(menu_control));
    for (auto tool : {Tool::toggle, Tool::mirror, Tool::smaller, Tool::reset_all}) {
        tap(menu.tool_bounds(tool));
        const auto b = menu.control_bounds(menu_control);
        check(!game.touch.hidden(1) && game.touch.screen_hit(b.x + b.w / 2, b.y + b.h / 2) == 1);
    }
    key(SDL_SCANCODE_ESCAPE);
    check(!game.touch.editing() && game.changes == 4);
    key(SDL_SCANCODE_F10);
    const auto box = menu.control_bounds(menu_control);
    const auto tap_menu = [&](def::sdl::Phase phase) {
        menu.event({}, def::sdl::Pointer{phase, 19, box.x + box.w / 2, box.y + box.h / 2, true});
    };
    tap_menu(def::sdl::Phase::down);
    tap_menu(def::sdl::Phase::up);
    check(menu.paused());
    SDL_Event e{};
    e.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    e.gaxis.axis = SDL_GAMEPAD_AXIS_LEFTY;
    e.gaxis.value = 20000;
    menu.event(e);
    check(menu.selected() == "settings");
    menu.repeat(350'000'000);
    check(menu.selected() == "touch_layout");
    e.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    menu.event(e);
    menu.repeat(1'000'000'000);
    check(menu.selected() == "touch_layout");
    auto anchors = std::vector<TouchLayout::Anchor>(game.touch.anchors().begin(), game.touch.anchors().end());
    anchors.back().hidden = true;
    anchors.back().x = TouchLayout::Anchor::kMost;
    check(game.touch.restore_anchors(anchors, 70, true, true) && !game.touch.hidden(1));
    for (const auto safe : {Box{17, 0, 283, 160}, Box{0, 14, 160, 286}, Box{27, 24, 993, 728}, Box{1, 1, 1, 1}}) {
        menu.layout(safe, safe);
        const auto b = menu.control_bounds(menu_control);
        check(b.w && b.h && safe.contains(b.x, b.y));
    }
}
void painters() {
    Game game;
    constexpr Box out{0, 0, 800, 600};
    game.menu.layout(out, {11, 5, 770, 581}, 0);
    auto b = game.menu.control_bounds(menu_control);
    game.menu.event({}, def::sdl::Pointer{def::sdl::Phase::move, 1, 0, 0, true});
    const auto commands = game.menu.draw();
    check(commands.front().bounds == b);
    Canvas8 bitmap(&font8);
    bitmap.resize(out.w, out.h);
    bitmap.paint(commands);
    std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface(
        SDL_CreateSurface(out.w, out.h, SDL_PIXELFORMAT_ARGB8888), SDL_DestroySurface);
    check(bool(surface));
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateSoftwareRenderer(surface.get()), SDL_DestroyRenderer);
    check(bool(renderer));
    Overlay ttf(renderer.get());
    ttf.paint(out.w, out.h, commands);
    check(SDL_FlushRenderer(renderer.get()));
    Uint8 r{}, g{}, blue{}, a{};
    const auto painted = [&](int x, int y) {
        check(SDL_ReadSurfacePixel(surface.get(), x, y, &r, &g, &blue, &a));
        return r || g || blue;
    };
    check(bitmap.at(b.x + b.w / 2, b.y + 3) && painted(b.x + b.w / 2, b.y + 3));
    check(!bitmap.at(b.x - 1, b.y + b.h / 2) && !painted(b.x - 1, b.y + b.h / 2));
    check(SDL_SetRenderDrawBlendMode(renderer.get(), SDL_BLENDMODE_NONE));
    check(SDL_SetRenderDrawColor(renderer.get(), 128, 128, 128, 255));
    check(SDL_RenderClear(renderer.get()));
    game.menu.open();
    ttf.paint(out.w, out.h, game.menu.draw());
    check(SDL_FlushRenderer(renderer.get()));
    check(painted(0, 0) && r < 128);
    SDL_BlendMode after{};
    check(SDL_GetRenderDrawBlendMode(renderer.get(), &after) && after == SDL_BLENDMODE_NONE);
}
void configuration_files() {
    const auto folder = std::filesystem::current_path() / "system-menu-configuration";
    std::filesystem::create_directories(folder);
    const auto path = folder / "settings.json";
    const auto write = [&](std::string_view text) {
        std::ofstream out(path, std::ios::binary);
        out << text;
        check(bool(out));
    };
    const auto read = [&](const auto& file) {
        return def::read_text_file(file, def::kSettingsMaxBytes).text;
    };
    constexpr std::array actions{
        ActionBinding{"Jump", SDL_SCANCODE_SPACE, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_INVALID, "jump"},
        ActionBinding{"Use", SDL_SCANCODE_U, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_INVALID, "use"}};
    using Bindings = def::sdl::Actions<Action, 2>;
    constexpr std::array original_controls{TouchControl{"jump", "Jump"}, TouchControl{"use", "Use"}};
    write(R"({"volume":79,"hard":"bad","skip":42,"ignored":{"nested":4},"version":999})");
    Configuration<Values, Bindings> config(path, {}, fields, Bindings(actions), original_controls);
    config.load();
    check(config.active().volume == 79 && !config.active().hard && config.active().skip == 42 && config.warnings().size() == 1);
    std::string error;
    check(config.override_setting("volume", "10", error) && config.active().volume == 10);
    check(config.bindings().bind(std::size_t(0), std::size_t(0), SDL_SCANCODE_J) && config.commit("bindings"));
    config.layout()->begin();
    config.layout()->resize(0, 120);
    config.layout()->mirror();
    config.layout()->set_fixed_stick(true);
    config.layout()->set_opacity(50);
    config.layout()->finish(true);
    check(config.commit("touch_layout"));
    config.active().mute = true;
    check(config.commit("mute"));
    const auto text = read(path);
    check(text.find("79") != std::string::npos && text.find("ignored") == std::string::npos &&
          text.find("fullscreen") == std::string::npos && text.find("version") == std::string::npos);
    const auto contains = [&](std::string_view fragment) { return text.find(fragment) != std::string::npos; };
    check(contains("\n  \"bindings\": {\n    \"jump\": {\n      \"key\": ") && contains("\n    }\n  },"));
    check(contains("\n    \"fixed\": true,\n    \"mirrored\": true,\n    \"controls\": {\n      \"jump\": {") &&
          (contains("\n        \"right\": true") || contains("\n        \"right\": false")) &&
          (contains("\n        \"bottom\": true") || contains("\n        \"bottom\": false")) &&
          contains("\n        \"hidden\": false\n      }"));
    constexpr std::array swapped_actions{actions[1], actions[0]};
    constexpr std::array reordered_controls{original_controls[1], original_controls[0]};
    constexpr std::array reordered_fields{fields[4], fields[3], fields[2], fields[1], fields[0]};
    Configuration<Values, Bindings> again(path, {}, reordered_fields, Bindings(swapped_actions), reordered_controls);
    again.load();
    check(again.active().volume == 79 && again.active().mute && again.active().skip == 42);
    check(again.bindings().binding(1).key == SDL_SCANCODE_J && again.bindings().binding(0).key == SDL_SCANCODE_U);
    check(again.layout()->fixed_stick() && again.layout()->mirrored() && again.layout()->opacity() == 50 &&
          again.layout()->anchors()[1] == config.layout()->anchors()[0]);
    check(again.warnings().empty());

    write("{ truncated");
    Game broken(folder);
    broken.config.load();
    check(broken.settings.volume == 50 && !broken.config.save_problem().empty());
    check(read(path) == "{ truncated");
    check(broken.config.commit("hard"));
    check(read(folder / "settings.json.unreadable") == "{ truncated" ||
          std::filesystem::exists(folder / "settings.json.unreadable.1"));
    check(broken.config.save_problem().find("backed up") != std::string::npos && broken.config.commit("mute"));
    check(broken.config.save_problem().empty());
    Game cannot_write(path);
    cannot_write.menu.layout({0, 0, 640, 360}, {0, 0, 640, 360});
    check(!cannot_write.config.commit("mute") && !cannot_write.config.save_problem().empty());
    cannot_write.menu.open();
    check(std::ranges::any_of(cannot_write.menu.draw(), [&](const auto& c) {
        return c.label == cannot_write.config.save_problem();
    }));
}

void failed_replacement_keeps_unreadable_settings() {
#ifdef _WIN32
    const auto path = std::filesystem::current_path() / "system-menu-configuration" / "blocked.json";
    auto old_backup = path;
    old_backup += ".unreadable";
    auto directory = path;
    directory += ".unreadable.1";
    auto new_backup = path;
    new_backup += ".unreadable.2";
    std::filesystem::remove(new_backup);
    std::filesystem::remove(directory);
    std::filesystem::create_directory(directory);
    std::ofstream(path) << "{broken";
    std::ofstream(old_backup) << "{earlier";
    Configuration<Values, Keys> config(path, {}, fields, defaults());
    config.load();
    const auto lock = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    check(lock != INVALID_HANDLE_VALUE);
    const bool saved = config.commit("hard");
    CloseHandle(lock);
    check(!saved && read_text_file(path, 64).text == "{broken");
    check(read_text_file(old_backup, 64).text == "{earlier" && std::filesystem::is_directory(directory) &&
          read_text_file(new_backup, 64).text == "{broken");
    check(config.save_pending() && read_text_file(path, 64).text.find("hard") != std::string::npos);
    std::filesystem::remove(path);
    std::filesystem::remove(old_backup);
    std::filesystem::remove(directory);
    std::filesystem::remove(new_backup);
#endif
}

void navigation_details() {
    struct Data {
        bool a{}, b{}, c{}, d{}, e{}, f{}, g{}, h{}, i{}, j{}, k{}, l{};
        bool fullscreen{};
        TouchControls touch{};
    };
    using F = SettingField<Data>;
    const std::array items{
        standard_field<Standard::fullscreen, &Data::fullscreen, Data>(),
        standard_field<Standard::touch_controls, &Data::touch, Data>(),
        MenuField<Data>{Standard::custom, F::member<&Data::a>("a", "A", {SettingNumber::toggle})},
        MenuField<Data>{Standard::custom, F::member<&Data::b>("b", "B", {SettingNumber::toggle})},
        MenuField<Data>{Standard::custom, F::member<&Data::c>("c", "C", {SettingNumber::toggle})},
        MenuField<Data>{Standard::custom, F::member<&Data::d>("d", "D", {SettingNumber::toggle})},
        MenuField<Data>{Standard::custom, F::member<&Data::e>("e", "E", {SettingNumber::toggle})},
        MenuField<Data>{Standard::custom, F::member<&Data::f>("f", "F", {SettingNumber::toggle})},
        MenuField<Data>{Standard::custom, F::member<&Data::g>("g", "G", {SettingNumber::toggle})},
        MenuField<Data>{Standard::custom, F::member<&Data::h>("h", "H", {SettingNumber::toggle})},
        MenuField<Data>{Standard::custom, F::member<&Data::i>("i", "I", {SettingNumber::toggle})},
        MenuField<Data>{Standard::custom, F::member<&Data::j>("j", "J", {SettingNumber::toggle})},
        MenuField<Data>{Standard::custom, F::member<&Data::k>("k", "K", {SettingNumber::toggle})},
        MenuField<Data>{Standard::custom, F::member<&Data::l>("l", "L", {SettingNumber::toggle})},
    };
    enum class Input { jump, menu };
    using Bindings = def::sdl::Actions<Input, 2>;
    const std::array buttons{
        ActionBinding{"Jump", SDL_SCANCODE_SPACE, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_BUTTON_INVALID, "jump"},
        ActionBinding{"Menu", SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_INVALID, "menu", false, true}};
    Configuration<Data, Bindings> config({}, {}, items, Bindings(buttons), controls);
    struct Host {
        std::optional<std::string_view> available(std::string_view id) const {
            return id == "fullscreen" ? "Unavailable fullscreen" : "";
        }
        void changed(std::string_view) {}
    } host;
    SystemMenu<Host, Data, Bindings> menu(host, config);
    using Sheet = decltype(menu)::Sheet;
    const auto key = [&](SDL_Scancode code) {
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN; e.key.scancode = code;
        menu.event(e);
        e.type = SDL_EVENT_KEY_UP; menu.event(e);
    };
    const auto press = [&](SDL_GamepadButton button, bool down) {
        SDL_Event e{};
        e.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
        e.gbutton.button = Uint8(button);
        return menu.event(e);
    };
    constexpr Box out{0, 0, 640, 360};
    menu.layout(out, out);
    check(!press(SDL_GAMEPAD_BUTTON_START, true) && !menu.paused());
    check(press(SDL_GAMEPAD_BUTTON_BACK, true) && menu.paused());
    check(!press(SDL_GAMEPAD_BUTTON_START, false) && press(SDL_GAMEPAD_BUTTON_BACK, false));
    config.bindings().unbind_button(1, 0);
    check(config.bindings().binding(1).button == SDL_GAMEPAD_BUTTON_BACK);
    menu.open(Sheet::settings);
    check(menu.page() == "picture" && menu.selected() == "fullscreen");
    key(SDL_SCANCODE_RETURN);
    check(!config.active().fullscreen);
    key(SDL_SCANCODE_TAB);
    check(menu.page() == "game" && menu.selected() == "a");
    const Box phone{0, 0, 2400, 1080};
    menu.layout(phone, {110, 0, 2180, 1080}, 16);
    menu.event({}, def::sdl::Pointer{def::sdl::Phase::move, 10, -1, -1, true});
    menu.open(Sheet::settings, "game");
    check(menu.bounds("f").h > 100);
    menu.layout(out, out);
    const auto first = menu.bounds("a");
    SDL_Event wheel{};
    wheel.type = SDL_EVENT_MOUSE_WHEEL; wheel.wheel.integer_y = -1;
    menu.event(wheel);
    check(menu.bounds("a") != first);
    wheel.wheel.integer_y = 1;
    menu.event(wheel);
    check(menu.bounds("a") == first);
    auto tap = [&](Box b) {
        const int x = b.x + b.w / 2, y = b.y + b.h / 2;
        menu.event({}, def::sdl::Pointer{def::sdl::Phase::down, 44, x, y, true});
        menu.event({}, def::sdl::Pointer{def::sdl::Phase::up, 44, x, y, true});
    };
    tap(menu.targets().back());
    check(menu.bounds("a") != first);
    key(SDL_SCANCODE_HOME);
    while (menu.selected() != "a") key(SDL_SCANCODE_DOWN);
    for (const auto& item : std::span(items).subspan(2)) {
        check(menu.selected() == item.field.key);
        key(SDL_SCANCODE_RETURN);
        check(item.field.get(config.active()) == 1);
        key(SDL_SCANCODE_DOWN);
    }
    key(SDL_SCANCODE_TAB); key(SDL_SCANCODE_TAB); key(SDL_SCANCODE_TAB);
    check(menu.page() == "touch" && menu.selected() == "touch_controls");
    key(SDL_SCANCODE_RETURN);
    check(config.active().touch == TouchControls::on);
    key(SDL_SCANCODE_DOWN);
    key(SDL_SCANCODE_RETURN);
    check(menu.sheet() == Sheet::touch);
    key(SDL_SCANCODE_ESCAPE);
    check(menu.page() == "touch" && menu.selected() == "touch_layout");
    const auto count = std::ranges::count(menu.draw(), std::string("Touch layout"), &UiDraw::label);
    check(count == 1);
    key(SDL_SCANCODE_TAB); key(SDL_SCANCODE_TAB); key(SDL_SCANCODE_TAB);
    check(menu.page() == "keys" && menu.selected() == "jump");
    key(SDL_SCANCODE_RETURN);
    check(menu.capturing() && menu.targets().size() == 2);
    tap({1, 1, 1, 1});
    check(menu.capturing());
    tap(menu.targets().back());
    check(!menu.capturing() && config.bindings().binding(0).key == SDL_SCANCODE_SPACE);
    key(SDL_SCANCODE_RETURN);
    tap(menu.targets().front());
    check(config.bindings().binding(0).key == SDL_SCANCODE_UNKNOWN && !menu.capturing());

    const auto empty = touch_layout({}, {}, controls);
    check(empty.size() == controls.size() + 1);
    menu.open(Sheet::closed);
    const auto old = config.layout()->anchors()[0];
    menu.layout({0, 0, 1600, 600}, {0, 0, 1600, 600}, 0, Box{400, 0, 800, 600});
    check(config.layout()->anchors()[0] != old);
    config.layout()->begin();
    config.layout()->set_opacity(60);
    config.layout()->finish(true);
    const auto chosen = config.layout()->anchors()[0];
    menu.layout({0, 0, 600, 1600}, {0, 0, 600, 1600});
    check(config.layout()->anchors()[0] == chosen);
}

void reset_layout() {
    const auto folder = std::filesystem::current_path() / "system-menu-reset";
    std::filesystem::create_directories(folder);
    const auto file = folder / "settings.json";
    std::filesystem::remove(file);
    constexpr Box landscape{0, 0, 1280, 720}, portrait{0, 0, 720, 1280};
    using Sheet = decltype(Game{}.menu)::Sheet;
    using Tool = decltype(Game{}.menu)::Tool;
    Game game(folder);
    game.config.load();
    auto& menu = game.menu;
    menu.layout(landscape, landscape, 0, Box{180, 0, 920, 720});
    const auto stock = menu.control_bounds("jump");
    menu.open(Sheet::touch);
    menu.edit(Tool::mirror);
    menu.edit(Tool::apply);
    check(!game.touch.automatic() && menu.control_bounds("jump") != stock);
    check(def::read_text_file(file, def::kSettingsMaxBytes).text.find("touch_layout") != std::string::npos);
    menu.open(Sheet::touch);
    menu.edit(Tool::reset_all);
    menu.edit(Tool::cancel);
    check(!game.touch.automatic());
    menu.open(Sheet::touch);
    menu.edit(Tool::reset_all);
    menu.edit(Tool::apply);
    check(game.touch.automatic() && menu.control_bounds("jump") == stock);
    check(def::read_text_file(file, def::kSettingsMaxBytes).text.find("touch_layout") == std::string::npos);
    menu.layout(portrait, portrait);
    Game restarted(folder);
    restarted.config.load();
    restarted.menu.layout(portrait, portrait);
    check(restarted.touch.automatic() && restarted.menu.control_bounds("jump") == menu.control_bounds("jump"));
    menu.open(Sheet::touch);
    check(game.touch.resize(0, 80));
    menu.edit(Tool::apply);
    check(!game.touch.automatic());
    menu.open(Sheet::touch);
    menu.event({}, def::sdl::Pointer{def::sdl::Phase::down, 40,
        menu.control_bounds("jump").x + menu.control_bounds("jump").w / 2,
        menu.control_bounds("jump").y + menu.control_bounds("jump").h / 2, true});
    menu.event({}, def::sdl::Pointer{def::sdl::Phase::cancel, 40, 0, 0, true});
    menu.edit(Tool::reset);
    menu.edit(Tool::apply);
    check(game.touch.automatic());
    menu.open(Sheet::touch);
    menu.edit(Tool::opacity_down);
    menu.edit(Tool::apply);
    menu.open(Sheet::touch);
    SDL_Event e{};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.scancode = SDL_SCANCODE_TAB;
    menu.event(e);
    menu.edit(Tool::reset);
    menu.edit(Tool::apply);
    check(!game.touch.automatic());
    menu.open(Sheet::touch);
    menu.edit(Tool::opacity_up);
    menu.edit(Tool::apply);
    check(game.touch.automatic());
}

void stacked_rows() {
    Menu menu;
    menu.pages({{"Picture", {
        {MenuRowKind::value, "A setting with a long name", "One of the longer choices", {}, {}, 1, {}, 0, "long"},
        {MenuRowKind::value, "Scaling", "Fit", {}, {}, 1, {}, 0, "scale"}}}});
    menu.open();
    const MenuStyle style{.max_width = 250};
    const auto check_rows = [&](Box screen, bool stacked) {
        menu.layout(screen, style);
        const auto drawing = menu.draw("Settings");
        menu_shots::geometry(menu.targets(), drawing, "stacked rows", {});
        const auto label = std::ranges::find(drawing, "Scaling", &UiDraw::label);
        const auto value = std::ranges::find(drawing, "< Fit >", &UiDraw::label);
        check(label != drawing.end() && value != drawing.end());
        check(stacked ? label->bounds.y < value->bounds.y : label->bounds.y == value->bounds.y);
    };
    check_rows({0, 0, 400, 360}, true);
    check_rows({0, 0, 680, 360}, false);
}

void examples(const std::filesystem::path& folder) {
    for (const auto& [output, safe, density] : menu_shots::screens) {
        Game game;
        std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface(
            SDL_CreateSurface(1, 1, SDL_PIXELFORMAT_XRGB8888), SDL_DestroySurface);
        std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
            SDL_CreateSoftwareRenderer(surface.get()), SDL_DestroyRenderer);
        Overlay painter(renderer.get());
        const auto type = output.w == 640 ? UiFont{} : painter.font_metrics();
        game.menu.layout(output, safe, density, def::fit(output, 4, 3), type);
        menu_shots::sheets(game.menu, "jump", density > 0, type, [&](auto sheet, auto commands) {
            if (folder.empty()) return;
            const auto name = "example-" + std::to_string(output.w) + "x" + std::to_string(output.h) + "-" + std::string(sheet) + ".png";
            if (output.w == 640) menu_shots::bitmap(folder / name, output, commands);
            else menu_shots::ttf(folder / name, output, output, commands);
        });
    }
}
// A finger on a control of the configuration's layout reaches the game's action.
void touch_reaches_actions() {
    Game game;
    constexpr Box out{0, 0, 800, 600};
    game.menu.layout(out, out);
    const std::array<Keys::Control, 1> routes{Action::jump};
    const auto finger = [&](def::sdl::Phase phase, std::string_view id) {
        const auto b = game.menu.control_bounds(id);
        game.keys.pointer({phase, 1, b.x + b.w / 2, b.y + b.h / 2, true}, game.touch, routes);
    };
    finger(def::sdl::Phase::down, "jump");
    check(game.keys.held(Action::jump));
    finger(def::sdl::Phase::up, "jump");
    check(!game.keys.held(Action::jump));
    finger(def::sdl::Phase::down, menu_control); // drawn by the engine, no route of the game
    check(!game.keys.held(Action::jump));
}

void tablet_regressions() {
    Game game;
    auto& menu = game.menu;
    using Sheet = decltype(game.menu)::Sheet;
    constexpr Box out{0, 0, 1920, 1200};
    menu.layout(out, out, 8.8);
    const auto key = [&](SDL_Scancode code, Uint32 type = SDL_EVENT_KEY_DOWN, bool repeat = false) {
        SDL_Event e{};
        e.type = type; e.key.scancode = code; e.key.repeat = repeat;
        return menu.event(e);
    };
    const auto finger = [&](Box box, Uint32 type) {
        SDL_Event e{};
        e.type = type; e.tfinger.fingerID = 33;
        e.tfinger.x = float(box.x + box.w / 2) / out.w;
        e.tfinger.y = float(box.y + box.h / 2) / out.h;
        return menu.event(e);
    };
    const auto tap = [&](Box box) {
        check(box.w > 0 && finger(box, SDL_EVENT_FINGER_DOWN));
        check(finger(box, SDL_EVENT_FINGER_UP));
    };
    const auto label = [&](std::string_view text) {
        const auto drawings = menu.draw();
        const auto item = std::ranges::find(drawings, text, &UiDraw::label);
        return item == drawings.end() ? Box{} : item->bounds;
    };
    const auto panel = [&] {
        const auto drawings = menu.draw();
        const auto item = std::ranges::find(drawings, UiDraw::Surface::panel, &UiDraw::surface);
        check(item != drawings.end());
        return item->bounds;
    };

    check(!menu.menu_control_visible());
    check(!finger({500, 300, 10, 10}, SDL_EVENT_FINGER_DOWN) && menu.controls_shown());
    check(menu.menu_control_visible() && menu.draw().size() == 4);
    tap(menu.control_bounds(menu_control));
    check(menu.sheet() == Sheet::pause && !menu.menu_control_visible());
    check(key(SDL_SCANCODE_AC_BACK) && key(SDL_SCANCODE_AC_BACK, SDL_EVENT_KEY_UP) && !menu.paused());
    check(!key(SDL_SCANCODE_AC_BACK, SDL_EVENT_KEY_DOWN, true) && !menu.paused());
    check(key(SDL_SCANCODE_AC_BACK) && menu.sheet() == Sheet::pause);
    tap(menu.bounds("settings"));
    check(key(SDL_SCANCODE_AC_BACK) && menu.sheet() == Sheet::pause && menu.selected() == "settings");
    check(key(SDL_SCANCODE_AC_BACK, SDL_EVENT_KEY_UP));

    game.disable_volume = true;
    tap(menu.bounds("settings"));
    const auto frame = panel(), close = label("Close"), picture = label("Picture"), sound = label("Sound"), keys = label("Keys");
    tap(keys);
    check(menu.page() == "keys" && panel() == frame && label("Close") == close && label("Picture") == picture);
    tap(sound);
    check(menu.page() == "sound" && menu.selected() == "mute" && panel() == frame && label("Close") == close);
    key(SDL_SCANCODE_UP);
    check(menu.selected() == "volume" && label("Audio unavailable").w > 0);
    game.hide_volume = game.hide_hard = true;
    menu.layout(out, out, 8.8);
    check(menu.selected() == "mute" && label("Game").w == 0 && label("Keys") == keys && panel() == frame);
    game.hide_volume = game.hide_hard = false;
    menu.layout(out, out, 8.8);
    check(label("Game").w > 0 && label("Keys") == keys && panel() == frame);
    tap(close);
    check(menu.sheet() == Sheet::pause);
    menu.open(Sheet::closed);

    const auto corner = menu.control_bounds(menu_control);
    menu.layout(out, out, 8.8);
    for (const auto device : {SDL_EVENT_KEY_DOWN, SDL_EVENT_GAMEPAD_BUTTON_DOWN,
                             SDL_EVENT_GAMEPAD_AXIS_MOTION, SDL_EVENT_MOUSE_MOTION, SDL_EVENT_MOUSE_WHEEL}) {
        check(!finger({500, 300, 10, 10}, SDL_EVENT_FINGER_DOWN) && menu.menu_control_visible());
        SDL_Event e{};
        e.type = SDL_EVENT_MOUSE_MOTION; e.motion.which = SDL_TOUCH_MOUSEID;
        check(!menu.event(e) && menu.menu_control_visible());
        e = {}; e.type = device;
        if (device == SDL_EVENT_KEY_DOWN) e.key.scancode = SDL_SCANCODE_SPACE;
        if (device == SDL_EVENT_GAMEPAD_BUTTON_DOWN) e.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
        if (device == SDL_EVENT_GAMEPAD_AXIS_MOTION) e.gaxis.value = 23000;
        check(!menu.event(e) && !menu.menu_control_visible() && menu.draw().empty());
    }
    tap(corner); // A first touch can hit Menu even before the first frame draws it.
    check(menu.sheet() == Sheet::pause);
    menu.open(Sheet::closed);
    menu.layout(out, out, 8.8, {}, {}, true);
    menu.open(Sheet::settings);
    check(menu.page() == "sound" && label("Picture").w == 0 && menu.bounds("fullscreen").w == 0);
    check(!game.settings.fullscreen);
}

void touch_default_on_restart() {
    struct Options { TouchControls touch{}; };
    constexpr std::array items{standard_field<Standard::touch_controls, &Options::touch, Options>()};
    const auto file = std::filesystem::current_path() / "system-menu-configuration" / "touch-default.json";
    std::filesystem::remove(file);
    Configuration config(file, Options{}, std::span<const MenuField<Options>>(items), defaults(), controls);
    config.load();
    check(config.active().touch == TouchControls::automatic);
    struct Host {
        std::optional<std::string_view> available(std::string_view) const { return ""; }
        void changed(std::string_view) {}
    } host;
    SystemMenu menu(host, config);
    constexpr Box out{0, 0, 800, 600};
    menu.layout(out, out, 0);
    menu.open(decltype(menu)::Sheet::settings);
    check(menu.page() == "keys");
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.scancode = SDL_SCANCODE_PAGEUP;
    check(menu.event(event) && menu.selected() == "touch_controls");
    event.key.scancode = SDL_SCANCODE_RETURN;
    check(menu.event(event) && config.active().touch == TouchControls::on && menu.controls_shown());
    check(menu.event(event) && config.active().touch == TouchControls::off);
    menu.open(decltype(menu)::Sheet::closed);
    menu.layout(out, out, 0);
    event.type = SDL_EVENT_FINGER_DOWN;
    event.tfinger.x = event.tfinger.y = .5f;
    check(!menu.event(event) && menu.menu_control_visible() && config.active().touch == TouchControls::off &&
          !menu.controls_shown());
    Configuration restarted(file, Options{}, std::span<const MenuField<Options>>(items), defaults());
    restarted.load();
    check(restarted.active().touch == TouchControls::off);
    std::ofstream(file) << "{\"touch_controls\": false}";
    Configuration previous(file, Options{}, std::span<const MenuField<Options>>(items), defaults());
    previous.load();
    check(previous.active().touch == TouchControls::automatic && previous.warnings().size() == 1);
}

void final_menu_contract() {
    using Single = Actions<Action, 1, 1, 1>;
    using Config = Configuration<Values, Single>;
    struct Host {
        std::optional<std::string_view> available(std::string_view) const { return ""; }
        void changed(std::string_view) {}
        bool reserved(SDL_Scancode key) const { return key == SDL_SCANCODE_K; }
        bool reserved(SDL_GamepadButton button) const { return button == SDL_GAMEPAD_BUTTON_WEST; }
    } host;
    constexpr std::array binding{ActionBinding{"Jump", SDL_SCANCODE_SPACE, SDL_SCANCODE_G,
        SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_NORTH, "jump"}};
    constexpr std::array items{
        standard_field<Standard::fullscreen, &Values::fullscreen, Values>(),
        MenuField<Values>{Standard::custom, SettingField<Values>::member<&Values::hard>(
            "mix", "Full music mix", {SettingNumber::toggle}), SettingsPage::sound},
    };
    const auto file = std::filesystem::current_path() / "system-menu-configuration" / "reserved.json";
    {
        std::ofstream out(file);
        out << "{\"bindings\":{\"jump\":{\"key\":" << int(SDL_SCANCODE_K)
            << ",\"pad\":" << int(SDL_GAMEPAD_BUTTON_WEST) << "}}}";
    }
    Config disk(file, {}, items, Single(binding));
    disk.load([&](auto code) { return reserved_input(host, code); });
    check(disk.warnings().size() == 1 && disk.bindings().binding(0).key == SDL_SCANCODE_SPACE &&
          disk.bindings().binding(0).button == SDL_GAMEPAD_BUTTON_SOUTH);
    check(disk.bindings().binding(0).alternate == SDL_SCANCODE_UNKNOWN &&
          disk.bindings().binding(0).alternate_button == SDL_GAMEPAD_BUTTON_INVALID);
    Config config({}, {}, items, Single(binding), controls);
    SystemMenu menu(host, config);
    using Sheet = decltype(menu)::Sheet;
    const auto key = [&](SDL_Scancode code, Uint16 mods = 0, bool repeat = false) {
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.scancode = code;
        e.key.mod = mods;
        e.key.repeat = repeat;
        return menu.event(e);
    };
    constexpr Box out{0, 0, 1280, 720};
    menu.open(Sheet::settings, "gamepad"); // A game opens this from its own event, with no window yet.
    check(menu.draw().empty());
    menu.layout(out, out);
    check(menu.page() == "gamepad" && menu.selected() == "jump");
    check(std::ranges::count(menu.draw(), std::string("Secondary"), &UiDraw::label) == 0);
    check(key(SDL_SCANCODE_RETURN) && menu.capturing());
    SDL_Event e{};
    e.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    e.gbutton.button = SDL_GAMEPAD_BUTTON_WEST;
    e.gbutton.which = 2;
    check(menu.event(e) && menu.capturing());
    e.type = SDL_EVENT_GAMEPAD_REMOVED;
    e.gdevice.which = 2;
    check(!menu.event(e) && !menu.capturing());
    e = {};
    e.type = SDL_EVENT_KEY_UP;
    e.key.scancode = SDL_SCANCODE_RETURN;
    check(menu.event(e));
    check(key(SDL_SCANCODE_ESCAPE) && !menu.paused());
    check(key(SDL_SCANCODE_F11) && config.active().fullscreen);
    check(key(SDL_SCANCODE_F11, 0, true) && config.active().fullscreen);
    check(!key(SDL_SCANCODE_RETURN));
    check(!key(SDL_SCANCODE_RETURN, SDL_KMOD_ALT, true) && config.active().fullscreen);
    menu.open(Sheet::settings, "sound");
    check(menu.selected() == "mix");
    check(key(SDL_SCANCODE_RETURN, SDL_KMOD_ALT) && !config.active().fullscreen && menu.selected() == "mix");
    check(key(SDL_SCANCODE_RETURN) && config.active().hard && config.save_problem().empty());
    menu.open(Sheet::settings, "keys");
    check(key(SDL_SCANCODE_RETURN) && menu.capturing());
    check(key(SDL_SCANCODE_K) && menu.capturing() && config.bindings().binding(0).key == SDL_SCANCODE_SPACE);
    menu.open(Sheet::closed);
    menu.open(Sheet::touch);
    check(!menu.event({}, def::sdl::Pointer{def::sdl::Phase::up, 8, 0, 0, true}));
    check(key(SDL_SCANCODE_ESCAPE) && !menu.paused());
    config.layout()->begin();
    config.layout()->set_opacity(20);
    config.layout()->finish(true);
    check(!menu.event({}, def::sdl::Pointer{def::sdl::Phase::move, 1, 0, 0, true}));
    check(menu.draw().front().argb >> 24 == 102 && menu.menu_control_visible());
    check(key(SDL_SCANCODE_AC_BACK) && menu.paused());
    check(key(SDL_SCANCODE_AC_BACK) && menu.menu_control_visible());

    menu.open();
    const auto axis = [&](SDL_JoystickID pad, SDL_GamepadAxis channel, Sint16 value) {
        SDL_Event stick{};
        stick.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
        stick.gaxis.which = pad;
        stick.gaxis.axis = Uint8(channel);
        stick.gaxis.value = value;
        return menu.event(stick);
    };
    check(axis(1, SDL_GAMEPAD_AXIS_LEFTY, 22000) && menu.selected() == "settings");
    check(!axis(2, SDL_GAMEPAD_AXIS_LEFTY, -24000) && menu.selected() == "settings");
    check(axis(1, SDL_GAMEPAD_AXIS_LEFTY, 0));
    check(axis(2, SDL_GAMEPAD_AXIS_LEFTY, -24000) && menu.selected() == "resume");
    const auto resume = menu.bounds("resume");
    const auto press = [&](def::sdl::Phase phase, Uint64 id) {
        return menu.event({}, def::sdl::Pointer{phase, id, resume.x + resume.w / 2, resume.y + resume.h / 2, true});
    };
    check(press(def::sdl::Phase::down, 1));
    check(!press(def::sdl::Phase::up, 2) && menu.paused());
    check(press(def::sdl::Phase::up, 1) && !menu.paused());

    using Empty = Actions<Action, 0>;
    Configuration empty({}, Values{}, std::span<const MenuField<Values>>{}, Empty(std::array<ActionBinding, 0>{}));
    SystemMenu spare(host, empty);
    spare.layout(out, out);
    spare.event({}, def::sdl::Pointer{def::sdl::Phase::move, 4, 0, 0, true});
    check(spare.menu_control_visible() && spare.control_bounds(menu_control).w > 0);
    check(!spare.controls_shown());
    spare.open(decltype(spare)::Sheet::settings, "keys");
    check(spare.page().empty() && spare.selected().empty());
}

void control_painter() {
    struct Host {
        std::optional<std::string_view> available(std::string_view) const { return ""; }
        void changed(std::string_view) {}
    } host;
    constexpr std::array art{
        TouchControl{"thrust", "Thrust", false, .18f},
        TouchControl{"use", "Use"},
        TouchControl{"pause", "Pause", false, .10f, TouchShape::round, false, TouchLayout::Anchor{false, false, 780, 95, 80}},
        TouchControl{"stick", "", true, .22f, TouchShape::round, true},
    };
    Configuration config({}, Values{}, std::span<const MenuField<Values>>(fields), defaults(), art);
    SystemMenu menu(host, config);
    constexpr Box out{0, 0, 2400, 1080};
    menu.layout(out, {110, 0, 2180, 1080}, 16);
    std::vector<UiDraw> free, held;
    menu.paint_control(free, 0);
    menu.paint_control(held, 0, true);
    menu.paint_control(free, 1);
    menu.paint_control(free, 2);
    check(free[0].argb != held[0].argb && free[1].text_pixels == 32 && free[3].text_pixels == 32);
    check(free[5].text_pixels < 32 && free[5].text_pixels % 8 == 0);
    for (const auto& screen : menu_shots::screens) {
        menu.layout(screen.output, screen.safe, screen.density, fit_frame(screen.output, 320, 200, 5. / 6));
        free.clear();
        menu.paint_control(free, 0);
        menu.paint_control(free, 1);
        check(free[1].text_pixels == free[3].text_pixels);
    }
    menu.layout(out, out, 20);
    held.clear();
    menu.paint_control(held, 1, true);
    check(held[1].text_pixels == 40);
    std::vector<UiDraw> stick;
    menu.paint_control(stick, 3, false, touch::StickView{false, 0, 0, 0, 0, 0, false});
    check(!stick.empty() && stick.front().bounds.w >= menu.control_bounds("stick").w);
}

void trigger_capture() {
    const auto file = std::filesystem::current_path() / "system-menu-configuration" / "triggers.json";
    std::filesystem::create_directories(file.parent_path());
    std::filesystem::remove(file);
    struct Host {
        std::optional<std::string_view> available(std::string_view) const { return ""; }
        void changed(std::string_view) {}
    } host;
    Configuration<Values, Keys> config(file, {}, fields, defaults());
    SystemMenu menu(host, config);
    using Sheet = decltype(menu)::Sheet;
    constexpr Box area{0, 0, 1280, 720};
    menu.layout(area, area);
    menu.open(Sheet::settings, "gamepad");
    const auto start = [&] {
        SDL_Event enter{};
        enter.type = SDL_EVENT_KEY_DOWN;
        enter.key.scancode = SDL_SCANCODE_RETURN;
        menu.event(enter);
        enter.type = SDL_EVENT_KEY_UP;
        menu.event(enter);
        check(menu.capturing());
    };
    const auto axis = [&](SDL_JoystickID device, SDL_GamepadAxis channel, Sint16 value) {
        SDL_Event e{};
        e.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
        e.gaxis.which = device; e.gaxis.axis = Uint8(channel); e.gaxis.value = value;
        return menu.event(e);
    };
    start();
    axis(1, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 15000);
    check(menu.capturing());
    check(axis(1, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 22000) && !menu.capturing());
    start();
    axis(1, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 14000);
    axis(1, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 21000);
    check(menu.capturing());
    check(axis(2, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 21000) && !menu.capturing());
    SDL_Event removed{};
    removed.type = SDL_EVENT_GAMEPAD_REMOVED;
    removed.gdevice.which = 2;
    menu.event(removed);
    start();
    check(axis(2, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 21000) && !menu.capturing());
    SDL_Event focus{};
    focus.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    menu.event(focus);
    start();
    check(axis(1, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 22000) && !menu.capturing());
    menu.pad_style(SDL_GAMEPAD_TYPE_PS5);
    menu.layout(area, area);
    check(std::ranges::any_of(menu.draw(), [](const UiDraw& d) { return d.label == "L2"; }));
    menu.pad_style(SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO);
    menu.layout(area, area);
    check(std::ranges::any_of(menu.draw(), [](const UiDraw& d) { return d.label == "ZL"; }));
    Configuration<Values, Keys> restored(file, {}, fields, defaults());
    restored.load();
    check(restored.warnings().empty() && restored.bindings().lookup(left_trigger_button) == Action::jump);
    std::filesystem::remove(file);
}

void stock_places() {
    using Shape = TouchShape;
    using Anchor = TouchLayout::Anchor;
    constexpr std::array corners{Anchor{false, false, 300, 300}, Anchor{false, false, 450, 450}};
    constexpr std::array corner_radii{.10f, .10f};
    constexpr Box square{0, 0, 500, 500};
    TouchLayout round(corners, corner_radii, 70);
    round.project(square);
    check(round.screen(0) == Box{100, 100, 100, 100} && round.screen(1) == Box{175, 175, 100, 100});
    check(menu_shots::intersects(round.screen(0), round.screen(1)));
    constexpr std::array boxes{Shape::box, Shape::box};
    TouchLayout boxed(corners, corner_radii, 70, {}, false, boxes);
    boxed.project(square);
    check(!menu_shots::intersects(boxed.screen(0), boxed.screen(1)));
    // Stock declarations from each game's host, with the same picture aspect.
    constexpr std::array aladdin{
        TouchControl{"a", "A", false, .16f, Shape::round, false, Anchor{true, true, 85, 410}},
        TouchControl{"b", "B", false, .21f, Shape::round, false, Anchor{true, true, 420, 225}},
        TouchControl{"c", "C", false, .23f, Shape::round, false, Anchor{true, true, 150, 190}},
        TouchControl{"start", "Start", false, .146f, Shape::round, false, Anchor{true, false, 130, 225}},
        TouchControl{"move", "Move", true, .30f, Shape::round, true, Anchor{false, true, 260, 180}},
    };
    constexpr std::array pre2{
        TouchControl{"jump", "Jump", false, .22f, Shape::round, false, Anchor{true, true, 200, 250}},
        TouchControl{"bash", "Bash", false, .22f, Shape::round, false, Anchor{true, true, 470, 330}},
        TouchControl{"bash_up", "Bash up", false, .17f, Shape::round, false, Anchor{true, true, 230, 520}},
        TouchControl{"look", "Look", false, .14f, Shape::round, false, Anchor{true, true, 160, 760}},
        TouchControl{"pause", "Pause", false, .12f, Shape::round, false, Anchor{false, false, 260, 100, 100, true}},
        TouchControl{menu_control, "Menu", false, .12f, Shape::round, false, Anchor{false, false, 100, 100}},
        TouchControl{"stick", "Stick", true, .30f, Shape::round, true, Anchor{false, true, 300, 280}},
    };
    constexpr std::array rayman{
        TouchControl{"move", "Move", true, .28f, Shape::round, true},
        TouchControl{"jump", "Jump", false, .21f}, TouchControl{"fist", "Fist"},
        TouchControl{"action", "Action", false, .15f, Shape::round, false, Anchor{true, true, 90, 500}},
        TouchControl{"confirm", "OK", false, .15f, Shape::round, false, Anchor{true, true, 550, 150}},
        TouchControl{"back", "Back", false, .125f, Shape::round, true},
        TouchControl{"pause", "Pause", false, .10f, Shape::round, false, Anchor{false, false, 780, 95, 80}},
        TouchControl{menu_control, "Menu", false, .125f, Shape::box, false, Anchor{false, false, 1050, 75}},
    };
    constexpr std::array empires{
        TouchControl{"move", "Move", true, .17f, Shape::round, true, Anchor{false, true, 87, 300}},
        TouchControl{"use", "Use", false, .15f, Shape::round, false, Anchor{true, true, 96, 300}},
        TouchControl{"jump", "Jump", false, .15f, Shape::round, false, Anchor{true, true, 96, 470}},
    };
    const auto overlap = [](Box a, Shape sa, Box b, Shape sb) {
        if (sa == Shape::box && sb == Shape::box) return menu_shots::intersects(a, b);
        if (sa == Shape::box) { std::swap(a, b); std::swap(sa, sb); }
        const auto ac = touch::circle_in(a), bc = touch::circle_in(b);
        const float x = sb == Shape::round ? bc.x : std::clamp(ac.x, float(b.x), float(b.x + b.w));
        const float y = sb == Shape::round ? bc.y : std::clamp(ac.y, float(b.y), float(b.y + b.h));
        return std::hypot(ac.x - x, ac.y - y) < ac.radius + (sb == Shape::round ? bc.radius : 0);
    };
    const struct { const char* name; std::span<const TouchControl> controls; double aspect; } games[]{
        {"Aladdin", aladdin, 320. / 224}, {"Prehistorik 2", pre2, 4. / 3},
        {"Rayman", rayman, 0}, {"Empires", empires, 1.6},
    };
    for (const auto& game : games) for (const auto& shape : std::span(menu_shots::screens).first<4>()) {
        const auto output = shape.output;
        // Rayman's default fit mode widens a 320x200 picture in pairs of columns.
        const int rayman_pad = std::clamp(int(100. * output.w / output.h - 160 + .5), 0, 160);
        const auto picture = game.aspect > 0 ? fit(output, int(std::lround(1000 * game.aspect)), 1000)
                                             : fit(output, 320 + 2 * rayman_pad, 200);
        auto layout = touch_layout(shape.safe, picture, game.controls);
        layout.project(shape.safe);
        std::vector<Box> wanted;
        for (std::size_t i = 0; i < layout.size(); ++i) {
            const float radius = (i < game.controls.size() ? game.controls[i].diameter : .125f) / 2;
            TouchLayout alone(layout.anchors().subspan(i, 1), std::span(&radius, 1), 70);
            alone.project(shape.safe);
            wanted.push_back(alone.screen(0));
        }
        bool separated = true;
        for (std::size_t i = 0; i < layout.size(); ++i)
            for (std::size_t j = 0; j < i; ++j) {
                separated &= !overlap(wanted[i], layout.shape(i), wanted[j], layout.shape(j));
                check(!overlap(layout.screen(i), layout.shape(i), layout.screen(j), layout.shape(j)));
            }
        std::cout << game.name << ' ' << shape.output.w << 'x' << shape.output.h << ':';
        bool moved = false;
        for (std::size_t i = 0; i < layout.size(); ++i) if (wanted[i] != layout.screen(i)) {
            check(!separated);
            moved = true;
            std::cout << ' ' << (i < game.controls.size() ? game.controls[i].id : menu_control);
        }
        std::cout << (moved ? " moved\n" : " stock unchanged\n");
    }
}

void thumb_sizes() {
    struct GameSizes { const char* game; std::vector<float> left, right; };
    const GameSizes games[]{
        {"Vlak", {.25f}, {.15f, .15f, .15f}},
        {"Prehistorik 2", {.30f}, {.22f, .22f, .17f, .14f, .12f}},
        {"Overkill", {.17f}, {.17f, .14f}},
        {"Dave", {.25f}, {.21f, .15f, .15f}},
        {"UGH!", {.28f}, {.18f, .15f}},
        {"DuckTales", {.283f}, {.217f}},
        {"Ancient Empires", {.17f}, {.15f, .15f}},
        {"Aladdin", {.30f}, {.16f, .21f, .23f, .146f}},
        {"Rayman", {.28f, .125f}, {.21f, .15f, .15f, .15f, .10f}},
    };
    constexpr Box safe{110, 0, 2180, 1080}, picture{248, 0, 1904, 1080};
    std::cout << "Automatic controls at 2400x1080, 16 px/mm. Placed/wanted px [mm]\n";
    for (const auto& game : games) {
        std::cout << game.game;
        for (bool left : {true, false}) {
            std::cout << (left ? " | left" : " | right");
            const auto& wanted = left ? game.left : game.right;
            const auto placed = touch::thumb_controls(safe, picture, wanted, left);
            for (std::size_t i = 0; i < wanted.size(); ++i) {
                const int diameter = int(std::lround(safe.h * wanted[i]));
                check(placed[i].w + 1 >= .7 * diameter && safe.contains(placed[i].x, placed[i].y));
                std::cout << ' ' << placed[i].w << '/' << diameter << " [" << placed[i].w / 16. << ']';
            }
        }
        std::cout << '\n';
    }
}
} // namespace

int main(int argc, char** argv) try {
    check(!review_regressions());
    release_and_save();
    reserved_bindings_on_disk();
    failed_replacement_keeps_unreadable_settings();
    seven_phone_rows();
    check(!reported_faults());
    run(0); run(1); run(3); run(-1);
    painters();
    configuration_files();
    navigation_details();
    touch_reaches_actions();
    reset_layout();
    stacked_rows();
    tablet_regressions();
    touch_default_on_restart();
    final_menu_contract();
    control_painter();
    trigger_capture();
    stock_places();
    thumb_sizes();
    const auto folder = argc > 1 ? std::filesystem::path(argv[1]) : std::filesystem::path{};
    if (!folder.empty()) std::filesystem::create_directories(folder);
    examples(folder);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
