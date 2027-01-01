# Game requests

## DuckTales

| Request | Answer |
| --- | --- |
| Short presses | Now done for Prehistorik 2 and Overkill. In `src/client/live_feed.hpp:11-40`, use one `def::PressLatch<bool>` per button and clear it after ten logical frames. Remember on the down edge. Keep `held || latch.take()` so a held read leaves the latch available for the next released poll. Keep the ordered `tap(Key)` queue. |
| Two answers | Open. DuckTales `src/client/host.cpp:115` and Empires `src/client/targets.cpp:31` have mobile answer fields. Overkill is the writable game with two such fields today. Dave has a native DOS-key question, and Vlak's menu quits directly. A shared prompt should land with Overkill and DuckTales or Empires and keep the original prompt pixels and gamepad bindings. |
| One volume | Now done. In `src/client/host.cpp:264`, use `sound_setting_row(SoundSetting::master, ...)` for Volume. Pass the current gain divided by 100. The row supports 200%. Keep the integer field, its step, its default and the playback gain at line 194. |
| Settings text | Now done. In `src/client/settings.cpp:7-40`, replace the three string adapters with `SettingField<Settings>::text_member<&Settings::member>`. Use `text`, `set` and `copy` for both scalar and text fields. `Actions::save/restore` and `TouchLayout::save/restore` already own the payload formats. Keep the keys, JSON version and damage messages. |
| Phone import by size | Open. `android/package.json:38` admits other editions under expected names. `src/content/content.cpp:271-300` can validate a set of candidate disk images and name missing records. Both disks have the same size, so the importer must deliver the candidate set rather than assign disk numbers by size. The writable Vlak and Overkill programs recognize their own files by contents and do not need a pool of same-size candidates. Leave checksum admission for them. |
| Amiga formats | Open. `src/content/disk.cpp` has one user. |

## Ancient Empires

| Request | Answer |
| --- | --- |
| Semantic text, UTF-8 paths, MSVC touch header, Android insets | Done. The client already uses `SceneText` and the corrected engine. |
| Byte storage | The existing bounded reader and atomic writer are binary-safe and already in `src/client/storage.cpp`. A pair of independently compatible saves needs a multi-file recovery contract; no second game requires that contract. |
| Desktop picker | Done. `src/client/startup.cpp:76` already calls `def::sdl::player_data`. |
| Test-pack image budget | Done. `write_test_packs` partitions to the loader's budgets and rejects an item that cannot fit a layer. `run_pack_command` opens and checks the list of layers. |
| Settings text | Now done. In `src/client/settings.cpp:10-54`, use `text_member` for `bindings`, `touch_layout` and `asset_directory`. Remove the string-specific branches and keep the existing setting IDs, key names and version. |
| Pad axes after a modal menu | Open. Keep the neutral gate in `src/client/host.cpp:66-82` and `src/client/host_settings.cpp:76`. Other inspected shells clear input and accept the next axis motion. Adopting the gate there would change their controls. |
| Overlay blending | Open. The current calls set persistent renderer state. A scoped overlay blend should first prove that primitives and menus use their existing alpha on both backends. `src/client/host.cpp:240` still needs its call. |
| Catalog coverage, control targets, stand-ins and scripted audio | Done. The published engine records state and pose coverage, control links, stand-ins and queued cues. |
| Generated sources | Open. The puzzle's sheet slice is a generated instance parameter. No second client requires auditing the same slice and independent flips. |

## Rayman

| Request | Answer |
| --- | --- |
| Settings arrays and C run-log sink | Open. The adapter at `src/platform/config.cpp:99-127` stores an array, unlike the scalar strings now supported by `SettingField`. The bridge in `src/platform/run_log.cpp` forwards C diagnostics. Neither adapter had a second matching user this round. |
| SDL pixel-art scale mode | Open. `def::Filter::PixelArt` expands pixels in the engine scaler. Rayman's `SDL_SCALEMODE_PIXELART` at `src/platform/host.cpp:570` is a distinct SDL texture mode. |
| Key catalog and binding editor | Done. `src/platform/input.cpp` uses the common key names. Localized labels and action mapping belong to Rayman. |
| Indexed menu and pacing | Open. Keep the original font, plasma and row positions in `src/game/display_screen.c`. Rayman's deadline and event wake-up in `src/platform/clock.cpp` need a matching second user before replacing that loop with `Pace`. |
| Borrowed pitched rows, parallax and palette output | Open. Keep the measured fast paths in `src/render/native.cpp`, `src/render/world.c` and `src/platform/host.cpp`. No second renderer requests the same clipping, overlap and pitch contract. The original row-wrap and DAC mapping belong to this client. |
| Logical owners and native phase | Partly done. A scene can publish native look, selector, direction and driver beside the picture. Publish the hidden owner only when its identity and lifetime are available. Preserving an attachment to an object omitted from the snapshot and interpolating unwrapped native phase remain open. |
| Indexed parts and replacements | Partly done. The scene and composite plan carry part order and detect runs split by other objects. Palette banks, deformation, apertures and indexed priority remain in the native renderer. No shared compositor currently preserves those pixels in two games. |
| Clocked audio scene | Partly done. Use `SoundEmitter` for scene identity and `SoundStream`, `SampleVoices` and `MusicStream` for timing and playback. A unified voice-instance and track-event publication still needs a second matching consumer. Keep Rayman's native stop/change semantics. |
| Large asset packs | Done. `src/render/pack_art.cpp:103` already calls `run_pack_command`. The engine writes, opens and checks the layers. |
| Vorbis with an unexpected suffix | Open. `src/platform/cdrom.cpp:47-52` needs a decoder hint from the CUE entry. The engine's file-extension dispatch still serves its other clients. |
| Track slot without base media | Open. Keep the placeholder at `src/game/packs/music_catalog.cpp`. No second client needs slots that load a replacement while omitting absent base media from export. |
| Block PCM16 | Open. The two call sites are in the same game, `src/platform/cdrom.cpp:107` and `:375`. The measured improvement is for the CD sector path. |
| Android executable message | Open. `android/package.json:104` still uses a checksum for `RAYMAN.EXE`. Keep that admission and the native missing/foreign diagnostic. A per-file rejection label in the importer is distinct from DuckTales' import of a pool of disks. |

## Other request lists

| Game | Answer |
| --- | --- |
| Overkill | Done. `def::le16` is used in `rules/asset_archive.cpp` and `mix_spatial_mono` in the sound source. The shared `tools/package.py` and `android/package.json` cover variant IDs, the shared activity and declared native libraries. The proposal's command-line spelling was superseded by package configuration. |
| UGH! | Done for the review's input tape, host, PNG, scene sampling, row layout, settings storage, pause reasons and emitters. Its settings use `Menu`, `SettingsFile` and `SoundSettings`. `src/desktop_input.cpp:267` keeps the original read cuts and uses `update_pause`. The byte API, indexed editor frontend and opaque clear optimization remain open in its list. |
| Aladdin | Done for semantic text, `ProgramCursor` and whole-figure planning. The original per-glyph and per-texel order and audio voice arbitration still belong to Aladdin. See the reduced list. |
| Dave, Prehistorik 2, Vlak | No checked-in engine request list. The request here names Prehistorik 2's short-press policy and the audit checked Vlak's quit behavior. |
