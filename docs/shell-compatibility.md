# Prehistorik 2 and Aladdin shell compatibility

Baselines are Prehistorik 2 `a479b74` and Aladdin `455dd33`. The table lists the value
before and after for each desktop setting. Steps are one right or left press from
that value. A binding or a touch position is edited by capture or placement, so a
direction step leaves it in place. Names in the first column are the saved names.
The two versions produced identical tables, JSON fixture bytes and menu PNGs.

## Prehistorik 2

| Setting | Label | Default before | Default after | Step right | Step left |
| --- | --- | --- | --- | --- | --- |
| `mode` | Mode | `faithful` | `faithful` | `enhanced` | `widescreen` |
| `aspect` | Aspect ratio | `16:9` | `16:9` | `16:10` | `window` |
| `interpolate` | Interpolation | `false` | `false` | `true` | `true` |
| `modern_camera` | Modern camera | `false` | `false` | `true` | `true` |
| `smooth_transitions` | Smooth transitions | `false` | `false` | `true` | `true` |
| `smooth_fades` | Smooth palette fades | `false` | `false` | `true` | `true` |
| `run_ahead` | Run-ahead | `true` | `true` | `false` | `false` |
| `hud` | HUD layout | `anchored` | `anchored` | `left` | `none` |
| `backdrop` | Side borders | `mirror` | `mirror` | `stretch` | `black` |
| `fullscreen` | Fullscreen | `false` | `false` | `true` | `true` |
| `window_scale` | Window scale | `3` | `3` | `4` | `2` |
| `vsync` | Vsync | `true` | `true` | `false` | `false` |
| `frame_cap` | Frame cap | `0` | `0` | `30` | `240` |
| `scaling` | Screen scaling | `fit` | `fit` | `integer` | `stretch` |
| `filter` | Image filter | `nearest` | `nearest` | `linear` | `contour` |
| `hd_tiles` | HD tiles | `false` | `false` | `true` | `true` |
| `pixel_aspect` | Pixel shape | `square` | `square` | `crt` | `crt` |
| `volume` | Master volume | `100` | `100` | `0` | `90` |
| `mute` | Mute | `false` | `false` | `true` | `true` |
| `audio` | Audio | `enhanced` | `enhanced` | `original` | `original` |
| `music_volume` | Music volume | `100` | `100` | `0` | `90` |
| `effects_volume` | Effects volume | `100` | `100` | `0` | `90` |
| `spatial_effects` | Spatial effects | `true` | `true` | `false` | `false` |
| `simulation` | Simulation | `classic` | `classic` | `widescreen` | `widescreen` |
| `responsive_controls` | Responsive controls | `true` | `true` | `false` | `false` |
| `skip_intro` | Allow intro skip | `false` | `false` | `true` | `true` |
| `stick_jumps` | Jump with stick | `false` | `false` | `true` | `true` |
| `touch_opacity` | Opacity | `60` | `60` | `70` | `50` |
| `touch_left_handed` | Left-handed | `false` | `false` | `true` | `true` |
| `touch_look_always` | Always show LOOK | `false` | `false` | `true` | `true` |
| `touch_fixed_stick` | Fixed stick | `false` | `false` | `true` | `true` |
| `touch_jump` | Control or touch editor | `bottom_right 200 250 100` | `bottom_right 200 250 100` | `bottom_right 200 250 100` | `bottom_right 200 250 100` |
| `touch_bash` | Control or touch editor | `bottom_right 470 330 100` | `bottom_right 470 330 100` | `bottom_right 470 330 100` | `bottom_right 470 330 100` |
| `touch_bash_up` | Control or touch editor | `bottom_right 230 520 100` | `bottom_right 230 520 100` | `bottom_right 230 520 100` | `bottom_right 230 520 100` |
| `touch_look` | Control or touch editor | `bottom_right 160 760 100` | `bottom_right 160 760 100` | `bottom_right 160 760 100` | `bottom_right 160 760 100` |
| `touch_pause` | Control or touch editor | `top_left 260 100 100 hidden` | `top_left 260 100 100 hidden` | `top_left 260 100 100 hidden` | `top_left 260 100 100 hidden` |
| `touch_menu` | Control or touch editor | `top_left 100 100 100` | `top_left 100 100 100` | `top_left 100 100 100` | `top_left 100 100 100` |
| `touch_stick` | Control or touch editor | `bottom_left 300 280 100` | `bottom_left 300 280 100` | `bottom_left 300 280 100` | `bottom_left 300 280 100` |
| `key_left` | Control or touch editor | `left` | `left` | `left` | `left` |
| `key_left_2` | Control or touch editor | `none` | `none` | `none` | `none` |
| `key_right` | Control or touch editor | `right` | `right` | `right` | `right` |
| `key_right_2` | Control or touch editor | `none` | `none` | `none` | `none` |
| `key_down` | Control or touch editor | `down` | `down` | `down` | `down` |
| `key_down_2` | Control or touch editor | `none` | `none` | `none` | `none` |
| `key_jump` | Control or touch editor | `up` | `up` | `up` | `up` |
| `key_jump_2` | Control or touch editor | `none` | `none` | `none` | `none` |
| `key_strike` | Control or touch editor | `space` | `space` | `space` | `space` |
| `key_strike_2` | Control or touch editor | `enter` | `enter` | `enter` | `enter` |
| `key_strike_up` | Control or touch editor | `none` | `none` | `none` | `none` |
| `key_strike_up_2` | Control or touch editor | `none` | `none` | `none` | `none` |
| `key_look` | Control or touch editor | `keypad_5` | `keypad_5` | `keypad_5` | `keypad_5` |
| `key_look_2` | Control or touch editor | `none` | `none` | `none` | `none` |
| `key_pause` | Control or touch editor | `p` | `p` | `p` | `p` |
| `key_pause_2` | Control or touch editor | `none` | `none` | `none` | `none` |
| `button_jump` | Control or touch editor | `south` | `south` | `south` | `south` |
| `button_jump_2` | Control or touch editor | `none` | `none` | `none` | `none` |
| `button_strike` | Control or touch editor | `west` | `west` | `west` | `west` |
| `button_strike_2` | Control or touch editor | `right_trigger` | `right_trigger` | `right_trigger` | `right_trigger` |
| `button_strike_up` | Control or touch editor | `east` | `east` | `east` | `east` |
| `button_strike_up_2` | Control or touch editor | `left_shoulder` | `left_shoulder` | `left_shoulder` | `left_shoulder` |
| `button_look` | Control or touch editor | `north` | `north` | `north` | `north` |
| `button_look_2` | Control or touch editor | `right_shoulder` | `right_shoulder` | `right_shoulder` | `right_shoulder` |
| `button_pause` | Control or touch editor | `back` | `back` | `back` | `back` |
| `button_pause_2` | Control or touch editor | `none` | `none` | `none` | `none` |
| `button_menu` | Control or touch editor | `start` | `start` | `start` | `start` |
| `button_menu_2` | Control or touch editor | `none` | `none` | `none` | `none` |

