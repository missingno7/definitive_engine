# Engine finish report

The nine game checkouts and all original data were read only. The existing
reference comparisons and tolerances were retained. No full-screen effect,
fade, palette or lighting behavior was changed.

## Interfaces and game changes

| Interface | Change |
| --- | --- |
| `StagedFile`, `FilePublish`, `cleanup_player_writes` | Stream or write bytes into a private file and publish once. Call cleanup when opening custom output directories. SDL preferences already clean their own directory. |
| `TextWriteStatus` | Adds `Exists` for exclusive publication and `SyncFailed` after publication with an unsuccessful directory flush. An exhaustive status switch should handle both. Existing text and binary signatures are unchanged. |
| `Lifecycle::device_event`, `AudioOutput::device_event`, `SoundOutput::device_event` | Poll-thread recovery. `sdl::run` already dispatches it. A custom loop calls it for each event before its normal dispatch. Register one Lifecycle per app loop. The early watch handles PCM admission and pause. |
| `app_event` | Either background notice can suspend. Unrecoverable renderer loss follows the quit path. A reset invalidates renderer-owned textures and keeps the published game state and the CPU-side art. |
| `NameInput::discard_pending(committed_length)` | Drop only the pending commands with the cursor, keyboard and name policy retained. An active SDL text session restarts after suspension. |
| `MusicStream(PackSound)`, `open_music_file` | The cursor owns the descriptor and in-memory PCM. Pass a temporary or move the descriptor if no other code needs it. File-backed cursors keep a fixed-size cache. Empty `track()` throws. File detection uses the header and accepts a valid Vorbis stream even with an unusual case or suffix. |
| `TerrainResolver::update`, `TerrainResolver::at` | Supply an immutable `std::shared_ptr<const std::vector<def::PackLayer>>`. A changed pointer starts a new pack generation even at the same grid epoch and revision. `at` returns a value with shared ownership of the generation. The epoch still resets a changed level. |
| `def::sdl::ScenePack`, `SceneRenderer::invalidate` | `use` retires the adapter's old sprites, clips, extents and generated keys. The adapter now has one owner and its renderer must outlive it. Sample again after changing packs. On renderer reset call `invalidate()` on each texture owner, keeping current pack bindings. |
| `Picture::upload`, `Picture::upload_xrgb` | A picture that exceeds the renderer texture or pitch limit throws before allocating CPU expansion scratch. Catch at the host's rejected-art boundary if it can present another source. |
| `menu_key`, `menu_pad`, `AudioQueue` | Keyboard takes three arguments. Pad takes control, swapped, and back. Clear is always enabled and keyboard confirm requires a down edge. Removed the unused `AudioQueue::started()`. |

| Game | Exact adoption edits |
| --- | --- |
| Aladdin | In `src/app/input_tape.cpp` replace the partial path and ofstream with a `StagedFile`. Construct `def::InputTapeWriter` from its stream, then call `writer_->finish(frames)` and publish `create_new`. Keep the initial existence diagnostic if desired and drop the second existence check and rename. In `src/platform/platform.cpp` own a Lifecycle after the optional audio sink, instantiate it when the audio is opened, and call its `device_event(event)` in the SDL poll loop. Preserve the existing event-to-original-clock dispatch. |
| Dangerous Dave | In `src/logic_main.cpp` replace `std::ofstream log(argv[2])` with a staged writer and `auto& log = stage.stream()`. After the same last retrace, return success only for `stage.publish(FilePublish::create_new).status == TextWriteStatus::Written`. Link the logic trace executable to `def::engine` if it reaches only the rules target today. The live host already uses `sdl::run`. |
| Ancient Empires | In `src/client/host.cpp` replace the `open_name()` call in `reset_input()` with `name_.discard_pending(name_length_)` when the name is active. The live host already uses `sdl::run`. In the C replay tool's `print_replay`, replace the `fopen/fwrite/fclose` sequence with one call to a game-local C-linkage C++ adapter that builds a UTF-8 path, writes the supplied bytes to a `StagedFile`, then publishes `create_new`. Link that adapter to `def::engine`. Keep the current length and filename for each exported record. |
| Overkill | In `src/rules_display.hpp` load into a local vector and move it into a new const shared vector. Keep it as `layers_`. Pass `layers_` to the terrain resolver and `*layers_` to `scene_pack_.use` and the existing layer queries. Return `def::TerrainChoice` by value from `resolved_terrain`. On reload invalidate `terrain_picture_`, clear `transition_art_`, `picture_key_` and `ground_picture_`, and force the next terrain update. The live host already uses `sdl::run`. |
| Prehistorik 2 | In `src/app/host.cpp` change the keyboard call to `def::menu_key(key->usage, repeat, shift)` and drop the last `true` from the pad call. In `src/platform/platform_input.cpp` call `lifecycle->device_event(e)` at the start of `Impl::dispatch`. Existing resume handling already anchors the original clock. |
| Rayman | In `tests/observer/demo.cpp` use a `StagedFile` for `output`, write the existing bytes through `stream().write`, and publish `create_new` after the existing end record. The current CUE call already benefits from content detection in `open_music_file`. To adopt lifecycle recovery, give the SDL host one bridge that calls `suspend` and `device_event` for both live buses through their existing synchronization. Keep the independent transport and background clock policy. Follow the permanent renderer loss quit path in `dispatch_event`. |
| UGH! | In `src/desktop_input.cpp` call `lifecycle_.device_event(event)` at the beginning of `Desktop::dispatch` so both polling and timed waits service recovery. Keep the PIT and retrace ordering and resume cut. |
| Vlak | Rebuild against the engine. `sdl::run` services its sink and reanchors on resume. The existing reset handler continues to clear its texture owners. |
| DuckTales | Rebuild against the engine. `sdl::run` services its sink and keeps its existing focus and background reasons independent. Keep the game's target priority and repeat rules. |

