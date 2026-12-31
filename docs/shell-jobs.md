# Prehistorik 2 and Aladdin host jobs

This compares the work performed at the host boundary. It uses Prehistorik 2
`a479b74` and Aladdin `455dd33` as the compatibility baselines. Both run their
original rule sequence behind a host. An equivalent job can have different
C++ types and still be shared. An independent comparison stays independent
when a host service is replaced. File names in the table are relative to each
game's source tree unless prefixed with `tests/`. The Dave and Overkill counts
use inclusive baseline spans. Setup and event functions span multiple jobs,
so their line counts overlap.

| Job | Prehistorik 2 | Aladdin | Dave and Overkill | What accounts for the difference |
| --- | --- | --- | --- | --- |
| Window and loop | `platform/platform.cpp` and `shell/app_loop.cpp` (224 lines). Feeds SDL into the platform loop and picks a frame cap. | `platform/platform.cpp` (344 lines covering several jobs) and the poll/pace section of `shell/main.cpp`. | Dave `window.cpp:1-11` (11) and `window.hpp:558-589` (32 sequencing). Overkill `live.cpp:106-150` (45 setup) and `:263-266` (4 loop and exit). Both already run the engine SDL loop. | Pre2 offers a fixed frame cap, no-vsync mode, two console displays and logical-time self-test. Aladdin can replay a recorded exact cadence. The outer loop's poll/sleep and SDL object lifetime are the same job. |
| Pause | `app/host.cpp`, `app/overlay.cpp`, `platform/platform_input.cpp` | `app/host.cpp`, `app/overlay.cpp` | Dave `window.hpp:169-182` (14) and `:295-313` (19). Overkill `live.cpp:149-168` (20) and `shell.hpp:283-322` (40). Both already use `Menu` and shared lifecycle transitions. | Pre2 still gives F1 Lose a life and F2 End game at the original read point, with selection and touch actions before play. Aladdin's Pause menu offers Resume, Settings and Quit and replays its own pause edges. The row dispatch and captured input release are host work. |
| Input routing | `app/host.cpp`, `app/controls.*` (228 lines), `platform/platform_input.cpp` | `app/host.cpp`, `app/input_codes.*` (134 lines), `app/controller_map.*` (58 lines) | Dave `input.hpp:1-49` (49) and `window.hpp:255-359` (105 across input and UI). Overkill `shell.hpp:18-26` (9 binding rows), `:419-491` (73 mapping and menu dispatch). | A Pre2 tap can remain available at the next original input check. Aladdin must preserve per-source holds, the original Start input and the replay order. A quick tap or a held jump across a menu boundary exposes either difference. HID names and menu commands are device work. |
| Pads | `platform/platform_input.cpp` handles pad slots and names for Xbox, PlayStation and Nintendo-style controls. | `platform/platform.cpp` and `app/controller_map.*` map d-pad and stick to the controller. | Dave `window.hpp:314-332` (19) and Overkill `live.cpp:145-150` (6 owners and state). Both use the engine SDL pad owner. Event delivery also shares the input spans above. | Button labels and which controls remain reserved are visible when editing. Transfer rules and keyboard, pad and touch source holds in Aladdin are separate from pad device ownership. |
| Menu | `app/overlay.*` (498 lines) | `app/overlay.*` (431 lines) | Dave `window.hpp:194-253,417-446` (90). Overkill `shell.hpp:323-417,508-541` (129, including layout selection). Both use `Menu` and `SettingRow`. | Pre2 has seven tabs, per-row reasons, two binding slots, timed capture, touch settings and reset actions. Aladdin has a debug tab with frame speed and level controls. Cataloging rows is data. Navigation, draw geometry and binding capture already use the engine. |
| Settings values | `app/settings.*` (714 lines before) includes stable numeric IDs, types, labels and defaults. | `app/settings.*` (477 lines before) includes the same scheme and setting reach. | Dave `window.hpp:74-96` (23 including state), plus the options above. Overkill `shell.hpp:89-97,135-143` (18 including state). | A Pre2 player can move the HUD, pick fit/stretch, choose the original sound or assign two bindings. Aladdin's integer scaling and simulation setting have separate reach. Two assignment and getter switches were historical copies of each table. |
| Settings text and storage | `app/settings.cpp`, `settings_store.hpp`: sparse V2 JSON, older V1 defaults and button migration. | `app/settings.cpp`, same store: full V1 JSON, preserved unknown keys. | Dave `config.cpp:12-50` (39) and `window.hpp:102-132,156-168,187-193` (51) keep original configuration and newer companion files separate. Overkill `shell.hpp:145-220` (76) imports the old switch record into JSON. | A saved Pre2 untouched field still receives its default, and a V1 gamepad import still maps the old player's choice. Aladdin still writes all named values. The read, validation, version checks, serialization order and scalar text format can share one implementation. |
| Options | `shell/options.*` (225 lines) with self-test/camera options and past aliases. | `app/options.*` (201 lines), with ROM, replay and capture options. | Overkill `main.cpp:18-41` (24) uses `def::cli`. Dave `main.cpp:14-68` (55) parses the SDL and headless variants. | Names, accepted boolean syntax, switches with values and precedence are public CLI behavior. A saved launch script would notice a renamed option or an extra operand. The engine already owns the option cursor. |
| Audio pump | `app/audio_pipe.*` and `app/enhanced_pipe.*` (312 lines) | `app/audio_source.hpp` (103 lines) and SDL callbacks in the platform. | Overkill `rules_audio.hpp:16-48,102-142` (74, including source-specific rendering). Dave `window.hpp:360-369` (10) queues the speaker samples from the session. Both use `SoundOutput`. | Pre2 schedules DOS blocks and optionally the enhanced mix; its fades and underrun policy must keep both source mixes running at the correct time. Aladdin consumes timestamped YM2612, PSG and DAC publications. Its paced queue changes output frequency with debug speed and primes silence after a stall. Pre2 trims its resampling ratio and edits at quiet junctions. A device stall or a speed change exposes that difference. Engine sound streaming and output already own the device. |
| Touch | `app/touch_controls.*` and `app/touch_editor.*` (779 lines before). | `app/touch_controls.hpp` (117 lines) and the touch part of `app/host.cpp`. | Dave `touch.hpp:1-151` (151). Overkill `flight_touch_buttons.hpp:1-94` (94 artwork) and `shell.hpp:492-507,532-559` (44 routing and drawing) use engine touch placement and editing. | Pre2 can rearrange controls, change opacity and handedness, hide LOOK and fix the stick. Aladdin dispatches the same Genesis controls with a different set of touch targets. These visual conditions and saved layout records must survive. |
| Screenshots | `platform/platform_present.cpp`, explicit self-test capture at the end of `shell/main.cpp`. | `platform/platform.cpp` reads the displayed frame; `shell/main.cpp` handles logical PNG and replay output. | Dave `tests/interactive.cpp:305,375` (2 readbacks), plus its CLI frame dump. Overkill `tests/live_client.cpp:21` (1 readback) uses the same engine function for its live test. | One captures the window after UI, the other may request a specific logical frame for independent original comparisons. Both use the shared framebuffer and PNG writer. |
| Start and data search | `shell/main.cpp` picks the user's original files, verifies admitted on-disk files and selects the console startup path. | `app/rom_locator.*` (301 lines) finds a ROM in explicit, environment, program, user and development locations. | Dave `main.cpp:45-46,70-81` (14) accepts `--data-dir` and a bundled `gamedata` fallback. Overkill `main.cpp:34-49` (16 including the positional argument) checks its prepared data directory. | The original data names, verification and order of directories differ. Someone with two installs must still get the same one. Failure offers the existing platform-specific feedback. |
| Messages | `platform/messages.*` and `shell/notice.*` (144 lines). | Fatal/ROM messages in `shell/main.cpp` and the ROM locator. | Dave `main.cpp:107-115` (9) uses stderr and an SDL message box on interactive failure. Overkill `main.cpp:17,72-75` (5) uses the engine `RunLog` and stderr. | Pre2's missing-data screen also works without a terminal on a console. Aladdin reports the search and returns its documented exit code. The engine already owns terminal/log capture. |

