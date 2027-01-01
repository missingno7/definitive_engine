# System menu

Declare live values once with `standard_field` and `MenuField`. Use
`Standard::hidden` for a file and command-line item without a menu row.
Standard fields supply the same labels, help and stops in every game.

`Configuration` owns values, bindings and layout. Load before applying command-line
overrides. The menu saves player edits to `settings.json`. It ignores unknown
members and reports invalid values. A file that cannot be parsed moves aside
when the player saves next.

~~~cpp
using namespace def;
using namespace def::sdl;
enum class Action { jump };
struct Values { bool fullscreen{}, hard{}; int volume = 50; };
using Keys = Actions<Action, 1>;
constexpr std::array items{
    standard_field<Standard::fullscreen, &Values::fullscreen, Values>(),
    standard_field<Standard::volume, &Values::volume, Values>(),
    MenuField<Values>{Standard::custom, SettingField<Values>::member<&Values::hard>(
        "hard", "Hard mode", {SettingNumber::toggle})},
};
constexpr std::array controls{TouchControl{"jump", "Jump"}};

struct Game {
    bool quit{};
    Configuration<Values, Keys> settings;
    SystemMenu<Game, Values, Keys> menu{*this, settings};

    explicit Game(std::filesystem::path folder)
        : settings(folder / "settings.json", {}, items, Keys{std::array{ActionBinding{
              "Jump", SDL_SCANCODE_SPACE, SDL_SCANCODE_UNKNOWN,
              SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_INVALID, "jump"}}}, controls) {
        settings.load();
    }

    std::optional<std::string_view> available(std::string_view) const { return ""; }
    void changed(std::string_view id) { if (id == "quit") quit = true; }
};
~~~

See the compiled example in [the SDL menu test](../tests/sdl_system_menu.cpp).
Return an empty string from `available` for enabled, a reason for disabled, or
`nullopt` for hidden. Apply effects in `changed`. Declare native pause actions by ID
and label.
Declare the standard Fullscreen field normally. The engine hides its row on
fixed displays. Hide game-specific window settings in `available` on those platforms.

Call `layout` before input and when the output, safe area or game picture changes.
Pass real SDL events to `event` before game input. Give it converted pointer
positions if the window draws at a different scale. Supply the host's monotonic
SDL time to `repeat` and use `paused()` at the simulation and audio cuts.
Keep game actions at their current read points.
Let a game-owned dialog handle Android Back (`SDL_SCANCODE_AC_BACK`) first.
Otherwise pass it to the menu. It opens Pause or goes back one menu level.

Render `draw()` with `Overlay::paint` or `Canvas8::paint`. Use the default control
painter in play or provide `paint_control` and call the same method in play.
Controls take automatic positions or an optional corner anchor. The engine
supplies Menu. Pass only whether the game's own controls are shown to `layout`.
Paint `draw()` even when those controls are off. While the menu is closed, the
engine shows Menu on touch devices or when a finger was the last input.
On a PC without a touchscreen, keyboard, mouse or gamepad input hides it. Keep the player's touch
controls setting unchanged on finger input.
Back keeps the editor draft and Cancel discards it. Reset all
restores automatic placement and removes the saved layout when the draft is kept.
Pass `Overlay::font_metrics()` when laying out a menu painted by SDL_ttf.

