# Architecture

Definitive Engine is a C++20 library for native ports of classic games. It serves games whose timing, drawing, sound or file access depend on old hardware. Each port runs its own rules as native code and reads its supported original data. The engine provides reusable ways to present the result, handle devices and check behavior.

There is one program per game. The library has no world model, script language, level schema or common save format. The runtime does not run guest machine code or emulate the original computer. A decoder can read an original bitplane, and an audio source can reproduce a sound chip, without making either one a machine on which the game runs. A reference harness can use an emulator outside the shipped player.

## Rules publish, the engine presents

The game reads and validates the player's files. It decodes the rules data, such as collision masks and level records, and declares the media its presenter can use. These can come from the same original bytes. Once decoded, they serve different purposes. For example, a sprite mask may determine whether a collision occurs. A painted replacement for the sprite must leave that mask alone.

Live input or a recording supplies actions at the game's read points. Rules advance in their established order and publish state for observation, views for drawing and ordered events such as sound starts. A game adapter names the artwork, records logical positions and supplies any composition details the presenter needs. The engine uses that data to sample poses, resolve replacements, draw and produce sound. The game never asks a texture, an audio queue or a displayed frame how to run its next step.

A step can change an actor's pose and start a cue at the same time. The pose belongs to a view. A later view can replace it before anyone draws it. The cue belongs to the committed event stream. Skipping a view must still deliver the cue, and drawing a view twice must leave the cue alone. The same separation keeps a wider picture from changing which enemies wake up. A port that changes the active area or timing changes the rules being tested.

The [responsibilities](RESPONSIBILITIES.md) define who owns an interface and when to share it. The [roadmap](ROADMAP.md) records the owner's plan. The pages here describe the current library.

## Parts and entry points

Link `def::engine` from the root [CMake project](../CMakeLists.txt). It builds a static library and its hash dependency. It needs no SDL packages, display or audio device. Interactive games resolve SDL in their own build. Optional helpers add SDL source files to each executable that uses them. Clients can adopt just the parts they need and pin the engine revision they build against.

| Part | Start here |
| --- | --- |
| Time and ordered values | [core.hpp](../include/definitive/core.hpp), [clock.hpp](../include/definitive/clock.hpp), [host.hpp](../include/definitive/host.hpp) |
| Input, settings and host | [sdl_host.hpp](../include/definitive/sdl_host.hpp), [sdl_actions.hpp](../include/definitive/sdl_actions.hpp), [sdl_system_menu.hpp](../include/definitive/sdl_system_menu.hpp) |
| Imported media and CPU pictures | [media.hpp](../include/definitive/media.hpp), [indexed.hpp](../include/definitive/indexed.hpp), [planar.hpp](../include/definitive/planar.hpp), [scaler.hpp](../include/definitive/scaler.hpp) |
| Draw publication and sampling | [scene.hpp](../include/definitive/scene.hpp), [animation.hpp](../include/definitive/animation.hpp), [composition.hpp](../include/definitive/composition.hpp), [scene_text.hpp](../include/definitive/scene_text.hpp) |
| SDL drawing and capture | [sdl_framebuffer.hpp](../include/definitive/sdl_framebuffer.hpp), [sdl_scene.hpp](../include/definitive/sdl_scene.hpp), [sdl_overlay.hpp](../include/definitive/sdl_overlay.hpp) |
| Cues, mixing and device output | [sound_origin.h](../include/definitive/sound_origin.h), [sound_stream.hpp](../include/definitive/sound_stream.hpp), [sdl_audio_output.hpp](../include/definitive/sdl_audio_output.hpp) |
| Assets and browsing | [pack.hpp](../include/definitive/pack.hpp), [pack_catalog.hpp](../include/definitive/pack_catalog.hpp), [pack_terrain.hpp](../include/definitive/pack_terrain.hpp) |
| Playback and comparison | [input_tape.hpp](../include/definitive/input_tape.hpp), [replay.hpp](../include/definitive/replay.hpp), [step_trace.hpp](../include/definitive/step_trace.hpp) |

Add `def_overlay(target)` from [Overlay.cmake](../cmake/Overlay.cmake) for the SDL_ttf overlay, `def_audio(target)` for SDL audio output and `def_run_log(target)` for the SDL log sink. Opt in to the separate `def::opl3` target for AdLib synthesis. Tests that compare what a game publishes with its catalog link `def::catalog_audit`.

## Time and input

`Clock` converts elapsed units to integral ticks at the rate supplied by the game. It carries the fraction forward, so dividing an elapsed interval into smaller chunks does not change the final tick. A port can use several clocks where an original uses different rates for logic, sound, retraces or input. It decides when each step is eligible and how ties are ordered. `Stamp` stores a tick and an ordinal for order within that tick.