## Changes and remaining work

| Shared job | Copies removed | Pre2 / Aladdin / engine lines | Where the remaining policy lives |
| --- | --- | --- | --- |
| Setting values and saved records | Two pairs of scalar getter/setter switches, two numeric edit paths, two key matchers and two JSON document codecs. The engine's `SettingField` and `SettingsStore` do those jobs. | -211 / -190 / +174 | The games declare member, name, label and range once per field. Pre2 keeps V1 migration, controller slots, touch positions and per-platform defaults. Aladdin keeps Genesis control codes and its setting reach. |
| Pause menu and canvas | Two action-list implementations and two game subclasses of `Canvas8`. | -85 / -67 / +47 | Pre2 offers Level Select, Edit Touch Layout, Lose a Life and End Game under their original conditions. Aladdin keeps its three actions. Width and touch density still come from the client. Pre2 selects drawing commands for its scalable font path. |
| Pointer events | Both SDL adapters pass the engine contact type through the shell to the host. The game-local pointer records and phase translations go. | -28 / -28 / +5 | Pre2 keeps the mouse-down gate and its distinct mouse ID. Aladdin forwards mouse motion even outside a drag and keeps mouse and finger capture distinct. Pre2 batches events by type. Aladdin reads them in SDL order. |

The two shells shrink by 609 lines and the engine grows by 226. That leaves
1,891 lines of the requested reduction. The counts include source lines,
comments and blanks. They exclude test executables and the generated icon. This
scope includes game-facing application code, so its totals differ from the
coordinator's shell-only figures.

| Source | Before | After | Change |
| --- | ---: | ---: | ---: |
| Prehistorik 2 | 7,508 | 7,184 | -324 |
| Aladdin | 6,357 | 6,072 | -285 |
| Engine | 13,233 | 13,459 | +226 |
| Total | 27,098 | 26,715 | -383 |