For a separate recording directory, Aladdin, Dave, Rayman and Empires call
`cleanup_player_writes` once before starting a recording, then handle
`Exists` as a collision and `SyncFailed` as a published file with a flush
error. Use a fresh output path for a new trace run. Preserve all old reference
files and the recordings' byte format.

### Empires save pair

The reconstruction at `src/SLOTS.C:33` and the current `slot_table_save`
publish records 61 and 62 in order. The native host already
visits both from the same cut, but `Saves::put` commits each independently and a
kill between replacements can expose mismatched generations. Change that host
to gather both optional payloads before writing. Store the two presence flags
and the exact payload bytes together in one bounded, versioned port save, then
replace it with one atomic write. Load that file as a unit and update the
in-memory written copy after publication. Keep the existing record codec for
original import/export. If a pair must be written back inside an original
archive, update the two records in one staged copy of that archive and replace
the archive as a unit. Independent record exports can remain separate files.
The loader treats the single port save as its live transaction. A general multi-file transaction would be a second persistence
system for one caller.

## Request decisions

### Aladdin

- Unsaved debug settings and pause help. Keep the existing unsaved pause
  actions. Adding persistence policy to every setting would serve one debug menu.
- Shared physical bindings. Keep the current capture transfer rule. The request
  describes an older port policy without a second game asking to share tokens.
- Animated font placement. Keep tile writes and typewriter insertion in Aladdin.
  A second renderer has no matching ordered glyph publication.
- Audio admission and lifetime. Keep sequence admission and voice arbitration
  in Aladdin. The shared sink handles device lifecycle and queued PCM.

### UGH!

- Rational clock units. Keep the C PIT and retrace timestamp code. Overkill
  needs ordered deadline callbacks and different rounding. The existing
  `Clock` covers the C++ accumulator case.
- Byte storage. Use the existing bounded binary readers and writers for
  client-owned files. The C port can retain its original file interface.
- Indexed editor and opaque clear. Keep the editor's one renderer. The shared
  presenter already has the measured software margin-clear path.

### Overkill

- Terrain strips. Keep the game's 16-pixel strip and palette rules. Adopt the
  shared terrain generation owner. Radial lighting belongs to the concurrent
  supervisor work.
- Audio timer. Keep music-before-effects and the wrapping flight latch in the
  game. `Clock` already supplies the exact C++ deadline conversion.
- Byte reader. Keep the native resource cursor. The common bounded span and
  endian readers already cover the shared part and another game has no matching cursor.
- The previous endian, spatial mix and Android packaging requests are already
  served by the engine's existing interfaces.

### Rayman

- Touch help. Fit its own footer text at a smaller available font size. An
  overlong message can still need shortening at the smallest font.
- Pad taps. Keep the three independent, 80 ms source holds. The other short
  press users latch pending edges in logical frames.
- C logging and settings arrays. Keep the two Rayman adapters. Other games use
  C++ streams and scalar settings.
- Pixel-art texture sampling. Keep the SDL texture assignment at the site's
  existing texture owner. The CPU scaler is a separate filter.
- Indexed menu and pacing. Keep the native plasma, rows and event-paced
  deadlines. No second game uses that clock and wake-up policy.
