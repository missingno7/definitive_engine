# Host code inventory

This compares the five integration worktrees with Aladdin, Rayman and the
portable Empires client. The file locations identify the implementation entry
points. A caller of an engine service counts as shared. Game data, scripts,
game-specific policy, generated bindings and independent DOS comparisons do
not count as copies of an engine service.

| Work | Implementations inspected | Equivalence, removal and player risk |
| --- | --- | --- |
| Main loop and pacing | Overkill `src/live.cpp:112`, Dave `src/window.cpp:7`, Pre2 `src/shell/app_loop.cpp:8`, UGH `src/desktop.cpp:186`, Vlak `src/client.cpp:457`, Aladdin `src/shell/main.cpp:622`, Rayman `src/platform/host.cpp:428`, Empires `portable/client/host.cpp:188` | The engine owns the outer poll/sleep loop. Overkill's SDL adapter repeated it at 60 Hz. The clients retain policy for resuming from background, timestamped input, offline frames and timing at DOS read points. A changed cut can cause missed input or extra steps after a resume. |
| SDL lifetime | Overkill `src/live.cpp:100`, Dave `src/window.cpp:2`, Pre2 `src/platform/platform.cpp:39`, UGH `src/desktop.cpp:226`, Vlak `src/main.cpp:57`, Aladdin `src/platform/platform.cpp:31`, Rayman `src/platform/host.cpp:100`, Empires `portable/client/main.cpp:18` | SDL initialization and teardown are identical once the subsystem mask is supplied. Optional audio failure, pad discovery, Android Back and init order stay with the invoking host. Reuse `def::sdl::Runtime`. Teardown must follow device destruction. |
| Pause reasons | Overkill `src/live.cpp:148`, Dave `src/window.hpp:310`, Pre2 `src/platform/platform_input.cpp:165`, UGH `src/desktop_input.cpp:262`, Vlak `src/client_ui.hpp:79`, Aladdin `src/app/host.cpp:108`, Rayman `src/platform/host.cpp:428` | Focus, menus, explicit pause and background are different policies. Keep their masks and input release timing. The common transition and SDL background watcher are in `pause.hpp` and `sdl_host.hpp`. 0 further lines. A universal pause mask would change play on focus loss. |
| Volume and mute | Overkill `src/shell.hpp:399`, Dave `src/window.hpp:424`, Pre2 `src/app/overlay.cpp:139`, UGH `src/settings.cpp:132`, Vlak `src/client.cpp:310`, Aladdin `src/app/settings.cpp:44`, Rayman `src/platform/audio.cpp:35`, Empires `portable/client/audio.cpp:55` | The engine already owns gain ramps and shared sound rows. A speaker switch, muted host stream, analog level and preserved music cue are different controls. 0 further lines. Do not equate the old binary switches with a saved gain value. |
| Audio output | Overkill `src/rules_audio.hpp:17`, Dave `src/session.cpp:38`, Pre2 `src/app/audio_pipe.cpp`, UGH `src/desktop.cpp:142`, Vlak `src/client.cpp:219`, Aladdin `src/app/audio_source.hpp`, Rayman `src/platform/audio.cpp:35`, Empires `portable/client/audio.cpp:55` | Shared output, queue and synthesis live in the engine. Client code still names the source, schedules the authored event and selects original or enhanced output. Aladdin's FM clocks and UGH's ADLX boundaries have independent references. 0 further lines. A changed clock changes pitch, block boundaries or cue timing. |
| Settings rows | Overkill `src/shell.hpp:381`, Dave `src/window.hpp:419`, Pre2 `src/app/overlay.cpp:189`, UGH `src/settings.cpp:125`, Vlak `src/client_ui.hpp:374`, Aladdin `src/app/overlay.cpp:169`, Rayman `src/platform/display.cpp:157`, Empires `portable/client/host_menu.cpp:33` | Menus and setting rows already share `Menu` and `SettingRow` where their renderers allow it. Labels, visibility, warning states, option order and what a value means are game policy. 0 lines. Changing a row ID can activate a different option. |
| Settings storage | Overkill `src/shell.hpp:169`, Dave `src/config.cpp:16`, Pre2 `src/app/settings.cpp:521`, UGH `src/settings.cpp:76`, Vlak `src/client_ui.hpp:99`, Aladdin `src/app/settings.cpp:337`, Rayman `src/platform/config.cpp:258`, Empires `portable/client/storage.cpp:68` | The bounded file read/write implementation is `SettingsFile`. Legacy bytes, JSON fields, unknown member retention and per-field provenance vary. The Pre2 and Aladdin field tables have a common origin, but the code that maps their own settings, moves between values and migrates older files needs separate schemas. 0 lines. Keep paths, serialization and override precedence. |
| Settings import | Overkill `src/shell.hpp:145`, Dave `src/config.cpp:16` and `src/session.cpp:26`, Pre2 `src/app/settings.cpp:433`, UGH `src/settings.cpp:17` and `src/desktop.cpp:54`, Aladdin `src/app/settings.cpp:277`, Rayman `src/platform/config.cpp` | Similar purpose, different versions and original formats. Pre2 imports explicit fields and V1 button roles. UGH reads a legacy positional record. Dave's binary configuration and score import are original data. 0 lines. A common codec here could lose saved choices. |
| Key names and bindings | Overkill `src/shell.hpp:18`, Dave `src/input.hpp:11`, Pre2 `src/app/controls.cpp:78` and `src/app/settings.cpp:350`, UGH `src/desktop_input.cpp`, Vlak `src/client_ui.hpp:65`, Aladdin `src/app/input_codes.cpp:19`, Rayman `src/platform/input.cpp`, Empires `portable/client/main.cpp` | Mechanisms are `key_names.hpp`, `bindings.hpp`, `sdl_actions.hpp` and `sdl_settings.hpp`. Defaults, reserved keys, alternate bindings, legacy DOS scans and held/pressed mapping differ. 0 lines. A change to key names on disk would invalidate saved bindings. |
| Gamepads | Overkill `src/live.cpp:100`, Dave `src/input.hpp` and `src/window.cpp:5`, Pre2 `src/platform/platform_input.cpp:97`, UGH `src/desktop_input.cpp`, Vlak `src/client_ui.hpp:73`, Aladdin `src/platform/platform.cpp:192`, Rayman `src/platform/pad.cpp`, Empires `portable/client/main.cpp` | Common enumeration/device handling uses `sdl_gamepads.hpp`. Slot selection, axes, button swaps and scan delivery vary. 0 lines beyond SDL lifetime. A hotplug at a different cut can send the wrong action or leave a direction held. |
| Touch placement and drawing | Overkill `src/shell.hpp:76` and `src/flight_touch_buttons.hpp:19`, Dave `src/touch.hpp:40`, Pre2 `src/app/touch_editor.cpp:23`, UGH `src/touch.cpp:65`, Vlak `src/client_ui.hpp:60`, Aladdin `src/app/touch_controls.hpp`, Rayman `src/platform/touch.cpp`, Empires `portable/client/targets.cpp:83` and `touch_layout.cpp:117` | Shared geometry, hit tests and editor state already live in the engine. Normalized anchors, handedness, reserved picture margins, art style and saved control indices vary. 0 lines. A universal layout would move existing controls. |
| On-screen keyboards | Dave `src/initials.hpp:10`, Pre2 `src/app/host.hpp:157`, UGH `src/front_controls.hpp`, Vlak `src/client_ui.hpp:74`, Empires `portable/client/targets.cpp:83` | A virtual grid is common. Initials, passwords and native text input use different keys, reveal, accept/cancel and injected scan sequences. 0 lines. Preserve editing and cursor behavior. |
| Pack command and layer loading | Overkill `src/main.cpp:49` and `src/rules_display.hpp:322`, Dave `src/main.cpp:87` and `src/window.hpp:137`, Pre2 `src/shell/main.cpp:301`, UGH `src/desktop.cpp:161,236`, Vlak `src/main.cpp:40` and `src/client.cpp:232`, Aladdin `src/shell/main.cpp:263–312`, Empires `portable/client/options.cpp:32–45` | The five writable clients share mutual exclusion, export/check/test dispatch, check exit code and the ordered warning loop. Aladdin can share dispatch while keeping its argument policy. Dave has a headless target and UGH uses `--pack` for original resources. Export previews, warning sinks and pack order are preserved. |
| Screenshot and smoke checks | Overkill `tests/edrax_review.cpp:58`, Dave `tests/pack.cpp:10`, Pre2 `src/platform/platform_present.cpp:66`, UGH `src/smoke.cpp:41` and `verif/presenter_probe.cpp:120`, Vlak `tests/default_picture.hpp:63`, Aladdin `src/platform/platform.cpp:253`, Rayman `tests/observer/presenter_capture.cpp:78`, Empires `portable/tests/dos_route/touch_client_proof.inc:30,83` | Acquisition, optional SDL format conversion and packed XRGB rows are shared here. Each client still owns the region, format, comparison, scenario, failure reporting and image file format. No picture tolerance changes. |
| Palette and picture upload | Overkill `src/rules_display.hpp`, Dave `src/window.hpp:451`, Pre2 `src/platform/platform_present.cpp:80`, UGH `src/desktop_present.cpp:15`, Vlak `src/display_picture.hpp`, Aladdin `src/platform/platform.cpp:197`, Rayman `src/platform/host.cpp`, Empires `portable/client/main.cpp` | The engine supplies palette conversion and SDL picture/frame upload. Pre2's planar writes, UGH's indexed water tint, Dave's XOR and Aladdin's first-opaque pixels are different operations before upload. 0 lines. Merging them changes pixels and potentially gameplay readability. |
| Pixel aspect and scaling | Overkill `src/shell.hpp:99`, Dave `src/window.hpp:90`, Pre2 `src/platform/video_frame.hpp:37`, UGH `src/picture_presentation.hpp:14`, Vlak `src/display_picture.hpp:12`, Aladdin `src/app/presentation.cpp`, Rayman `src/platform/display.cpp:157`, Empires `portable/client/host_menu.cpp:33` | Aspect and scale arithmetic use shared frame helpers where the geometry matches. Pixel ratios, anchor/rounding and touch gutters are client data. 0 lines. Leaving current defaults in place is necessary for original captures and touch mapping. |
| First start and data search | Overkill `src/main.cpp:43`, Dave `src/main.cpp:71` and `src/window.hpp:125`, Pre2 `src/shell/main.cpp:93`, UGH `src/desktop.cpp:48`, Vlak `src/main.cpp:23`, Aladdin `src/shell/main.cpp:102,251`, Rayman `src/platform/app_paths.cpp`, Empires `portable/client/startup.cpp:105` | SDL folders are shared by `sdl_paths.hpp`. Candidate order, data names, environment variables, whether a candidate is a file or directory and default score folders differ. 0 lines. Searching in a new order may pick another install or progress file. |
| Archive admission | All client pins and the engine's package tools. UGH `port/resources.c:14`, Pre2 `src/assets/integrity.cpp`, Dave `src/session.cpp:12`, Aladdin `src/shell/main.cpp:251`, Rayman `src/platform/cd_host.c`, Empires `portable/client/main.cpp` | CMake verifies archive SHA-256. Native asset admission validates different layouts; the hash implementation itself is already shared in `def::hash`. 0 lines. Removing the per-format checks would admit the wrong original data. |
| Crash and run log | Overkill `src/main.cpp:16`, Dave `src/main.cpp:104`, Pre2 `src/shell/main.cpp:727`, UGH `src/desktop.cpp:225`, Vlak `src/main.cpp:61`, Aladdin `src/shell/main.cpp:818`, Rayman `src/platform/run_log.cpp:42`, Empires `portable/client/main.cpp` | Shared `def::sdl::RunLog` already covers terminal and SDL logging. Rayman has a C varargs bridge that sends native calls to it. Crash text, exit codes, log directory and rotation policy are part of the invoking program. 0 lines here. |
| Version display | Dave `src/main.cpp:23`, Pre2 `src/shell/options.cpp:76`, UGH `CMakeLists.txt`, Overkill `CMakeLists.txt`, Vlak `CMakeLists.txt`, Aladdin `CMakeLists.txt`, Rayman `CMakeLists.txt`, Empires `CMakeLists.txt` | Release values and labels are distinct content. There is no common version format or flag in all eight. 0 lines. Keep release scripts and existing version output. |
| Engine pinning | The writable games' `cmake/engine.cmake:1` and UGH `cmake/engine-pin.cmake:1`. Rayman and Empires also have `cmake/engine.cmake`. | The five writable bootstrap files total 89 lines, with three identical 17-line files. They run before the downloaded engine exists, so its modules cannot replace the bootstrap. They retain URL and SHA, local source selection and game-specific flags. 0 lines removed. A change to this path can break offline or pinned builds. |
| Android packaging | Overkill, Dave, Pre2, UGH, Vlak, Aladdin and Empires `android/package.json:1`, plus each build's manifest input. Rayman has Android host branches at `src/platform/host.cpp:85`. | The engine already generates the shared SDL/Android build. Package IDs, icons, activity settings, permissions and asset placement identify a particular installed app. 0 lines. Changing an ID would move preferences and saves to another app. |