The host polls devices and paces presentation. A single host iteration can advance several game steps or none. Test that advancing to the same deadline in different partitions produces the same committed observations. Preserve the difference between a display stall, where work may be due, and an application suspension, where the clock must not catch up on time spent in the background.

Device input goes through a game action map. A held key can remain active across several reads. A pressed action can survive a short tap until a read consumes it. Some games need the order of edges or several different polls in one logical frame. Keep those read points and policies in their adapters. Menu navigation and a held confirmation must not leak into play when the input context changes. The [port guide](menu.md) covers the SDL path.

## Picture and objects

A `SceneSnapshot` owns its objects and exposes a read-only view at a publication point. Its vector order is draw order. A `VisualId` pairs a slot with a generation, so a new occupant of a reused slot cannot inherit motion from the old one. An asset key names a reusable picture. An animation phase says where the game is in a clip. Keep all three distinct. Two enemies with the same picture still have separate lifetimes.

The parent of a draw sets the local coordinate system for attachment. The owner groups parts that a replacement may claim. Ownership alone does not move a part or copy an effect. Objects can carry a logical extent, an effect and an animation phase. Publish explicit cuts when a camera snaps or a scene restarts. `sample_scene` uses the newer set of objects and samples matching identities across compatible snapshots. Epoch, attachment and ownership changes stop interpolation in the relevant cases. A pose sampled for output has no authority over native animation events or object lifetimes.

Native composition can depend on draw order even when art appears to form one object. A whole figure may occupy several runs separated by foreground draws. Use the actual publication order and the composition plan to decide which runs can be replaced. Preserve palette banks, flips, clips, priority and the original winner at an overlap. First-opaque sprite arbitration, for example, cannot in general be reproduced by reversing a conventional sprite batch. A part ordinal that restarts on every cel also tells you nothing about which hand or garment survives a cel change.

An indexed picture keeps its indices separate from its palette. Unpacking planar data or expanding it to RGB leaves the original selection of palette, masks and blend order to the game. Apply color changes at the same phase as the reference. Keep logical pixels, the fitted picture and output pixels distinct. `FramePresenter` draws a finished picture into an SDL render target and leaves the swap to the caller. The caller can add an overlay or capture the completed frame before presenting. Pixel-art expansion, smooth motion and wider framing are separate choices.

Publish text where the original writer knows the glyphs. `SceneText` can carry a UTF-8 string, role, font, origin, fixed advance, native glyph IDs, ink, paper, bounds and a reveal boundary in UTF-8 bytes. Keep native placement in the game when the original renderer lays out glyphs individually. Host UI uses draw commands that an indexed canvas or the SDL overlay can paint. Optional [light](light.md) acts on the presented world and keeps its grid in logical game pixels. [color_shift.hpp](../include/definitive/color_shift.hpp) can fit a color transform between two palettes to carry dimming and tint into painted art.

## Sound

The game publishes cues at the original start cut. An object cue carries its identity and world position at that instant. This works even if the rules remove the source before the next scene. The mix can use the captured point or follow a matching live object. The game keeps any priority, wait, interruption or duration that affects its behavior.

`SoundStream` turns ordered events and committed time into PCM. Sources can produce samples, chip output, streamed music or sums of these. The SDL device plays an independent queue. Mute, resampling, queue recovery and a missing device must keep the original logical schedule. The [sound guide](sound.md) describes the source and output contracts.

## Packs and catalog

The game declares stable pack names and links them to its decoded media. The loader validates a pack against those declarations. Presentation looks up a picture or cue by its binding and can fall back to the original. A game can also select visual variants from a published tile grid. Geometry, collision and authored rule events still come from the game.

An export gives the author a catalog of names, previews and original media. Keep it private. Objects, states and recorded route evidence can describe how the media is used without extending the rules API. See [asset packs](packs.md) for the format and [the catalog](catalog.md) for the browser and route reports.

## Verification and platforms

The engine tests exercise portable helpers and synthetic scenes. An individual game must compare its native behavior with an independent reference at named cuts. State, ordered events, picture and PCM can each give a different verdict. For example, matching animation frames cannot prove that a pending input was consumed at the right poll. Repeating the same native run establishes repeatability within that test. The [verification guide](verification.md) explains how to set up and report a comparison.

SDL supplies a window, renderer, audio device and input for interactive players. The headless path can run rules and comparisons without those devices. On a phone the lifecycle watch can stop audio before the next poll. The host then handles the ordered event and clears or reconciles controls. Keep the game picture in its own coordinates and place settings, touch controls and name entry within the available output area.

The [device guide](devices.md) covers the Windows player build and Android import and packaging. Each game declares its own original files, build target and platform options. A working synthetic test on desktop and a working controller, audio device or safe area on a phone require separate checks.