- Borrowed rows, parallax and palette output. Keep the measured native fast
  paths and the original row wrap and DAC rules. No other client offers the same surface contract.
- Logical owners and native phase. Use the existing native look and phase
  fields. Keep hidden-owner projection and restart handling in Rayman.
- Indexed parts and replacements. Use the existing ordered composite plan.
  The native renderer still owns palette banks, apertures and indexed priority.
- Clocked audio scene. Use the existing emitter, stream and cursor interfaces.
  The instance-event protocol still has one user.
- Large packs. The existing pack command generates and checks budgeted layers.
- Vorbis suffix. The shared reader detects the container from its signature.
- Track slots without base media. Keep Rayman's registration placeholder. Only
  Rayman needs an absent disc track excluded from faithful export.
- Block PCM16. Keep the two native paths. The raw sector still assembles
  little-endian bytes and the packed transport has its own bounds and repeat
  policy. A second consumer should establish a common block contract.
- Android executable message. Keep the native missing or foreign executable
  diagnostic and checksum admission. The importer already reports missing
  candidates and there is no second matching per-file label request.
- Key labels and bindings are already shared where the actions have common
  meanings. Keep localization in the game.

### Ancient Empires

- Pre-quantization gain. Keep the game's classic PCM rounding and gain order.
- Ordered key edges. Keep the chamber's per-event edges and its fresh-Up rule.
  Polling clients consume a different input contract.
- Neutral axes. Keep the game's gate. Other inspected hosts deliberately
  accept the next axis motion after clearing.
- Pending name edits. The engine can discard them without rebuilding the name
  editor or changing its selection and keyboard.
- Paired publication. Commit one game-owned file holding both payloads.
- Overlay blending. Use the existing scoped overlay paint. Keep blend state
  for the host's direct primitives until the game's comparison proves those pixels.
- Generated sources. Keep puzzle slices and flip audits in Empires.
- Semantics, UTF-8, the desktop picker, budgeted test packs, settings text and
  catalog and scripted cue publications are already covered by existing interfaces.

### DuckTales

- Touch targets and two-answer prompts. The shared squared rectangle distance
  already serves both callers. Keep target membership, labels and repeats in
  the two games. Their choice, release and down-edge policies differ.
- Two- and four-way sticks. Keep the game's situation-dependent axis selection.
  A generic restriction would have to know its changing flight and jungle rules.
- Synthetic phone geometry. Use the existing `Menu::layout` safe box and
  density inputs for tests. A second overlay geometry override would duplicate them.
- Import by disk size. Keep digest and expected-name import with native
  validation. Both disks have the same size, so size alone cannot identify
  which role a candidate fills.
- Amiga formats. Keep the one Amiga reader in DuckTales.
- The earlier press latch, volume and settings text requests are already
  covered by the existing engine interfaces and game policies.

Prehistorik 2, Dave and Vlak had no separate request file in the specified
checkouts. The early short-press policy and Vlak's direct quit do not require
another engine interface.

## Verification notes

The only supervisor-owned files touched are `sdl_scene.hpp`,
`sdl_scene_pack.hpp` and `sdl_picture.hpp`, for stale bindings, render-key
reuse and unsafe texture dimensions. This is a coordination point if the
concurrent renderer changes overlap those lines. The test pack and image
sources are synthetic. SDL 3.4 routes mobile lifecycle through its watch.
The poll relay is tested alongside ordinary SDL events.
[SDL event dispatch](https://raw.githubusercontent.com/libsdl-org/SDL/release-3.4.0/src/events/SDL_events.c)

Both Windows Release configurations passed all 53 tests with zero compiler
warnings. They used the verification script's SDL, TTF, OPL3 and OPL3 reference
configuration. Ninja stalled during compiler detection in this environment, so
the clean builds used MinGW Makefiles and Visual Studio projects. The i686
player-file and dummy-audio tests passed. Android NDK Clang passed syntax checks
with warnings enabled for arm64 and ARMv7 at API 24. WSL returned access denied,
so the Linux runtime was unavailable here. The native macOS, Vita, Switch and
Android device observations remain in [open questions](open-questions.md).

The new dummy audio test observes the actual SDL logical device ID. It removes
that device before suspension, during suspension and after foreground, checks a
fresh empty output with the same gain and pause, and holds the device pause
while another thread submits PCM. The player-file test kills a child with a
live stage and then reclaims that stage. The console test moves the same
synthetic record through both interrupted rename states. The settings and
drawing assertions keep their previous reference values.
