# Port a game

Start with a headless client that admits one supported edition and runs a recorded route. Keep its file readers, rules and input read points in the game. Add picture and sound publication where the rules commit. Check the original path before adding smooth motion, wider framing or replacement art. Use the same game loop in the comparisons and in play.

## Build and start

1. Add the engine with CMake and link `def::engine`. The [asset demo](../examples/asset_demo) shows a small headless session and a separate SDL host. The [menu example](../examples/menu_game/main.cpp) shows configuration, actions, touch, drawing and the pause hook in one program.
2. Keep edition checks and the content search order in the game. Read the player's originals without modifying them. Decode once before entering play. Extract gameplay data that comes from the same bytes as pictures, such as a mask, before allowing replacements.
3. Publish native draw order, world or screen coordinates, stable identities and explicit cuts. Send sound starts on the committed path. See [architecture](ARCHITECTURE.md), [sound](sound.md) and [packs](packs.md) for the corresponding interfaces.
4. Add [verification](verification.md) for the original profile and for toggles a player can use. Keep the tests when extracting a shared service. See [responsibilities](RESPONSIBILITIES.md) for when to move a service and [devices](devices.md) for packaging.

Use [sdl_paths.hpp](../include/definitive/sdl_paths.hpp) for UTF-8 paths, per-user preferences and the platform's available data roots. Where supported, `DEFINITIVE_PREFS_DIR` overrides the normal preferences folder. Keep the game's existing application identity and paths when migrating a client. For desktop recovery, `recover_data_folder` in [sdl_data_folder.hpp](../include/definitive/sdl_data_folder.hpp) rechecks a remembered folder after the normal search fails. The picker records a new folder only after the game's admission callback accepts it. The dialog is unavailable with dummy and offscreen video drivers.

Clients with a matching search use `player_data`. It tries a supplied explicit path on its own. Without one it tries the application folder, then `game_data`, `gamedata` and `data` there, then the optional previous path and recovery. Keep the game's diagnostics for missing or incompatible files.

## The host and the game clock

Create `sdl::Runtime` before window, renderer and device owners so their destructors run before SDL quits. Use the SDL owner thread. `Display` handles a high-density window and fullscreen. `Lifecycle` gates audio in the mobile event watch. In ordered event dispatch, use `Lifecycle::transition` and the game's own pause reasons. Focus loss can release input while leaving the clock running. Background, focus and menus can be separate reasons.

Advance `Clock` with elapsed time that belongs to the active game. Use `elapsed_units_at_or_after(tick)` for the first clock unit that reaches a target tick. With the default timebase, it counts nanoseconds from tick zero. Preserve timestamped input cuts in games that advance during event polling. When resuming, start from a fresh host time and clear stale input according to the game's read policy.

On Direct3D 11, `Display::present` attempts to disable vsync after three consecutive presents of at least 100 ms. Some sessions block even on an empty swap. The check measures the swap alone so slow simulation and texture creation cannot trigger it. A successful fallback uses host pacing and leaves the saved preference alone.

## System menu and configuration

Declare shared fields with `standard_field` and game fields with `MenuField` in [sdl_configuration.hpp](../include/definitive/sdl_configuration.hpp). Standard fields supply common labels, help and value stops. Custom fields may name a `SettingsPage`. Game is the default. `Standard::hidden` exposes a field to configuration without a row. Configuration rejects duplicate and reserved IDs. A touch control can share its action ID.

Start with platform defaults, load settings, then apply command-line overrides to active values. `Configuration` saves committed changes to the chosen settings path, conventionally `settings.json`. Invalid known values use defaults. It ignores unknown members on load and a later write serializes the known saved fields. If the file cannot be parsed, a save must first back it up. Failed writes stay pending for retry on another edit, close or destruction. Clients with other settings formats keep their own compatibility rules.