## Retired engine API

The loose SDL bitmap loaders `indexed_sheet`, `opaque_sheet`, `cutout_bitmap`,
`indexed_cutout_bitmap`, `load_png`, `sprite_path` and `sprite_strip`, and their
`OpaqueBitmap`, `SpriteFile` and `sprite_files` support types had no references
in the eight clients or their tests. Only the engine's historical BMP/strip
unit exercised them. The generic bitmap and tile algorithms still have their
own tests. The SDL surface header now supplies the readback used by the live
framebuffer and independent comparisons.

## Read-only client notes

- [Aladdin](duplicates-aladdin.md)
- [Rayman](duplicates-rayman.md)
- [Empires](duplicates-empires.md)

## Counting code

| Shared part | Client lines removed → inserted | Copies removed |
| --- | ---: | --- |
| Pack command dispatch and layer checks | 116 → 37 | Check result scanning, mutually exclusive command dispatch, loader iterations and warning selection in Overkill, Dave, Pre2, UGH and Vlak. |
| SDL lifetime and pacing | 42 → 19 | SDL guard bodies and repeated initialization in Dave and UGH. Overkill reuses engine lifetime and the SDL host loop at its existing 60 Hz cap. Pre2 and Vlak already used the engine. |
| SDL readback | 41 → 28 | Renderer surface capture, optional conversion and per-row XRGB copying in the capture code. Pre2 adopts the new surface helper through its existing `read_frame` call. |

| Repository | Before | After |
| --- | ---: | ---: |
| Engine | 23,310 | 23,118 |
| Overkill | 31,814 | 31,789 |
| Dave | 12,975 | 12,953 |
| Pre2 | 64,909 | 64,892 |
| UGH | 18,501 | 18,468 |
| Vlak | 3,020 | 3,002 |
| **Total** | **154,529** | **154,222** |

Run the same PowerShell command against the clean round commits and after the
change. It counts physical lines in C, C++, Python, includes and CMake,
including tests and generated sources that are already tracked. An added
untracked source is counted. An absent tracked file contributes zero.

```powershell
foreach ($repo in @('engine','overkill','dave','pre2','ugh','vlak')) { $n = 0; git -C $repo ls-files -co --exclude-standard | Where-Object { $_ -match '(\.(c|cc|cpp|h|hpp|inc|py|cmake)$|(^|/)CMakeLists\.txt$)' } | Sort-Object -Unique | ForEach-Object { $file = "$repo/$_"; if (Test-Path -LiteralPath $file -PathType Leaf) { $n += [IO.File]::ReadAllLines((Resolve-Path -LiteralPath $file)).Length } }; "$repo $n" }
```
