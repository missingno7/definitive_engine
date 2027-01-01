# System menu

Use [sdl_system_menu.hpp](../include/definitive/sdl_system_menu.hpp) for input and
draw commands, [sdl_configuration.hpp](../include/definitive/sdl_configuration.hpp)
for declarations and saving, [sdl_actions.hpp](../include/definitive/sdl_actions.hpp)
for actions, and [touch_layout.hpp](../include/definitive/touch_layout.hpp) for controls.

Declare live values once with `standard_field` and `MenuField`. Custom rows may
name a `SettingsPage` after the field. Game is the default. Use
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
struct Values { bool fullscreen{}, hard{}; int volume = 50; TouchControls touch{}; };
using Keys = Actions<Action, 1>;
constexpr std::array items{
    standard_field<Standard::fullscreen, &Values::fullscreen, Values>(),
    standard_field<Standard::volume, &Values::volume, Values>(),
    standard_field<Standard::touch_controls, &Values::touch, Values>(),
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
    void changed(std::string_view id) {
        if (id == "quit") quit = true;
        // Apply settings.active().fullscreen to the window when id is "fullscreen".
    }
};
~~~

The runnable [jumping game](../examples/menu_game/main.cpp) covers these parts of a program.

- The SDL window, safe area and pointer conversion.
- Raw events, gamepad registration and action sampling.
- The pause hook, audio cut and fixed simulation clock.

Return an empty string from `available` for enabled, a reason for disabled, or
`nullopt` for hidden. Apply effects in `changed`. Declare native pause actions by ID
and label. Resume, Settings and Close stay available. Configuration rejects
duplicate or reserved IDs when it is constructed. A touch control may share
its action ID.
Declare the standard Fullscreen field to get F11 and Alt+Enter in play and in
the menu outside binding capture. Apply the window change in
`changed("fullscreen")` and restore the active value if the window refuses it.
The engine saves the value that remains after the hook. Failed writes are retried
on the next edit, on close and when Configuration is destroyed. The engine hides
the row and leaves the hotkeys to the game on fixed displays. Hide game-specific
window rows in `available` on those platforms.

`Actions<Action, count, key_slots, pad_slots>` defaults to two slots for each
device. One slot removes the secondary column. Custom bindings can declare
`key_slots` and `pad_slots` as constants. Supply optional host overloads
`reserved(SDL_Scancode)` and `reserved(SDL_GamepadButton)` for capture. Pass the
same rule at load, for example `settings.load([this](auto code) {
return reserved_input(*this, code); });`.

Use `left_trigger_button` and `right_trigger_button` in the same binding slots as
other pad buttons. Feed raw SDL axis events to `Actions::event(event, slot)`.
Ordered games can use `Actions::lookup(event, slot)` for the controller press
instead. Both take raw releases, focus loss and device removal to clear the
trigger. Games that already receive `PadControl` can match bindings with
`pad_button`. The menu labels triggers for the pad in use.

Call `layout(output, safe, pixels_per_mm, picture, font)` before pointer input and
when the output, safe area or picture changes. The last three arguments are optional.
Pass real SDL events to `event` before game input. Give it converted pointer
positions if the window draws at a different scale. Supply the host's monotonic
SDL time to `repeat`. Implement `paused(bool)` for the audio and simulation cuts
on any menu transition. Implement `release_controls()` to clear game-owned touch
contacts and pending touch actions. The menu calls it when controls disappear,
the menu opens, geometry changes, or the window loses focus or suspends. It
also calls the binding table's `cancel_pointers()` when provided.
Keep game actions at their current read points and use `paused()` to gate simulation.
Let a game-owned dialog handle Android Back (`SDL_SCANCODE_AC_BACK`) first.
Otherwise pass it to the menu. It opens Pause or goes back one menu level.
Use `open(Sheet::settings, "gamepad")` for direct entry by page ID. Settings
and the editor return to the game if opened from play.
An action named `menu` may open Pause in play. A declared Menu action must keep a
pad binding so games can use Start themselves. Inside the menu, factory
navigation takes priority over that alias. Start toggles the menu.

Render `draw()` with `Overlay::paint` or `Canvas8::paint`. Use the default control
painter with `paint_control(out, index, held, stick)` in play. The stick view is
optional. Games with custom art can provide `paint_control(out, index, layout)`
on the host and use that painter in play as well. Controls take automatic
positions or an optional corner anchor. The engine supplies Menu.
Round controls may share corners of their bounding boxes where the circles
do not overlap. The default control painter uses a common wanted text size
and steps down only for a label that needs the space.

Declare `Standard::touch_controls` against a `TouchControls` member initialized
to `TouchControls::automatic`. Use `controls_shown()` to paint and accept the
game's own controls. Auto follows the last input, On always shows them and Off
hides them. `settings.json` records these as `"auto"`, `"on"` or `"off"`. Render
`draw()` even with the game's controls
off. Menu appears in play when the last input was a finger. Before
input, Android and iOS start in finger mode and other platforms start in
keyboard mode. Android Back keeps that mode. Menu follows layout opacity with
a 40% minimum.
Back keeps the editor draft and Cancel discards it. Reset all
restores automatic placement and removes the saved layout when the draft is kept.
Tab and shoulders select controls. Up and Down focus tools, including Cancel
and Done. Enter or the pad's Activate button uses the focused tool.
Pass `Overlay::font_metrics()` when laying out a menu painted by SDL_ttf.

