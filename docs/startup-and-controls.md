# Startup, controller ownership and touch layouts

## Data selection

Each client tries the original locations before recovering. `recover_data_folder`
owns the desktop dialog, retry after failed admission and atomic persistence
of a chosen directory. It only records the choice after the game admits it.
It rechecks that directory after a later ordinary search fails. The default
and explicit paths retain precedence. The dialog is unavailable on the dummy
and offscreen drivers. Android and console entry paths keep their current UI.

| Game | Original location order | Admission and diagnostic owner |
| --- | --- | --- |
| Prehistorik 2 | `--data`, `PRE2_GAME_DATA`, executable `gamedata`, loose data beside executable under the existing `SPRITES.SQZ` rule, user `gamedata`, external `gamedata`. Recovery applies when no folder was found. | `src/assets/integrity.*` lists named files, known lengths and checksums, and handles releases that may still load. `src/shell/main.cpp` formats missing and damaged files and routes terminal, desktop, Android and console messages. |
| Aladdin | `--rom`, `ALADDIN_ROM`, executable `gamedata`, executable folder, user `gamedata`, Android `gamedata`, development `assets`. | `src/app/rom_locator.cpp` admits the 2 MiB image by SHA-256 regardless of filename. Copier-header and interleaved images are diagnosed. The shell still prints the search and returns code 3 for missing data. |
| Overkill | Positional directory, otherwise `data` beside the executable. Recovery expects prepared data. | `src/main.cpp` names `assets/OVERKILL`, `campaign.bin`, `routes.bin`, `speaker.bin` and `text.bin` and retains its existing presence check and preparation hint. The individual binary readers keep their own format checks. |
| Dangerous Dave | `--data-dir`, otherwise `gamedata` beside the executable, or relative `gamedata` in the headless build. Recovery is for interactive launches missing either required file. | `src/session.cpp` reads `DAVE.EXE` and `EGADAVE.DAV` within the existing limit and calls the original-data loaders. The existing diagnostic names the missing file. |
| UGH! | `--pack`, current `pack/ugh.res`, executable `pack/ugh.res`, external `ugh.res`, preferences `ugh.res`. | `src/desktop.cpp` and `port/resources.c` use the resource manifest and the container's existing SHA-256 checks. The picker expects `ugh.res` in the chosen folder. |
| Vlak | `--data FILE`, otherwise `VLAK.DAT` beside the executable. | `src/player_data.cpp` checks `VLAKDAT1`, fixed section sizes and the bounded final string. The existing importer retains responsibility for original source data. |
| Rayman | Keep the current preference-first order, then the supplied application directory. In either root try its `Rayman` child with the existing precedence and diagnostics. | `src/platform/app_paths.cpp` checks the list in `ray_data_files.inc` and the admitted lengths for `RAY.LNG` and `VIGNET.DAT`. |
| Ancient Empires | Keep `--assets`, saved `assets`, `EMPIRES_ASSETS`, executable folder, executable `assets`, relative `assets`, with the current explicit-path and headless behavior. | `src/client/startup.cpp` supplies `AE000.DAT` and `AE001.DAT`, their lengths and SHA-256 digests, including masking the two original save payloads before hashing. |

Rayman's worker can replace the dialog loop in `src/platform/app_paths.cpp`
with the engine picker once the picker accepts a caller's existing preference
order and admission-result path for recording. Its text file stores the
admitted path, which can differ from the selected root. The current engine
helper records the root and gives the normal search priority.

Ancient Empires can share the native dialog interaction from
`src/client/startup.cpp`. Its `assets` field in the current settings file
remains its source of the remembered directory. Using the picker independently
of `game-folder.txt` needs that small extraction in the engine. Both migration
notes preserve the original candidate order and error text.

## Controller policies