In [SystemMenu](../include/definitive/sdl_system_menu.hpp), return an empty reason from `available(id)` for an enabled row, a reason for a disabled row or `nullopt` to hide it. Apply changes in `changed(id)`. For the standard fullscreen setting, restore the active value if the window refuses the requested change. The menu saves the value that remains after the hook. F11 and Alt+Enter handle declared fullscreen outside binding capture on resizable displays. Fixed displays hide the standard row. Use `available` for any extra game-owned window rows.

Call `layout(output, safe, pixels_per_mm, picture, font)` before pointer input and after geometry changes. Pass `Overlay::font_metrics()` for an SDL_ttf menu. Convert pointers with `sdl::pointer(renderer, event)`. Paint `draw()` with the overlay or `Canvas8`. The SDL overlay uses output pixels. Keep the original text and HUD in the logical game picture and place the host menu and touch controls in the safe output area.

Give a game-owned modal dialog first refusal on its own events, including Android Back. Otherwise route SDL events to the system menu before gameplay. Back opens Pause or returns one level. A declared Menu action needs a pad binding. Inside the menu, factory navigation takes precedence over that action. Call `repeat` with monotonic time. Implement `paused(bool)` for the audio and simulation cuts and `release_controls()` to clear game-owned contacts and pending touch actions. The menu requests releases when it opens, loses focus, suspends or changes geometry.

## Actions and touch

Use [sdl_actions.hpp](../include/definitive/sdl_actions.hpp) for a dense zero-based action enum with one or two binding slots per device. The default has two. Match game-owned reserved inputs at load and capture. `Gamepads` in [sdl_gamepads.hpp](../include/definitive/sdl_gamepads.hpp) routes SDL joystick IDs to slots. Handle disconnect for that slot and clear its held inputs. A virtual trigger uses `left_trigger_button` or `right_trigger_button` in an ordinary pad binding. Give `Actions::event` or `Actions::lookup` raw axis events and route release, removal and focus loss too.

Call `Actions::poll()` at the game's action read cut. It consumes latched presses while preserving held actions. If the original reads ordered edges, keep that order in the game. `PressLatch` coalesces presses and lets the game clear stale ones when its context changes. Keep the game's separate hold, expiry and repeat policies.

Send unconsumed finger events to `Actions::pointer` with the current layout and one route per declared game control in declaration order. The extra Menu control has no game route. Use `controls_shown()` when drawing or accepting game controls. With `TouchControls::automatic` they follow the last input. `on` and `off` force their visibility. Android and iOS start in finger mode. Keep drawing the menu commands even when game controls are hidden, so the extra Menu control can still appear after touch input. The layout editor keeps the draft on Back or Done and discards it on Cancel. Reset all returns it to automatic placement.

The shared [touch stick](../include/definitive/touch_stick.hpp) has one owner. A floating stick starts at the contact in its activation area, and the engine clamps its knob along the thumb vector. The defaults are a 28% radial dead zone and a 34% axis threshold. Leave the direction and action contacts independent, so a player can move while jumping or firing. The home hint clears after three movement gestures. Keep the activation area and controls inside the safe layout and let the player mirror or anchor them where the game supports that.

## Player records and name entry

Keep the original save format or game-specific text fields in the game. Use bounded reads and atomic writes from [settings_file.hpp](../include/definitive/settings_file.hpp), with a caller-supplied size limit on reads. Store records with the player's preferences where the game has no existing format or location. Check returned status. A write stages a closed file beside its destination. On Vita and Switch the fallback removes the destination before renaming, so a failed rename can lose the old copy. The API gives no multi-file commit or power-loss guarantee.

[sdl::NameInput](../include/definitive/sdl_name_input.hpp) handles native keyboard input and a fallback key grid. Open it with a draft name and the game's permitted characters. Route events and converted pointers to it ahead of settings while the dialog owns input. Use `next()` and `consume()` for edits, including Accept and Cancel. The game commits or discards the draft and closes the input session. Forward app pause and resume with `suspend(bool)`. Use `layout` to get the area above the keyboard and `field` to place the native input rectangle.
