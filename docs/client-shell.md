# Client shell

The map uses the source at the start of the migration. Counts are physical lines, including comments and blanks. A count is the size of the named files or inclusive range containing the implementation. A mixed file can appear in more than one row, so the columns cannot be summed. A dash means no dedicated implementation was found.

| Subject | Vlak | Prehistorik 2 | Aladdin | Overkill | UGH! | Dangerous Dave | Rayman | Game requirements | Duplicated host work |
|---|---|---|---|---|---|---|---|---|---|
| Window and display settings | 66, main 724–735 and 846–869 plus display_picture.hpp | 441, platform.cpp and platform_present.cpp plus display_layout.* | 485, platform.* | 22, shell 98–117 and 298–299 | 77, desktop_present.cpp | 614, window.hpp | 138, window.* and display_options.* | Vlak's original aspect, Pre2's Switch dock and Vita paths, fractional centering in Aladdin, and replacement-art dimensions | Fullscreen, output size, filter and scaling selection, texture loss and swap |
| Frame pacing | 29, main 778–806 | 117, app_loop.* | 82, frame_clock.hpp | 65, live 186–250 | 13, desktop 193–205 | 31, window 347–377 | 202, clock.* | Vlak advances to input timestamps. Pre2 polls between fixed rules ticks. Aladdin keeps debug speed and single step. Rayman has authored publication and movie points. | Deadline, idle, resume and elapsed accounting |
| Pause and focus | 34, main 811–844 | 512, platform_input.cpp | 27, platform 114–140 | 47, live 137–183 | 82, desktop_input 248–329 | 65, window 272–336 | 417, input.* | Settings freeze single-player time. Original pause and menu states vary. Aladdin releases input on desktop focus loss and freezes on backgrounding. | Focus/background routing, releases, rebasing clocks, blocking input during host menus |
| Settings pages | 113, main 245–296 and 483–543 | 697, overlay.* | 661, overlay.* | 97, shell 380–418 and 503–560 | 60, settings.hpp and desktop_present 1–9, 43–49 | 35, window 383–417 | 68, display_options.* | Pre2's native pause routes and unavailable reasons, Aladdin debug controls, Vlak's small pause menu | Tab selection, row focus, pointer hit tests, disabled states, scaling and drawing |
| Keyboard, pads and binding editor | 149, main 306–419 and 563–597, fixed bindings | 255, controls.* plus 512, platform_input.cpp and 119, overlay 177–295 | 233, input_codes.* and controller_map.* plus 32, overlay 295–326 | 180, shell 1–47, 221–261 and 419–510, plus 358, front_controls.hpp | 329, desktop_input.cpp | 103, window 234–336 plus 136, touch.hpp | 697, input.* and pad.* | Vlak has text entry and per-event commands. Pre2 preserves ordered edges. Aladdin polls controller groups separately. | Device enumeration, key and button lookup, capture, labels, conflicts and reset |
| Touch layout and editor | 203, main 58–89, 143–151, 181–218, 393–448 and 463–530 | 851, touch_controls.* and touch_editor.* | 112, touch_controls.hpp plus host routing | 560, shell.hpp including layout, routing and editor assembly | 239, touch.* | 136, touch.hpp | 428, touch.* | Different button sets, stick geometry, password entry, and title-specific touch polling | Safe-area projection, gesture ownership, revealing tap, drag, apply/cancel and opacity |
| Settings storage | 57, main 159–180, 191–199, 222–232 and 259–273 | 205, settings 382–586 | 135, settings 261–395 | 77, shell 144–220 | 296, settings.* | 62, config.* plus 21, window 142–154 and 166–173 | 265, config.* | Preserve filenames, platform defaults, JSON versions and unknown members. Preserve Vlak's three text files. | Bounded read, saving changed values, atomic replacement and surfacing errors |
| Start options | 24, main 989–1012 before SDL startup | 212, options.* | 186, app/options.* | 32, main.cpp | 32, desktop 10–41 | 88, main.cpp | 53, app_paths.* plus config above | Title, campaign, replay, ROM/data search and smoke flags | Parsing common display, sound and diagnostics flags |
| Screenshots | 6, main 598–603 plus smoke readback | 26, platform_present 73–98, plus verification callers | 21, platform 259–279 plus PNG in shell | — | 18, smoke 41–58 plus scripted capture stages | — | 120, presenter_capture.* | Logical-frame evidence versus composed-window evidence and Vita swap-before-read | SDL surface ownership, pitch conversion and PNG output |
| Diagnostics | 15, main 733, 739–744, 850–854, 981–983 | 70, messages.* plus loop and RunLog | 778, shell/main.cpp including timing, step reports and RunLog | 149, frame_profile.* | 98, profile.* | 32, window 583–614 | 87, run_log.* plus clock and effect traces | Game-specific state, asset and replay evidence | Host timers, backend/device messages, counters and output files |