`Gamepads` owns SDL handles and the digital per-device state. Pre2 keeps four
reusable numbered slots and the per-slot Xbox, PlayStation or Nintendo labels.
Its focus-loss path sends releases. Aladdin accepts every SDL device and gives
the host SDL IDs in event order. Its focus-loss path drops the held state, and
unplug still emits releases before the device-removed event. Axis thresholds,
gamepad mappings and reserved buttons keep their existing values.

## Touch editing

Dave, Overkill, UGH and Vlak use the SDL drawing adapter for `TouchEditor`.
Aladdin uses the same controls and gesture model with a bitmap canvas, through
**Edit touch layout** in its touch pause menu. Applying creates a separate
`touch-layout` file. Cancelling leaves the saved layout alone. Unedited play
uses the original Genesis control layout. The selected size, hidden controls,
mirror, opacity and stick mode remain with the layout through rotation.

Pre2 uses the shared panel drag and tap handling. Its corner-anchored JSON,
collision separation, controller artwork and Always LOOK action remain in
its anchored editor. The existing settings fixture includes all anchor fields
as well as handedness, stick mode and opacity. Full consolidation of the two
placement models remains open.

## Setting text

Overkill's JSON members, UGH's integral and boolean JSON members, Dave's two
numeric `dave.cfg` fields and Vlak's `scale.txt` selection use `SettingField`.
The legacy readers, binding files and existing file syntax stay in their games.
UGH's float gain and shared sound settings retain their existing conversion and
ordering. Dave's positional key list and presentation flags retain their codecs.

Each of those four files was written by a probe compiled with the game's
baseline serializer, then loaded and saved by the new build. The new readers
also checked representative edited values before saving. All four outputs
matched byte for byte. The baseline revisions are Overkill `14497b8`, UGH
`50e7a38`, Dave `25a42a9`, and Vlak `a297b57`. Pre2 and Aladdin also run their
existing settings fixtures. The engine host test checks remembered-directory
admission under the dummy driver and virtual-controller release ordering.

## Source count

Physical lines in changed production C and C++ files, including new headers.
The picker, remembered choice and Aladdin editor add player-facing behavior.
The round grows the combined source by 313 lines.

| Worktree | Before | After |
| --- | ---: | ---: |
| Engine | 674 | 829 |
| Prehistorik 2 | 1,588 | 1,547 |
| Aladdin | 2,294 | 2,437 |
| Dave | 166 | 186 |
| Overkill | 635 | 639 |
| UGH! | 513 | 531 |
| Vlak | 496 | 510 |

## Name input

Open `def::sdl::NameInput` on entry to the game's name screen. Give it the font's character set, length, case policy and starting text. Send SDL events and renderer-space pointer events to the session. Read the queue in order at the original editor's input cut. The game owns the text, cursor, save format and meaning of Accept and Cancel.

Use the area returned by `layout` to fit the picture. Pass the drawn field rectangle to `field` so tapping it can reopen the system keyboard. Use `draw` to paint the shared grid with the game's UI style. Suspend the session when the app loses focus or displays its settings. Close it when the game leaves name entry.

The Android activity tracks how far the IME overlaps the SDL surface. A resized surface already ends above the IME. If the surface extends behind it, the shared layout reserves the overlapping area. The activity listens after import and keeps SDL's input connection for system layouts and dead keys. The editor action is Done. It has no fullscreen extract view, no multiline entry and no suggestions.

| Game | Original editor behavior |
|---|---|
| Ancient Empires | Eight characters. The first letter is capitalized by the game. Escape cancels. West accepts and East cancels with the default bindings. Start still opens Settings. |
| Overkill | Ten characters. The game accepts Enter, ignores Escape and plays its original bell on overflow. |
| Dave | Three uppercase initials. Enter finishes. Left remains a shortcut for Backspace. |
| UGH! | Twelve-character score names and twenty-character passwords. Passwords exclude spaces. Enter finishes and Escape has no editor action. |

Rayman's three-letter editor starts with the game's `aaa` bytes. Its SDL
adapter commits the original insert, delete, Done and cancel commands at the
save-screen input cut. The D-pad and stick retain the native letter roll.