## Aladdin

| Setting | Label | Default before | Default after | Step right | Step left |
| --- | --- | --- | --- | --- | --- |
| `fullscreen` | Fullscreen | `false` | `false` | `true` | `true` |
| `window_scale` | Window scale | `3` | `3` | `4` | `2` |
| `vsync` | Vsync | `true` | `true` | `false` | `false` |
| `integer_scaling` | Integer scaling | `true` | `true` | `false` | `false` |
| `filter` | Filter | `nearest` | `nearest` | `linear` | `linear` |
| `wide_picture` | Picture mode | `false` | `false` | `true` | `true` |
| `simulation` | Simulation | `classic` | `classic` | `widescreen` | `widescreen` |
| `smooth_motion` | Smooth movement | `false` | `false` | `true` | `true` |
| `volume` | Volume | `70` | `70` | `80` | `60` |
| `mute` | Mute | `false` | `false` | `true` | `true` |
| `key_up` | Up key | `Up` | `Up` | `Up` | `Up` |
| `key_down` | Down key | `Down` | `Down` | `Down` | `Down` |
| `key_left` | Left key | `Left` | `Left` | `Left` | `Left` |
| `key_right` | Right key | `Right` | `Right` | `Right` | `Right` |
| `key_a` | A key (apple) | `Z` | `Z` | `Z` | `Z` |
| `key_b` | B key (sword) | `X` | `X` | `X` | `X` |
| `key_c` | C key (jump) | `C` | `C` | `C` | `C` |
| `key_start` | Start key | `Return` | `Return` | `Return` | `Return` |
| `pad_a` | Pad A (apple) | `west` | `west` | `west` | `west` |
| `pad_b` | Pad B (sword) | `east` | `east` | `east` | `east` |
| `pad_c` | Pad C (jump) | `south` | `south` | `south` | `south` |
| `pad_start` | Pad Start | `start` | `start` | `start` | `start` |

