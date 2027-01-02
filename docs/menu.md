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
members and reports invalid values. When the player saves after a parse error,
the menu keeps a copy of the old file beside the new one.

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

`Actions<Action, count, key_slots, pad_slots>` takes an enum with dense values
starting at zero. It defaults to two slots for each
device. One slot removes the secondary column. Custom bindings can declare
`key_slots` and `pad_slots` as constants. Supply optional host overloads
`reserved(SDL_Scancode)` and `reserved(SDL_GamepadButton)` for game-owned
shortcuts in capture. Pass the
same rule at load, for example `settings.load([this](auto code) {
return reserved_input(*this, code); });`.
`settings.load()` already protects F10 and Android Back, F11 for a declared
Fullscreen field on a resizable display, and Start when there is no declared
Menu action.

Use `left_trigger_button` and `right_trigger_button` in the same binding slots as
other pad buttons. Feed raw SDL axis events to `Actions::event(event, slot)`.
Ordered games can use `Actions::lookup(event, slot)` for the controller press
instead. Both take raw releases, focus loss and device removal to clear the
trigger. Games that already receive `PadControl` can match bindings with
`pad_button`. The menu labels triggers for the pad in use.

Call `layout(output, safe, pixels_per_mm, picture, font)` before pointer input and
when the output, safe area or picture changes. The last three arguments are optional.
Pass real SDL events to `event` before game input. Give it converted pointer
positions from `sdl::pointer(renderer, event)` when the window draws at a
different scale. For game touch actions, pass unconsumed finger events to
`Actions::pointer` with the configuration's layout and a route for each
declared control in declaration order. The engine's extra Menu control has no
game route. Sample `Actions::poll()` once per simulation step. It consumes the
presses since the previous poll and leaves held actions active.
Supply the host's monotonic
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

## A score and a name

Put game records beside the settings file in the folder returned by
`sdl::preferences`. Use `read_text_file(path, max_bytes)` and
`write_text_file_atomic(path, text)` from `settings_file.hpp` for text records.
Use the binary counterparts for an existing binary format. Check the returned
status and keep parsing and validation in the game.

`sdl_name_input.hpp` provides `sdl::NameInput`. Call `open(window, policy,
starting, touch)` with a draft name and the permitted characters. Route SDL
events and converted pointers to it ahead of the system menu while the dialog
is active. The game applies each edit from `next()` to its draft and removes
it with `consume()`. Accept and Cancel are edits too. The game decides when
to commit the draft and calls `close()` when the dialog ends. Pass app pause
and resume to `suspend(bool)`.

Call `layout(safe, output_height, pixels_per_mm)` for the rectangle available
above the keyboard. Use `field(renderer, box)` to position the native text
input area. `visible()` refers to the fallback key grid. `draw` calls the
game's painter with each key's bounds, label, and focus state when that grid
is visible. The fallback grid offers letters, digits, a hyphen, and space
when allowed by the policy. Native text input is folded to the allowed ASCII
characters.

## Audio and the simulation clock

Link the SDL host with `def_overlay(target)` from `cmake/Overlay.cmake` and
add `def_audio(target)` for audio output. `SoundOutput` accepts mixed PCM
and manages the queue. Use `AudioOutput` when the game already owns queue
control, or `SoundStream` to mix sources. Generate cues from game steps and
use `Clock(rate)` with `advance_ns(elapsed)` for the step target. A paused
step loop must exclude elapsed time spent in the menu.
For a host that sleeps until a known simulation tick, use
`elapsed_units_at_or_after(tick)` to compute the first clock unit that reaches
that tick. With the default timebase, the result is in nanoseconds since tick
zero and can be added to the host's clock origin if the sum fits.