Overkill and Dave already compose the engine's action and touch editor interfaces. Overkill also uses the shared device settings tabs. Vlak can use the same editors and dispatch actions back at the original event boundary. Pre2 and Aladdin use bitmap settings driven by typed game-local settings and use the same XRGB presenter with different alignment. Readback and window management can be shared ahead of their settings UI changes.

Simulation publishes the picture and sound while input remains owned by the caller's sampling point. The shell can be used without the SDL overlay, the SDL overlay can be used without a shell loop, and the settings and binding storage can be used by a headless client.

## Migration and verification

Vlak composes the window, lifecycle, clock, diagnostics, device settings pages, touch editor and PNG capture. It still advances to the timestamp of each event before dispatching it. Each event produces a command independently of other held buttons. Tab or Start opens the pause menu, and F6 captures the composed window. The separate `controls.txt`, `filter.txt` and `scale.txt` formats still load from the same directory. The new bindings use `bindings.txt`.

Pre2 and Aladdin share the bitmap tab and pause layout, the active and saved settings store, the controller names, the touch hit test and the SDL window readback. The codecs keep each title's field format, default values and migrations. Pre2's editor still controls its circular arrangement, and both titles still use their own binding capture policies and sampling points. Aladdin's panel still routes debug speed and step through its host.

Physical C and C++ source lines before and after, relative to each worktree's HEAD. Build files are excluded.

- Engine `include` and `src`: 10,130 → 10,416.
- Pre2 `src/app`, `src/platform` and `src/shell`: 9,050 → 8,903.
- Aladdin `src/app`, `src/platform` and `src/shell`: 7,492 → 7,307.
- Vlak `src`: 1,810 → 1,682. Its `main.cpp` is 38 lines, down from 1,023.
- Total: 28,482 → 28,308, a reduction of 174 lines.

Vlak captures from the SDL software renderer:

- Pause menu [before](../../vlak/build/evidence/menu-before.png) and [after](../../vlak/build/evidence/menu-after.png).
- Touch editor [before](../../vlak/build/evidence/editor-before.png) and [after](../../vlak/build/evidence/editor-after.png).
- Password keyboard [before](../../vlak/build/evidence/keyboard-before.png) and [after](../../vlak/build/evidence/keyboard-after.png).

The original Vlak smoke script's editor capture selected the adjacent Touch controls row. The baseline editor image was recorded by selecting the editor row in the old smoke driver.

The Vlak password keyboard and Pre2 desktop settings overlay matched their baseline captures pixel for pixel. Engine tests passed on MinGW and MSVC with SDL enabled. Vlak passed the smoke test and both reference-screen tours. Aladdin passed the app, platform and client tests with the original ROM supplied through the environment.

## Second migration

The shared key catalog carries the HID names and the PC set-1 spellings. Tests of the old tables against the catalog found the same 87 Pre2 names and 97 Aladdin names. The binding editor shares field selection, capture lifetime, menu navigation and bitmap rows. Pre2 keeps its swap and required-menu rules. Aladdin keeps its ability to assign one input to several original controller buttons.

The game shells use the same command-line dispatcher. The host loop can accept an exact sleep request after a client iteration, so Aladdin can still poll between console frame admissions. Pre2 assembles events in its original batch order. Vlak still advances to the input event's timestamp.

Desktop Pre2 builds the scripted self-test and comparison options in `pre2-client-probe`. The console executable retains its check path through `options.txt`. Source counts include the probe code. Aladdin keeps its replay and capture paths in the app target.

The Pre2 desktop settings capture from the probe matched the first migration's capture pixel for pixel. C++ source in the same scopes as above fell from 8,903 to 8,689 lines in Pre2, from 7,307 to 7,232 in Aladdin, and from 1,682 to 1,676 in Vlak. The engine grew from 11,275 to 11,593 lines.

- [Pre2's touch editor](../../pre2/src/app/touch_editor.cpp) still resolves float circle collisions, makes room by moving neighbouring controls, and supports a movable panel. The engine's rectangular editor uses different hit and drag rules. The two games now use common corner projection and circle painting.
- [Aladdin's touch adapter](../../aladdin/src/app/touch_controls.hpp) keeps button presses pending until their controller group reads them. It still uses fixed touch presets.
- [Aladdin's loop adapter](../../aladdin/src/shell/main.cpp) still owns replay admission, grouped controller input, and that title's diagnostic trace. Moving those paths between files would leave their source cost intact.