## Launch options

Each named setting above is also accepted as a run-only option. Underscores in
setting names may be written as hyphens. Pre2 also takes a bare boolean as
`true`. Aladdin requires its value. Special options keep the original parser,
default operands, order, and validation.

| Game and usage | Before | After |
| --- | --- | --- |
| Pre2, command | `--help`, `--version`, `-h` | Same options and operands |
| Pre2, files and packs | `--data`, `--pack`, `--export-pack`, `--check-pack`, `--test-pack`, `--settings`, `--no-settings-file` | Same options and operands |
| Pre2, presentation and controls | `--fullscreen`, `--f11-fire`, `--integer`, `--integer-scaling`, `--integer_scaling`, `--linear`, `--no-vsync`, `--no-audio`, `--touch`, `--handheld`, `--camera-debug` | Same options and operands |
| Pre2, start | `--frames`, `--year`, `--level`, `--expert` | Same options and operands |
| Pre2, client probe build | `--platform-selftest`, `--selftest`, `--selftest-idle`, `--selftest-shot`, `--selftest-window-shot`, `--selftest-screen`, `--selftest-from`, `--selftest-menu`, `--selftest-frames`, `--selftest-fps` | Same options and operands |
| Aladdin, command and data | `--help`, `--rom`, `--headless-smoke`, `--platform-smoke`, `--debug`, `-h` | Same options and operands |
| Aladdin, presentation and controls | `--no-audio`, `--placed-audio`, `--interpolate`, `--hd-probe`, `--hd-switch`, `--touch`, `--wide`, `--wide-width`, `--simulation-width`, `--speed` | Same options and operands |
| Aladdin, start and replay | `--level`, `--frames`, `--strict`, `--replay`, `--input`, `--record-input`, `--play-input`, `--record-steps`, `--check-steps`, `--screenshot` | Same options and operands |
| Aladdin, packs | `--pack`, `--export-pack`, `--test-pack`, `--check-pack`, `--pack-usage` | Same options and operands |

## Runtime differences between the games