These distinct baseline file groups account for 4,101 lines of the broad
source count. The owners are shown so shared SDL work stays separate from
original behavior and feature-specific verification.

| Source | Files | Baseline lines | Purpose |
| --- | --- | ---: | --- |
| Pre2 | `app/level_select.*`, `app/progress.*` | 437 | Level selection for the original password system and unlocking through play. |
| Pre2 | `app/touch_controls.*`, `app/touch_editor.*` | 779 | Play controls, saved arrangement and the editor. Placement mechanics remain a candidate for sharing with Dave and Overkill. |
| Pre2 | `shell/selftest.*` | 334 | Scripted game routes, window readback and independent screenshots. |
| Pre2 | `app/audio_pipe.*`, `app/enhanced_pipe.*` | 312 | Faithful block cadence, enhanced events and queue turn-over. |
| Aladdin | `app/rom_locator.*` | 301 | ROM recognition, including near misses the startup report diagnoses. |
| Aladdin | `app/input_tape.*`, `app/state_digest.*`, `shell/replay.*` | 732 | Original poll group records, four step digests, and recorded trace transport. Test executables are excluded. |
| Aladdin | `app/pack_catalog.*`, `app/hd_probe.*` | 1,206 | Art and sound declarations, native previews and the `--hd-probe` verification feature. The broad count includes their data and drawing code. |

- Pre2's `app/host.cpp` is 845 baseline lines. Lines 137-315 preserve the DOS
  input checks, including quick taps and per-pad repeat. Lines 463-555 route the
  level code screen, touch editor and menus. The latter half drives the
  original password sequence so Continue can enter a level. Aladdin's
  437-line host has the same menus and contacts, plus held Genesis groups,
  consumed shortcuts, and replay events. Their pause and pointer sharing now
  reaches the common operations. Their control handoffs still need distinct tests.
- Pre2's touch editor keeps hidden targets selectable, preserves placement
  through rotation, and offers reset and handedness. Aladdin's 117-line touch
  control file registers a fixed Genesis layout. Dave's editor demonstrates
  another client for shared placement. Matching which contacts keep their
  target during a drag is necessary before Pre2 adopts that editor.
- Pre2 has three kinds of screenshot in `shell/main.cpp:650-701` and a
  deterministic route driver in `shell/selftest.*`. Aladdin's replay loop
  `shell/main.cpp:631-751` catches up on missed presents, re-enters levels,
  and checks four digests at commit. Pre2 advances one bounded wall interval
  per present or takes one exact capture step. Aladdin may perform several
  recorded game frames in one present. Moving the outer `run_host` again
  would leave those bodies in the game.
- Pre2 presents indexed-derived XRGB at pixel-aligned coordinates and has a
  scalable overlay on supported targets. Aladdin uses fractional alignment and
  a bitmap overlay. Pre2 continues play on an overlay draw failure. Aladdin
  reports it. Both already use `FramePresenter`. Shared window-size and vsync
  operations still have forwarding methods in the two platform classes.
- Startup still duplicates collecting candidate directories and showing the
  result. Pre2 accepts an explicit folder first and distinguishes missing,
  damaged and unrecognised files before play. Aladdin searches for a single
  ROM by identity and diagnoses copier headers and interleaving. A shared
  search still has to deliver the original folder precedence and exact diagnoses.
- Aladdin's `--hd-probe` and Pre2's self-test paths began as verification
  infrastructure. They remain callable and participate in the picture tests.
  Their history explains their size. The corresponding options still need
  to work for players and verification scripts.
- Pad ownership remains a shared job with two policies. Pre2 assigns four
  numbered slots and derives the menu's button labels from the connected pad.
  Aladdin keeps all accepted SDL devices by ID and emits removal after that
  device's releases. Each game already uses the engine's axis hysteresis.

Counted from the workspace root with one PowerShell pipeline. Each game's
baseline revision is the one named above. The engine baseline is `85dc1cb`.

```powershell
@'
import re, subprocess
from pathlib import Path
for game, rev, dirs in [
    ('pre2', 'a479b74', ('src/app', 'src/platform', 'src/shell')),
    ('aladdin', '455dd33', ('src/app', 'src/platform', 'src/shell')),
    ('engine', '85dc1cb', ('include', 'src')),
]:
    def git(*args):
        return subprocess.check_output(('git', '-C', game, *args))
    old = set(git('ls-tree', '-r', '--name-only', rev, '--', *dirs).decode().splitlines())
    live = git('ls-files', '-co', '--exclude-standard', '--', *dirs).decode().splitlines()
    paths = [p for p in old.union(live) if Path(p).suffix in {'.cpp','.hpp','.c','.h'}
             and not re.search(r'(^|/)(icon_data\.hpp|[^/]*(?:_test|_probe|_determinism)\.cpp)$', p)]
    before = sum(len(git('show', rev + ':' + p).splitlines()) for p in paths if p in old)
    after = sum(len(f.read_bytes().splitlines()) for p in paths if (f := Path(game, p)).is_file())
    print(game, before, after, after - before)
'@ | python -
```

[Settings, controls and startup compatibility](shell-compatibility.md)