| Surface | Before | After |
| --- | --- | --- |
| Pre2 handheld defaults | `widescreen`, `window` aspect, interpolation, smooth transitions, smooth fades, fullscreen and intro skip. Fresh sound is Enhanced on both handheld and desktop. `--touch` enables controls. `--handheld` also selects the handheld defaults and pad-first hints. | Same values and triggers. |
| Aladdin mobile defaults | Fullscreen on and integer scaling off. Desktop uses 3x, vsync, nearest and 70 percent volume. | Same values and triggers. |
| Pre2 startup | Default calendar year is UTC. Direct level start accepts 0..15 and `--expert` requires `--level`. `--f11-fire` lets F11 reach the original. Legacy integer-scaling options select `integer` or `fit`. | Same defaults, validation and aliases. |
| Aladdin startup | Boot by default, direct level start accepts 0..12, frame zero is level-ready. Plain headless smoke runs eight video frames. Width overrides accept 320..640 and speed accepts 0.05..8. Input playback supplies start, input and duration. | Same defaults, validation and aliases. |
| Pre2 keys | `F10` opens Settings, `P` pauses, `Alt+Enter` and normally `F11` toggle fullscreen. Arrows, Space/Enter and keypad 5 reach original controls by default. `Esc` leaves the game. Original `Q A L ;`, keypad `+/-`, `1/2` and `F1/F2` keep their contextual functions. | Same shortcuts and held-input behavior. |
| Pre2 pads and touch | D-pad and stick movement, South jump, West/right trigger strike, East/left shoulder strike up, North/right shoulder LOOK, Back pause, Start/Guide menu. Start and the touch menu corner open the pause actions. Keys and button bindings have two slots and capture can swap assignments. Touch keeps its edit, reset, drag and hide controls, and game menu Continue/code buttons. | Same defaults, reserved controls and capture. |
| Aladdin keys | Arrows and Z/X/C, Enter Start, `Esc` pause, `F10` settings, `F11` and `Alt+Enter` fullscreen. `Esc`, `F10` and `F11` remain reserved, and Alt+Enter consumes Enter. | Same shortcuts and held-input behavior. |
| Aladdin pads and touch | West/East/South/Start remain A/B/C/Start. D-pad and stick move. Menus use South to act, East/Back/Guide/Start to close and shoulders to change tabs. Fixed touch targets also accept the mouse when `--touch` is active. | Same defaults, reserved controls and capture. |
| Menus and focus | Settings and Pause retain their titles, tab and row order, hints and unavailable reasons. Pre2 can open Level Select or Touch Layout and in play offers Lose a Life and End Game. Aladdin offers Resume, Settings, Quit and adds Debug only with `--debug`. Aladdin releases input on focus loss and pauses for Android after the first frame. | Same menu actions, captions and focus behavior. |
| Pre2 saved data | Sparse V2 `settings.json`, V1 defaults and old button migration, `integer_scaling` import, unknown JSON preserved. Defaults then saved settings then current-run overrides. A menu edit saves that field alone. `--settings` selects a path, `--no-settings-file` skips persistence, and Continue uses sibling `progress.json`. | Same structure, ordering, defaults and write rules. |
| Aladdin saved data | Full V1 `settings.json`, with unknown JSON preserved, in the SDL preferences folder or `ALADDIN_USER_DIR`. Same precedence, with settings disabled in headless and pack commands. The visible capture names come from the HID and pad tables. | Same structure, ordering, defaults and write rules. |
| Pre2 data and reports | `--data`, then `PRE2_GAME_DATA`, then packaged files beside the program, user folder and external storage. Reports preserve missing and damaged files and use the desktop fatal dialog, console notice or Android `gamedata_problem.txt`. Exit codes 0 success, 1 error, 2 usage, 3 data and 4 trap. | Same precedence, wording, output and exit codes. |
| Aladdin data and reports | `--rom`, then `ALADDIN_ROM`, then program, user and development ROM locations. The report names unreadable, wrong-size, wrong-hash, headered and interleaved candidates. A run without a terminal can show a dialog. Exit codes 0 done, 1 error, 2 stopped, 3 ROM unavailable. | Same precedence, wording, output and exit codes. |
| Settings diagnostics | `settings: invalid version; ignored`, `settings: the file was written by a newer version; changes apply to this run only`, `settings: invalid value for <key>; using the default`. Malformed JSON and I/O errors retain the current `SettingsFile` diagnostics. | Same strings, keep-file flag and fallback values. |
| File and command diagnostics | The existing command usage, malformed arguments, pack, screenshot, trace, audio and replay messages remain owned by the original shell or asset code. | Same emitting branches and text. |

The app tests load `tests/app/settings-before.json`, produced by each old
serializer after changing the fields and adding an unknown member. They check
successful load, the changed window scale and a byte-for-byte save. Pre2's
existing app tests also cover the sparse formats and migration. Aladdin's
shell tests cover startup search, Unicode paths, and persisted versus
run-only changes. Command and shortcut coverage also comes from the client
tests and review of the unchanged option tables and input policy. The fixture
test does not exercise every diagnostic path.

A separate comparison compiled both settings implementations at the two
revisions. For each of the 88 named fields it compared accepted input,
canonical output, and a step in either direction. Inputs included integers
from -1 to 1001, representative non-integers, and choice, key and placement
names. It also compared the outcome, messages and save bytes for seven JSON
documents spanning legacy, current, newer, invalid-version and malformed
records. The matrix was byte-identical for both games.

The menu review uses the actual menu draw methods on 640x400 canvases. It
compares the UI layer with a consistent background so game content does not
obscure a changed pixel. The desktop and touch settings and pause PNGs were
visually inspected. Every before/after PNG pair is byte-identical.
